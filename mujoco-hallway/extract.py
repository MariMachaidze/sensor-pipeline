"""Measures the real hallway: reads the ROS 2 bag and writes hallway.json.

    .venv/bin/python extract.py

hallway.json is already in this folder, so you only need this to redo the measurement.
Frames: "robot" = seen from the LiDAR (x forward, y left, z up).
        "map"   = fixed to the hallway, starts where the robot was in the first full scan.
"""
import json
from pathlib import Path

import numpy as np
from mcap.reader import make_reader
from mcap_ros2.decoder import DecoderFactory

from stop_logic import Detector

HERE = Path(__file__).parent
BAG = HERE.parent / "project1-sensor-pipe/data/hallway_lidar/hallway_lidar_0.mcap"
TOPIC = "pandar_xt_32_0_lidar"


def read_scans(bag):
    """[(time in s, N x 3 points)], time starts at 0."""
    scans = []
    with open(bag, "rb") as file:
        reader = make_reader(file, decoder_factories=[DecoderFactory()])
        for _, _, _, msg in reader.iter_decoded_messages(topics=[TOPIC]):
            assert msg.point_step == 12 and [f.name for f in msg.fields] == ["x", "y", "z"]
            points = np.frombuffer(bytes(msg.data), np.float32).reshape(-1, 3)
            scans.append((msg.header.stamp.sec + msg.header.stamp.nanosec * 1e-9, points))
    return [(t - scans[0][0], p[np.isfinite(p).all(axis=1)]) for t, p in scans]


def thin_out(xy, cell=0.05):
    """Keep one point per 5 cm square."""
    _, keep = np.unique(np.round(xy / cell).astype(int), axis=0, return_index=True)
    return xy[keep]


def wall_points(points):
    """x, y of everything at wall height, without the people in front of the robot."""
    x, y, z = points.T
    people = (np.abs(y) < 0.8) & (x > -0.6) & (x < 5)
    return points[(z > -0.35) & (z < 1.2) & (np.abs(x) < 14) & (np.abs(y) < 3.5) & ~people][:, :2]


def move(xy, pose):
    c, s = np.cos(pose[2]), np.sin(pose[2])
    return xy @ np.array([[c, s], [-s, c]]) + pose[:2]


def normals(xy, k=8):
    """Direction across the wall at every point, and how un-straight the wall is there."""
    near = np.argsort(((xy[:, None] - xy[None]) ** 2).sum(-1), axis=1)[:, :k]
    group = xy[near] - xy[near].mean(axis=1, keepdims=True)
    values, vectors = np.linalg.eigh(np.einsum("nki,nkj->nij", group, group))
    return vectors[:, :, 0], values[:, 0] / (values[:, 1] + 1e-9)


def match(scan, ref, ref_normals, ref_bend, pose):
    """Scan matching (point-to-line ICP): the pose that lays this scan on top of the map."""
    for i in range(40):
        moved = move(scan, pose)
        gap2 = ((moved[:, None] - ref[None]) ** 2).sum(-1)
        j = gap2.argmin(axis=1)
        ok = (gap2[np.arange(len(j)), j] < max(0.08, 0.4 * 0.85**i) ** 2) & (ref_bend[j] < 0.05)
        p, n = moved[ok], ref_normals[j[ok]]
        error = ((p - ref[j[ok]]) * n).sum(axis=1)
        arm = p - pose[:2]
        jac = np.c_[n, n[:, 1] * arm[:, 0] - n[:, 0] * arm[:, 1]]
        weight = 1 / np.sqrt(1 + (error / 0.03) ** 2)   # trust outliers less
        delta = np.linalg.lstsq(jac * weight[:, None], -error * weight, rcond=None)[0]
        pose = pose + delta
        if np.abs(delta).max() < 1e-5:
            break
    return pose


def robot_poses(scans):
    """Where the recording robot was (x, y, yaw) at every scan."""
    walls = [thin_out(wall_points(p)) for _, p in scans]
    poses = [np.zeros(3), np.array([0.1, 0, 0])]   # second one is only the first guess
    ref = walls[0]
    ref_normals = normals(ref)
    poses[1] = match(walls[1], ref, *ref_normals, poses[1])
    for i in range(2, len(scans)):
        poses.append(match(walls[i], ref, *ref_normals, 2 * poses[-1] - poses[-2]))
        if i % 5 == 0:   # grow the map as new wall comes into view
            ref = thin_out(np.r_[ref, move(walls[i], poses[i])])
            ref_normals = normals(ref)
    return np.array(poses)


def simplify(line, tolerance=0.03):
    """Fewest corners that stay within 3 cm of the line (Douglas-Peucker)."""
    a, b = line[0], line[-1]
    along = (b - a) / np.linalg.norm(b - a)
    off = np.abs((line - a) @ np.array([-along[1], along[0]]))
    k = off.argmax()
    if off[k] < tolerance:
        return np.array([a, b])
    return np.r_[simplify(line[:k + 1], tolerance)[:-1], simplify(line[k:], tolerance)]


def measure_walls(scans, poses):
    points = np.concatenate([move(wall_points(p), pose) for (_, p), pose in zip(scans, poses)])
    walls = {}
    for name, side in (("left", 1), ("right", -1)):
        line = []
        for x in np.arange(-2, 15.6, 0.25):
            y = points[(np.abs(points[:, 0] - x) < 0.1) & (points[:, 1] * side > 0.6), 1]
            if len(y) < 100:
                continue
            count, edges = np.histogram(y, bins=np.arange(-4, 4.01, 0.05))
            peak = edges[count.argmax()] + 0.025   # the wall is the strongest line
            line.append((x, np.median(y[np.abs(y - peak) < 0.06])))
        line = np.array(line)
        # One spot that sticks out from both neighbours is not wall (there's a post near x = 9.8 m).
        between = (line[:-2, 1] + line[2:, 1]) / 2
        post = np.r_[False, np.abs(line[1:-1, 1] - between) > 0.15, False]
        walls[name] = simplify(line[~post]).round(3).tolist()
    return walls


def measure_people(scans):
    """Track both people in the robot frame, per scan: the back (x, y) and how far the rear heel is behind it."""
    times = np.array([t for t, _ in scans])
    people = []
    for name, side in (("left", 1), ("right", -1)):
        back, heel = [], []
        for _, p in scans:
            x, y, z = p.T
            body = p[(x > 0.5) & (x < 4.6) & (np.abs(y) < 0.75) & (z > -0.40) & (z < 0.9)]
            body = body[np.abs(body[:, 0] - np.median(body[:, 0])) < 0.8]
            body = body[body[:, 1] * side > 0]
            upper = body[body[:, 2] > 0.05]
            back.append(np.median(upper[:, :2], axis=0))
            heel.append(np.sort(body[:, 0])[9])
        back = np.array(back)
        # The rear foot is furthest back once per step: fit  behind = a - b * |sin(pi * (t - t0) / step)|
        behind = back[:, 0] - np.array(heel)
        best = None
        for step in np.arange(0.40, 0.65, 0.005):
            for t0 in np.arange(0, step, 0.01):
                basis = np.c_[np.ones(len(times)), -np.abs(np.sin(np.pi * (times - t0) / step))]
                fit, *_ = np.linalg.lstsq(basis, behind, rcond=None)
                error = ((basis @ fit - behind) ** 2).mean() ** 0.5
                if fit[1] > 0 and (best is None or error < best[0]):
                    best = (error, step, t0)
        people.append({"side": name, "x": back[:, 0].round(3).tolist(), "y": back[:, 1].round(3).tolist(),
                       "heel_behind_back": behind.round(3).tolist(),
                       "step_time": round(best[1], 3), "foot_furthest_back_at": round(best[2], 3)})
        print(f"person {name}: {back[0, 0]:.2f} -> {back[-1, 0]:.2f} m, y about {np.median(back[:, 1]):.2f} m, "
              f"{best[1]:.2f} s per step (fit error {best[0] * 100:.0f} cm)")
    return times.round(3).tolist(), people


def main():
    scans = read_scans(BAG)
    print(f"{len(scans)} scans, points per scan: {[len(p) for _, p in scans[:3]]} ...")
    unique = len(np.unique(scans[10][1], axis=0)) / len(scans[10][1])
    print(f"different points in a scan: {unique:.0%} (the LiDAR reports most points twice)")

    # The real stop rules on the real data, with the real min_points. All scans, like the ROS node.
    detector = Detector(min_points=10)
    alerts = [detector.on_scan(p) for _, p in scans]
    print("decisions:", [(round(scans[i][0], 2), "STOP" if a[1] else "GO", round(a[0], 2))
                         for i, a in enumerate(alerts) if i == 0 or a[1] != alerts[i - 1][1]])

    full = scans[1:]   # the first scan is incomplete
    floor = np.concatenate([p[(np.abs(p[:, 1]) < 0.8) & (np.abs(p[:, 0]) < 4) & (p[:, 2] < -0.45), 2] for _, p in full])
    poses = robot_poses(full)
    speed = np.polyfit([t for t, _ in full], poses[:, 0], 1)[0]
    walls = measure_walls(full, poses)
    times, people = measure_people(full)
    print(f"floor z = {np.median(floor):.2f} m, the recording robot drove {poses[-1, 0]:.2f} m ({speed:.2f} m/s)")
    print("walls:", walls)

    result = {
        "source": "r2b dataset 2023 (r2b_hallway), NVIDIA, CC BY 4.0. Measured from it by extract.py.",
        "floor_z": round(float(np.median(floor)), 3),
        "recording_robot_speed": round(float(speed), 3),
        "walls_map_frame": walls,
        "people_robot_frame": {"t": times, "people": people},
        "distance": {"t": [round(t, 3) for t, _ in scans], "nearest": [round(a[0], 3) for a in alerts],
                     "stop": [a[1] for a in alerts]},
    }
    (HERE / "hallway.json").write_text(json.dumps(result, indent=1))


if __name__ == "__main__":
    main()
