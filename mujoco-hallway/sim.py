"""A robot in a real hallway that stops for people. MuJoCo simulation.

    .venv/bin/mjpython sim.py react                        window (macOS needs mjpython)
    .venv/bin/python   sim.py react --video out/react.mp4  no window, saves a video

replay: the two people from the recording, at the recorded distance from the robot.
react:  one person walks up to the robot, waits, then leaves. The robot brakes and drives on.
"""
import argparse
import json
import math
import time
from pathlib import Path

import mujoco
import numpy as np

from stop_logic import Detector, GO_DISTANCE, HALF_WIDTH, MIN_X, Motor, STOP_DISTANCE, in_path

HALLWAY = json.loads((Path(__file__).parent / "hallway.json").read_text())
DURATION = {"replay": HALLWAY["distance"]["t"][-1], "react": 17.0}   # seconds

LIDAR_HEIGHT = -HALLWAY["floor_z"]   # above the floor
LIDAR_PERIOD = 0.1                   # 10 Hz
MOTOR_PERIOD = 0.05                  # the motor checks 20x a second, like motor.cpp
# The real LiDAR: 32 rings from -16 to +15 degrees, 2000 columns. But it reports almost every
# point twice and we report it once, so 10 real points = 5 simulated ones.
RINGS = np.radians(np.arange(-16, 16))
COLUMNS = np.radians(np.arange(2000) * 0.18)
MIN_POINTS = 5
RANGE_NOISE = 0.01                   # m

WHEEL_RADIUS = 0.14
LEG = 0.88                           # hip height, m
STEP_LENGTH = 0.68                   # m, recorded: 1.3 m/s * 0.52 s

# The person in "react"
WALK_UP_SPEED = 1.0                  # m/s
LEAVE_SPEED = 1.3                    # m/s, as in the recording
WAIT_GAP = 0.95                      # they stop this far from the LiDAR (0.6 m from the robot's front)
WAIT_TIME = 3.0                      # s


# ---------------------------------------------------------------- the world

def wall_xml():
    """The walls are rows of boxes. The measured line is the side you see.

    Pieces are at most 1.5 m: MuJoCo's fast ray casting (mj_multiRay in 3.3.7) sometimes looks
    straight through a long box that is close to the LiDAR. test_sim.py checks this.
    """
    xml = []
    for side, line in HALLWAY["walls_map_frame"].items():
        outside = 0.05 if side == "left" else -0.05
        # Not recorded: 4 m behind and 9 m ahead, so the hallway doesn't just end.
        line = [[-6.0, line[0][1]], *line, [24.0, line[-1][1]]]
        for i, ((x0, y0), (x1, y1)) in enumerate(zip(line, line[1:])):
            length, yaw = math.hypot(x1 - x0, y1 - y0), math.atan2(y1 - y0, x1 - x0)
            measured = 0 < i < len(line) - 2
            height, material = (2.2, "wall") if measured else (2.15, "wall_made_up")
            pieces = math.ceil(length / 1.5)
            for k in range(pieces):
                part = (k + 0.5) / pieces
                x = x0 + (x1 - x0) * part - outside * math.sin(yaw)
                y = y0 + (y1 - y0) * part + outside * math.cos(yaw)
                xml.append(f'<geom type="box" size="{length / pieces / 2} 0.05 {height / 2}" '
                           f'pos="{x} {y} {height / 2}" euler="0 0 {yaw}" material="{material}"/>')
    return "\n".join(xml)


def person_xml(i, shirt):
    """Three puppets (mocap bodies): torso and two legs. The script moves them, they can't be pushed."""
    skin = ".85 .65 .5 1"
    trousers = ".17 .2 .3 .55"   # see-through, so LiDAR hits inside a moving leg stay visible
    legs = "".join(f"""
    <body name="person{i}_leg{k}" mocap="true" pos="0 {i + 5} {LEG}">
      <geom type="capsule" fromto="0 0 0 0 0 {-LEG + 0.12}" size="0.07" rgba="{trousers}" group="1"/>
      <geom type="capsule" fromto="-0.03 0 {-LEG + 0.045} 0.15 0 {-LEG + 0.045}" size="0.045" rgba=".1 .1 .1 1" group="1"/>
    </body>""" for k in (0, 1))
    return f"""
    <body name="person{i}" mocap="true" pos="0 {i + 5} 0">
      <geom type="ellipsoid" pos="0 0 1.17" size="0.12 0.19 0.33" rgba="{shirt}" group="1"/>
      <geom type="ellipsoid" pos="0 0 0.92" size="0.11 0.16 0.12" rgba="{trousers}" group="1"/>
      <geom type="capsule" fromto="0 0.22 1.38 0.03 0.27 0.88" size="0.04" rgba="{shirt}" group="1"/>
      <geom type="capsule" fromto="0 -0.22 1.38 0.03 -0.27 0.88" size="0.04" rgba="{shirt}" group="1"/>
      <geom type="sphere" pos="0 0 1.63" size="0.11" rgba="{skin}" group="1"/>
      <geom type="box" pos="0.11 0 1.62" size="0.02 0.015 0.02" rgba="{skin}" group="1"/>
    </body>{legs}"""


def world_xml(people):
    shirts = [".85 .35 .2 1", ".25 .55 .4 1"]
    return f"""
<mujoco model="hallway">
  <compiler angle="radian"/>
  <!-- nativeccd off: in MuJoCo 3.3.7 it sometimes says two far-apart shapes are 0 m apart (see clearance()) -->
  <option timestep="0.002" integrator="implicitfast"><flag nativeccd="disable"/></option>
  <visual>
    <global offwidth="1280" offheight="720"/>
    <headlight ambient=".45 .45 .45" diffuse=".45 .45 .45" specular="0 0 0"/>
    <map znear="0.02"/>
  </visual>
  <asset>
    <texture type="skybox" builtin="gradient" rgb1=".75 .8 .86" rgb2=".4 .45 .52" width="64" height="384"/>
    <texture name="tiles" type="2d" builtin="checker" rgb1=".52 .53 .55" rgb2=".46 .47 .49" width="256" height="256"/>
    <material name="floor" texture="tiles" texrepeat="1 1" texuniform="true"/>
    <material name="wall" rgba=".86 .84 .78 1"/>
    <material name="wall_made_up" rgba=".66 .67 .7 1"/>
  </asset>
  <worldbody>
    <light pos="4 0 6" dir="0 0 -1" directional="true" diffuse=".3 .3 .3" castshadow="false"/>
    <geom name="floor" type="plane" size="40 40 .1" material="floor"/>
    {wall_xml()}
    <body name="robot" pos="0 0 {WHEEL_RADIUS}">
      <freejoint name="robot"/>
      <geom name="chassis" type="box" size="0.33 0.21 0.09" pos="0 0 0.06" mass="35" rgba=".16 .18 .22 1" group="2"/>
      <geom name="deck" type="box" size="0.27 0.18 0.015" pos="0 0 0.165" mass="2" rgba=".9 .75 .15 1" group="2"/>
      <geom name="mast" type="cylinder" size="0.025 0.09" pos="0 0 0.27" mass="0.5" rgba=".5 .5 .5 1" group="2"/>
      <geom name="lidar" type="cylinder" size="0.05 0.04" pos="0 0 {LIDAR_HEIGHT - WHEEL_RADIUS}" mass="0.8"
            rgba=".2 .45 .9 1" group="2"/>
      <geom name="caster_front" type="sphere" size="0.04" pos="0.26 0 {0.04 - WHEEL_RADIUS}" mass="0.3"
            friction="0.01" priority="1" rgba=".3 .3 .3 1" group="2"/>
      <geom name="caster_back" type="sphere" size="0.04" pos="-0.26 0 {0.04 - WHEEL_RADIUS}" mass="0.3"
            friction="0.01" priority="1" rgba=".3 .3 .3 1" group="2"/>
      <site name="lidar" pos="0 0 {LIDAR_HEIGHT - WHEEL_RADIUS}" size="0.01" group="4"/>
      <body name="wheel_left" pos="0 0.25 0">
        <joint name="wheel_left" axis="0 1 0" armature="0.02"/>
        <geom type="cylinder" size="{WHEEL_RADIUS} 0.03" euler="{math.pi / 2} 0 0" mass="1.5" rgba=".08 .08 .08 1" group="2"/>
      </body>
      <body name="wheel_right" pos="0 -0.25 0">
        <joint name="wheel_right" axis="0 1 0" armature="0.02"/>
        <geom type="cylinder" size="{WHEEL_RADIUS} 0.03" euler="{math.pi / 2} 0 0" mass="1.5" rgba=".08 .08 .08 1" group="2"/>
      </body>
    </body>
    {"".join(person_xml(i, shirts[i]) for i in range(people))}
  </worldbody>
  <actuator>
    <velocity name="left" joint="wheel_left" kv="8" forcerange="-6 6"/>
    <velocity name="right" joint="wheel_right" kv="8" forcerange="-6 6"/>
  </actuator>
</mujoco>"""


# ---------------------------------------------------------------- the people

def pose_person(data, i, x, y, yaw, stride):
    """Put person i at x, y. stride = leg angle in radians, the legs swing opposite ways."""
    c, s = math.cos(yaw), math.sin(yaw)
    model = data.model
    torso = model.body(f"person{i}").mocapid[0]
    data.mocap_pos[torso] = x, y, 0
    data.mocap_quat[torso] = math.cos(yaw / 2), 0, 0, math.sin(yaw / 2)
    for k, side in enumerate((1, -1)):
        leg = model.body(f"person{i}_leg{k}").mocapid[0]
        data.mocap_pos[leg] = x - s * 0.09 * side, y + c * 0.09 * side, LEG
        pitch = np.array([math.cos(stride * side / 2), 0, math.sin(stride * side / 2), 0])
        mujoco.mju_mulQuat(data.mocap_quat[leg], data.mocap_quat[torso], pitch)


class RecordedPeople:
    """replay: both people keep the recorded distance to the robot, and swing their legs as recorded."""
    count = 2

    def __init__(self):
        self.t = HALLWAY["people_robot_frame"]["t"]
        self.people = HALLWAY["people_robot_frame"]["people"]

    def update(self, data, now, dt, robot_x):
        for i, p in enumerate(self.people):
            back_x, y = np.interp(now, self.t, p["x"]), np.interp(now, self.t, p["y"])
            # The rear leg reaches back as far as the recorded heel. At the closest point the legs swap.
            behind = np.array(p["heel_behind_back"])
            low, high = np.percentile(behind, [5, 95])
            swing = math.asin(min(0.9, (high + 0.04) / (LEG - 0.06)))
            swing *= np.clip((np.interp(now, self.t, behind) - low) / (high - low), 0, 1)
            steps_done = math.floor((now - p["foot_furthest_back_at"]) / p["step_time"] - 0.4)
            stride = swing if steps_done % 2 else -swing
            pose_person(data, i, robot_x + back_x + 0.11, y, 0.0, stride)


class VisitingPerson:
    """react: walk up to the robot, wait, turn around, leave. Doesn't look at what the robot does."""
    count = 1

    def __init__(self):
        self.x, self.speed, self.yaw, self.walked = 8.5, WALK_UP_SPEED, math.pi, 0.0
        self.phase, self.phase_start = "walks up", 0.0

    def _next(self, phase, now):
        self.phase, self.phase_start = phase, now

    def update(self, data, now, dt, robot_x):
        want = 0.0
        if self.phase == "walks up":
            braking = self.speed**2 / (2 * 2.5)
            if self.x - robot_x > WAIT_GAP + braking:
                want = WALK_UP_SPEED
            elif self.speed == 0:
                self._next("waits", now)
        elif self.phase == "waits" and now - self.phase_start > WAIT_TIME:
            self._next("turns", now)
        elif self.phase == "turns":
            self.yaw = max(0.0, math.pi * (1 - (now - self.phase_start) / 0.8))
            if self.yaw == 0:
                self._next("leaves", now)
        elif self.phase == "leaves":
            want = LEAVE_SPEED
        self.speed += np.clip(want - self.speed, -2.5 * dt, 2.5 * dt)   # people don't stop instantly either
        if self.speed < 1e-6:
            self.speed = 0.0
        self.x += math.cos(self.yaw) * self.speed * dt
        self.walked += self.speed * dt
        stride = 0.42 * min(1.0, self.speed) * math.sin(math.pi * self.walked / STEP_LENGTH)
        pose_person(data, 0, self.x, 0.0, self.yaw, stride)


PEOPLE = {"replay": RecordedPeople, "react": VisitingPerson}


# ---------------------------------------------------------------- the simulation

class Hallway:
    """World + LiDAR + detector + motor. Call step() until t reaches the duration."""

    def __init__(self, mode, cut_at=None, cut_for=1.5, obey_stop=True):
        self.mode = mode
        self.cut = (math.inf, math.inf) if cut_at is None else (cut_at, cut_at + cut_for)
        self.obey_stop = obey_stop   # False only in a test: proves that the person is in danger without the rule
        self.model = mujoco.MjModel.from_xml_string(world_xml(PEOPLE[mode].count))
        self.data = mujoco.MjData(self.model)

        ring, column = [a.ravel() for a in np.meshgrid(RINGS, COLUMNS, indexing="ij")]
        self.rays = np.c_[np.cos(ring) * np.cos(column), np.cos(ring) * np.sin(column), np.sin(ring)]
        self.site = self.model.site("lidar").id

        body = self.model.geom_bodyid
        robot = self.model.body("robot").id
        self.robot_geoms = {g for g in range(self.model.ngeom) if self.model.body_rootid[body[g]] == robot}
        self.person_geoms = {g for g in range(self.model.ngeom) if self.model.body(body[g]).name.startswith("person")}
        self.reset()

    def reset(self):
        """Back to the start."""
        mujoco.mj_resetData(self.model, self.data)
        self.noise = np.random.default_rng(0)
        self.people = PEOPLE[self.mode]()
        self.detector, self.motor = Detector(MIN_POINTS), Motor()
        self.points = np.zeros((0, 3))          # last scan, seen from the LiDAR
        self.points_world = np.zeros((0, 3))    # the same points in the world, for drawing
        self.distance, self.scans = math.inf, 0
        self.command, self.reason = self.motor.command(0.0)
        self.steps = 0
        self.touched = False
        self.people.update(self.data, 0.0, 0.0, 0.0)
        mujoco.mj_forward(self.model, self.data)

    @property
    def t(self):
        return self.steps * self.model.opt.timestep

    @property
    def robot_x(self):
        return self.data.qpos[0]

    @property
    def speed(self):
        return self.data.qvel[0]

    @property
    def lidar_on(self):
        return not self.cut[0] <= self.t < self.cut[1]

    def _every(self, period):
        return self.steps % round(period / self.model.opt.timestep) == 0

    def scan(self):
        """One LiDAR turn by ray casting: N x 3 points, seen from the LiDAR."""
        origin, axes = self.data.site_xpos[self.site], self.data.site_xmat[self.site].reshape(3, 3)
        dist, geom = np.empty(len(self.rays)), np.empty(len(self.rays), np.int32)
        see = np.array([1, 1, 0, 0, 0, 0], np.uint8)   # hallway and people, not the robot itself
        mujoco.mj_multiRay(self.model, self.data, origin, (self.rays @ axes.T).ravel(), see, 1, -1,
                           geom, dist, len(self.rays), 50.0)
        hit = geom >= 0
        dist = dist[hit] + self.noise.normal(0, RANGE_NOISE, hit.sum())
        points = self.rays[hit] * dist[:, None]
        return points, points @ axes.T + origin

    def step(self):
        now = self.t
        if self._every(LIDAR_PERIOD) and self.lidar_on:
            self.points, self.points_world = self.scan()
            self.scans += 1
            alert = self.detector.on_scan(self.points)
            if alert:
                self.distance, stop = alert
                self.motor.on_alert(stop and self.obey_stop, now)
                self.command, self.reason = self.motor.command(now)
        if self._every(MOTOR_PERIOD):
            self.command, self.reason = self.motor.command(now)

        self.data.ctrl[:] = self.command / WHEEL_RADIUS   # the wheels have limited force: braking takes time
        self.people.update(self.data, now, self.model.opt.timestep, self.robot_x)
        mujoco.mj_step(self.model, self.data)
        self.steps += 1
        for c in self.data.contact[:self.data.ncon]:
            pair = {c.geom1, c.geom2}
            self.touched |= bool(pair & self.robot_geoms and pair & self.person_geoms)

    def clearance(self):
        """Smallest gap between the robot's body and any person, in metres. 0 or less = touching."""
        return min(mujoco.mj_geomDistance(self.model, self.data, r, p, 5.0, None)
                   for r in self.robot_geoms for p in self.person_geoms)


# ---------------------------------------------------------------- what you see

GREEN, RED, AMBER = (.15, .75, .3), (.9, .2, .15), (.95, .65, .1)


def status(sim):
    """(word, colour) for the screen."""
    if sim.command > 0:
        return "GO", GREEN
    return ("STOP: no LiDAR data", AMBER) if sim.reason == "no LiDAR data" else ("STOP", RED)


def info(sim):
    """[(name, value)] for the screen."""
    far = "path is empty" if math.isinf(sim.distance) else f"{sim.distance:.2f} m"
    rows = [("Distance", far if sim.reason != "no LiDAR data" else f"unknown (last {far})")]
    if sim.mode == "replay":
        d = HALLWAY["distance"]
        rows.append(("In the recording", f"{np.interp(sim.t, d['t'], d['nearest']):.2f} m"))
    rows += [("Robot speed", f"{max(0.0, sim.speed):.2f} m/s"), ("Time", f"{sim.t:.1f} s")]
    return rows


def draw(sim, scene):
    """Add the LiDAR hits and the robot's path to a MuJoCo scene."""
    def add(kind, size, pos, rgba):
        if scene.ngeom < scene.maxgeom:
            mujoco.mjv_initGeom(scene.geoms[scene.ngeom], kind, size, pos, np.eye(3).ravel(), np.array(rgba, np.float32))
            scene.ngeom += 1

    box, sphere = mujoco.mjtGeom.mjGEOM_BOX, mujoco.mjtGeom.mjGEOM_SPHERE
    x, y = sim.data.qpos[0], sim.data.qpos[1]
    colour = status(sim)[1]
    # The path on the floor up to the stop distance, and a line at the go distance.
    middle, half = (MIN_X + STOP_DISTANCE) / 2, (STOP_DISTANCE - MIN_X) / 2
    add(box, [half, HALF_WIDTH, 0.002], [x + middle, y, 0.004], (*colour, 0.45))
    add(box, [0.012, HALF_WIDTH, 0.002], [x + GO_DISTANCE, y, 0.004], (1, 1, 1, 0.9))

    danger = in_path(sim.points)
    near = np.linalg.norm(sim.points, axis=1) < 12
    for points, every, size, rgba in (
            (sim.points_world[~danger & near], 17, 0.010, (.1, .45, .95, 1)),
            (sim.points_world[danger], 3, 0.013, (1, .1, .1, 1))):
        for p in points[::every]:
            add(sphere, [size, 0, 0], p, rgba)


def run_window(args):
    import mujoco.viewer

    sim = Hallway(args.mode, args.cut_lidar, args.cut_for)
    with mujoco.viewer.launch_passive(sim.model, sim.data, show_left_ui=False, show_right_ui=False) as viewer:
        viewer.cam.azimuth, viewer.cam.elevation, viewer.cam.distance = CAMERA
        while viewer.is_running():
            start, scans = time.perf_counter(), -1
            while viewer.is_running() and sim.t < DURATION[args.mode]:
                with viewer.lock():
                    while sim.t < time.perf_counter() - start and sim.t < DURATION[args.mode]:
                        sim.step()
                    viewer.cam.lookat[:] = sim.robot_x + 1.8, 0, 0.6
                    if sim.scans != scans:
                        viewer.user_scn.ngeom = 0
                        draw(sim, viewer.user_scn)
                        scans = sim.scans
                rows = [("", status(sim)[0]), *info(sim)]
                viewer.set_texts((mujoco.mjtFontScale.mjFONTSCALE_200, mujoco.mjtGridPos.mjGRID_TOPLEFT,
                                  "\n".join(r[0] for r in rows), "\n".join(r[1] for r in rows)))
                viewer.sync()
                time.sleep(1 / 60)
            time.sleep(1.0)
            with viewer.lock():
                sim.reset()   # play it again until the window is closed


CAMERA = (-3, -30, 5.6)   # azimuth, elevation, distance: behind the robot, looking down the hallway


def run_video(args):
    import imageio.v2 as imageio
    from PIL import Image, ImageDraw, ImageFont

    fps, (width, height) = 30, (1280, 720)
    sim = Hallway(args.mode, args.cut_lidar, args.cut_for)
    big, small = ImageFont.load_default(44), ImageFont.load_default(24)
    camera = mujoco.MjvCamera()
    camera.azimuth, camera.elevation, camera.distance = CAMERA
    path = Path(args.video)
    path.parent.mkdir(parents=True, exist_ok=True)
    last = None
    with mujoco.Renderer(sim.model, height, width) as renderer, \
            imageio.get_writer(path, fps=fps, codec="libx264", quality=8, macro_block_size=16) as video:
        for frame in range(round(DURATION[args.mode] * fps)):
            while sim.t <= frame / fps:
                sim.step()
            camera.lookat[:] = sim.robot_x + 1.8, 0, 0.6
            renderer.update_scene(sim.data, camera)
            draw(sim, renderer.scene)
            image = Image.fromarray(renderer.render())
            pen = ImageDraw.Draw(image, "RGBA")
            word, colour = status(sim)
            pen.rounded_rectangle((24, 24, 44 + max(360, pen.textlength(word, big) + 20), 88), 10,
                                  fill=tuple(int(255 * c) for c in colour))
            pen.text((42, 30), word, font=big, fill="white")
            rows = info(sim)
            pen.rounded_rectangle((24, 98, 424, 112 + 32 * len(rows)), 10, fill=(15, 18, 24, 190))
            for i, (name, value) in enumerate(rows):
                pen.text((42, 104 + 32 * i), name, font=small, fill=(190, 195, 205))
                pen.text((406, 104 + 32 * i), value, font=small, fill="white", anchor="ra")
            video.append_data(np.asarray(image))
            if word != last:
                print(f"{sim.t:5.2f} s  {word:20s} distance {sim.distance:.2f} m, speed {sim.speed:.2f} m/s")
                last = word
    print(f"saved {path}")


def main():
    parser = argparse.ArgumentParser(description="A robot in a real hallway that stops for people.")
    parser.add_argument("mode", choices=DURATION)
    parser.add_argument("--video", metavar="FILE.mp4", help="no window, save a video")
    parser.add_argument("--cut-lidar", type=float, metavar="T", help="cut the LiDAR data at T seconds")
    parser.add_argument("--cut-for", type=float, default=1.5, metavar="S", help="for how long (default 1.5 s)")
    args = parser.parse_args()
    run_video(args) if args.video else run_window(args)


if __name__ == "__main__":
    main()
