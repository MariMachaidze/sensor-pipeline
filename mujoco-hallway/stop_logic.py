"""The robot's stop rules, in Python. No MuJoCo in here, so it's easy to test.

Same rules as the ROS 2 package project1-sensor-pipe/ros2_ws/src/obstacle_stop:
obstacle_logic.hpp (Path, in_path, nearest_obstacle, StopDecider), detector.cpp and motor.cpp.
test_sim.py compiles the real C++ header and checks that both give the same answers.
"""
import math

import numpy as np

# The space the robot is about to drive through, in metres, seen from the LiDAR.
MIN_X = 0.35        # where the robot's front is
HALF_WIDTH = 0.35   # further left or right is beside us (the walls)
MIN_Z = -0.40       # lower is the floor
MAX_Z = 0.60        # higher is above the robot

STOP_DISTANCE = 2.0
GO_DISTANCE = 2.3
SCANS_NEEDED = 2
DRIVE_SPEED = 0.5     # m/s
MAX_DATA_AGE = 0.5    # s, older than this = no data = stop


def in_path(points):
    """True for every point (N x 3) that the robot could hit."""
    x, y, z = points[:, 0], points[:, 1], points[:, 2]
    return (x > MIN_X) & (np.abs(y) < HALF_WIDTH) & (z > MIN_Z) & (z < MAX_Z)


def nearest_obstacle(distances, min_points):
    """The min_points-th closest distance, so a stray point is ignored. Too few points = path is empty."""
    if min_points == 0 or len(distances) < min_points:
        return math.inf
    return float(np.partition(distances, min_points - 1)[min_points - 1])


class StopDecider:
    """Decides stop or go. Needs the same answer several scans in a row before it changes its mind."""

    def __init__(self, stop_distance=STOP_DISTANCE, go_distance=GO_DISTANCE, scans_needed=SCANS_NEEDED):
        self.stop_distance, self.go_distance, self.scans_needed = stop_distance, go_distance, scans_needed
        self.in_a_row = 0
        self.stopped = True   # safe start

    def update(self, distance):
        wants_change = distance > self.go_distance if self.stopped else distance < self.stop_distance
        self.in_a_row = self.in_a_row + 1 if wants_change else 0
        if self.in_a_row >= self.scans_needed:
            self.stopped = not self.stopped
            self.in_a_row = 0
        return self.stopped


class Detector:
    """One LiDAR scan in, (distance, stop) out."""

    def __init__(self, min_points):
        self.min_points = min_points
        self.decider = StopDecider()

    def on_scan(self, points):
        points = points[np.isfinite(points).all(axis=1)]
        if len(points) == 0:
            return None   # a blind sensor, NOT a free path: stay silent, the motor then stops itself
        distance = nearest_obstacle(points[in_path(points), 0], self.min_points)
        return distance, self.decider.update(distance)


class Motor:
    """Gives the wanted speed. Drives only while fresh alerts say the path is free."""

    def __init__(self):
        self.last_alert_time = -math.inf   # long ago, so we start stopped
        self.must_stop = True

    def on_alert(self, stop, now):
        self.last_alert_time = now
        self.must_stop = stop

    def command(self, now):
        """(speed in m/s, reason)"""
        if now - self.last_alert_time > MAX_DATA_AGE:
            return 0.0, "no LiDAR data"
        if self.must_stop:
            return 0.0, "obstacle"
        return DRIVE_SPEED, "path is free"
