"""Day 3 step 8: every health rule, checked with made-up numbers (no ROS needed).
Run: python3 -m pytest ros2_ws/src/health/test -q   (from the project2-edge-ai folder, in edge-ros)
"""
from dataclasses import replace

from health.rules import ERROR, OK, WARN, Limits, Second, judge

LIMITS = Limits()
# A healthy second, like step 7's best run: 30 fps, 24 ms, 1.6 of 2 CPUs, 100 of 2048 MB.
GOOD = Second(fps=30, latency_ms=24, since_last_s=0.03, running=True,
              cpu_used=1.6, cpu_limit=2, ram_mb=100, ram_limit_mb=2048)


def test_healthy_second_is_ok():
    assert judge(GOOD, LIMITS) == (OK, [])


def test_too_few_pictures_is_a_warning():
    level, reasons = judge(replace(GOOD, fps=23.9), LIMITS)
    assert level == WARN and reasons == ['23.9 fps < 24']


def test_fps_is_judged_on_the_number_the_line_shows():
    # 23.96 is shown as 24.0: it must not say "24.0 fps < 24".
    assert judge(replace(GOOD, fps=23.96), LIMITS) == (OK, [])


def test_old_boxes_are_a_warning():
    level, reasons = judge(replace(GOOD, latency_ms=115), LIMITS)
    assert level == WARN and reasons == ['boxes 115 ms old > 50']


def test_cpu_at_the_limit_is_a_warning():
    # Step 7's cut: the container may use 0.5 CPU and the detector uses all of it.
    level, reasons = judge(replace(GOOD, cpu_used=0.49, cpu_limit=0.5), LIMITS)
    assert level == WARN and reasons == ['CPU at its limit']


def test_memory_near_the_limit_is_a_warning():
    level, reasons = judge(replace(GOOD, ram_mb=125, ram_limit_mb=128), LIMITS)
    assert level == WARN and reasons == ['memory near its limit']


def test_every_problem_is_listed_not_only_the_first():
    level, reasons = judge(replace(GOOD, fps=10, latency_ms=115, cpu_used=0.5, cpu_limit=0.5), LIMITS)
    assert level == WARN and len(reasons) == 3


def test_no_boxes_for_two_seconds_is_an_error_even_if_running():
    # The camera stopped: the detector is alive but blind.
    level, reasons = judge(replace(GOOD, fps=0, latency_ms=None, since_last_s=2.5), LIMITS)
    assert level == ERROR and reasons == ['no boxes for 2.5 s']


def test_dead_detector_is_an_error():
    level, reasons = judge(replace(GOOD, running=False, fps=0, latency_ms=None, since_last_s=3), LIMITS)
    assert level == ERROR and reasons == ['detector not running', 'no boxes for 3.0 s']


def test_start_up_is_a_warning_not_an_error():
    # No boxes yet: the model is still loading. Not blind yet, just not ready.
    level, reasons = judge(replace(GOOD, fps=0, latency_ms=None, since_last_s=None), LIMITS)
    assert level == WARN and reasons == ['waiting for the first boxes']
