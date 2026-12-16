"""Run:  .venv/bin/python -m pytest -q"""
import ctypes
import math
import shutil
import subprocess
from argparse import Namespace
from pathlib import Path

import mujoco
import numpy as np
import pytest

import sim
from stop_logic import Detector, StopDecider, in_path, nearest_obstacle

CPP = Path(__file__).parent.parent / "project1-sensor-pipe/ros2_ws/src/obstacle_stop/include"


def run(mode, until=None, **options):
    """Drive a whole scenario. Returns the hallway and a log with one row per 0.02 s."""
    hallway, log = sim.Hallway(mode, **options), []
    while hallway.t < (until or sim.DURATION[mode]):
        hallway.step()
        if hallway.steps % 10 == 0:
            log.append((hallway.t, hallway.robot_x, hallway.speed, hallway.command > 0, hallway.clearance()))
    names = ("t", "x", "speed", "go", "gap")
    return hallway, {name: np.array(column) for name, column in zip(names, zip(*log))}


@pytest.fixture(scope="module")
def react():
    return run("react")


@pytest.fixture(scope="module")
def replay():
    return run("replay")


# ---------------------------------------------------------------- react

def test_robot_never_touches_the_person(react):
    hallway, log = react
    assert not hallway.touched
    assert log["gap"].min() > 0.2


def test_without_the_stop_rule_the_robot_hits_the_person():
    """Proves that the test above can fail: same person, but the robot ignores STOP."""
    hallway, _ = run("react", until=9, obey_stop=False)
    assert hallway.touched


def test_robot_brakes_before_the_person_stops_walking(react):
    """It's the robot that stops in time, not the person who saves it."""
    _, log = react
    stop = np.flatnonzero(~log["go"] & (log["t"] > 1))[0]
    standing = stop + np.flatnonzero(np.abs(log["speed"][stop:]) < 0.01)[0]
    assert log["speed"][stop - 5] > 0.45                         # it really was driving
    assert 0 < log["x"][standing] - log["x"][stop] < 0.15        # braking takes distance, but not much
    assert log["gap"][standing] > 0.7                            # the person is still on the way


def test_robot_drives_again_when_the_path_is_free(react):
    _, log = react
    waiting = (log["t"] > 6) & (log["t"] < 9)
    assert not log["go"][waiting].any() and np.abs(log["speed"][waiting]).max() < 0.01
    assert log["go"][-1] and log["speed"][-1] > 0.45
    assert log["x"][-1] > log["x"][waiting][-1] + 1


# ---------------------------------------------------------------- LiDAR cut

def test_robot_stops_without_lidar_data_and_drives_again_after():
    hallway, log = run("react", until=4.2, cut_at=2.0, cut_for=1.0)
    t, speed = log["t"], log["speed"]
    assert speed[t < 2.0][-1] > 0.45
    # Data older than 0.5 s, plus one motor check (0.05 s), plus braking.
    assert np.abs(speed[(t > 2.9) & (t < 3.0)]).max() < 0.01
    assert not log["go"][(t > 2.56) & (t < 3.0)].any()
    assert speed[(t > 3.5) & (t < 4.0)].min() > 0.45


def test_an_empty_scan_is_not_a_free_path():
    assert Detector(5).on_scan(np.zeros((0, 3))) is None
    assert Detector(5).on_scan(np.full((10, 3), np.nan)) is None


# ---------------------------------------------------------------- replay

def test_replay_matches_the_recording(replay):
    """Same distance and the same moment of GO as the real stop rules on the real scans."""
    _, log = replay
    real = sim.HALLWAY["distance"]
    hallway, errors = sim.Hallway("replay"), []
    while hallway.t < sim.DURATION["replay"]:
        scans = hallway.scans
        now = hallway.t
        hallway.step()
        if hallway.scans != scans:
            errors.append(hallway.distance - np.interp(now, real["t"], real["nearest"]))
    assert np.abs(errors).mean() < 0.08
    real_go = real["t"][real["stop"].index(False)]
    assert abs(log["t"][log["go"].argmax()] - real_go) < 0.25
    assert not hallway.touched


# ---------------------------------------------------------------- the simulated LiDAR

def test_fast_ray_casting_agrees_with_single_rays():
    """mj_multiRay can look through long walls. Compare it with mj_ray, one ray at a time."""
    hallway = sim.Hallway("react")
    hallway.noise = Namespace(normal=lambda mean, sigma, n: np.zeros(n))
    see, geom = np.array([1, 1, 0, 0, 0, 0], np.uint8), np.zeros(1, np.int32)
    for until in (0.1, 4.0, 8.0, 16.0):
        while hallway.t < until:
            hallway.step()
        mujoco.mj_forward(hallway.model, hallway.data)
        _, world = hallway.scan()
        origin = hallway.data.site_xpos[hallway.site].copy()
        axes = hallway.data.site_xmat[hallway.site].reshape(3, 3)
        single = np.array([mujoco.mj_ray(hallway.model, hallway.data, origin, ray, see, 1, -1, geom)
                           for ray in hallway.rays @ axes.T])
        single = single[(single >= 0) & (single <= 50)]
        assert len(single) == len(world)
        assert np.allclose(np.linalg.norm(world - origin, axis=1), single, atol=1e-3)


# ---------------------------------------------------------------- same rules as the C++

@pytest.mark.skipif(not shutil.which("clang++") or not CPP.exists(), reason="needs clang++ and the ROS package")
def test_same_answers_as_the_cpp_header(tmp_path):
    source = tmp_path / "wrap.cpp"
    source.write_text("""
        #include "obstacle_stop/obstacle_logic.hpp"
        extern "C" bool path(float x, float y, float z) { return in_path(Path{}, x, y, z); }
        extern "C" float nearest(const float* d, int n, int min_points) {
            return nearest_obstacle(std::vector<float>(d, d + n), min_points);
        }
        extern "C" void decide(const float* d, int n, bool* stopped) {
            StopDecider decider(2.0f, 2.3f, 2);
            for (int i = 0; i < n; ++i) stopped[i] = decider.update(d[i]);
        }""")
    library = tmp_path / "wrap.dylib"
    subprocess.run(["clang++", "-std=c++17", "-shared", "-fPIC", "-I", CPP, source, "-o", library], check=True)
    cpp = ctypes.CDLL(str(library))
    cpp.path.argtypes, cpp.path.restype = [ctypes.c_float] * 3, ctypes.c_bool
    cpp.nearest.restype = ctypes.c_float
    floats = ctypes.POINTER(ctypes.c_float)

    random = np.random.default_rng(1)
    points = random.uniform((0, -0.7, -0.8), (1, 0.7, 1), (5000, 3)).astype(np.float32)
    assert in_path(points).tolist() == [cpp.path(*map(float, p)) for p in points]

    for n in (0, 3, 4, 5, 6, 50):
        d = random.uniform(0.4, 5, n).astype(np.float32)
        assert nearest_obstacle(d, 5) == cpp.nearest(d.ctypes.data_as(floats), n, 5)

    d = np.clip(2.15 + np.cumsum(random.normal(0, 0.15, 5000)) % 1.0 - 0.5, 0.4, 5).astype(np.float32)
    d[::97] = math.inf
    answers = np.zeros(len(d), np.bool_)
    cpp.decide(d.ctypes.data_as(floats), len(d), answers.ctypes.data_as(ctypes.POINTER(ctypes.c_bool)))
    decider = StopDecider()
    assert [decider.update(float(x)) for x in d] == answers.tolist()
    assert 100 < np.count_nonzero(np.diff(answers)) < 4900   # it did change its mind, many times


# ---------------------------------------------------------------- video

def test_video_is_saved(tmp_path, monkeypatch):
    import imageio.v2 as imageio
    monkeypatch.setitem(sim.DURATION, "react", 0.5)
    file = tmp_path / "short.mp4"
    sim.run_video(Namespace(mode="react", video=str(file), cut_lidar=None, cut_for=1.5))
    frames = [np.asarray(frame) for frame in imageio.get_reader(file)]
    assert len(frames) == 15 and frames[-1].shape == (720, 1280, 3) and frames[-1].std() > 20
