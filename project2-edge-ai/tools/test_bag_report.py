"""Day 3 step 9: the bag report's calculations, checked with made-up times (no ROS, no bag).
Run: python3 -m pytest tools/test_bag_report.py -q   (from the project2-edge-ai folder)
"""
import struct

import pytest

from bag_report import find_gaps, header_stamp, rate_hz

CAMERA = [i / 30 for i in range(150)]          # 150 pictures, exactly 30 per second


def test_rate_of_a_steady_camera():
    assert rate_hz(CAMERA) == pytest.approx(30.0)


def test_rate_needs_two_messages():
    assert rate_hz([]) is None and rate_hz([5.0]) is None


def test_a_steady_camera_has_no_gaps():
    assert find_gaps(CAMERA) == []


def test_one_missing_picture_is_one_gap_of_two_steps():
    times = CAMERA[:50] + CAMERA[51:]          # picture 50 lost
    gaps = find_gaps(times)
    assert len(gaps) == 1
    before, pause = gaps[0]
    assert before == pytest.approx(49 / 30) and pause == pytest.approx(2 / 30)


def test_small_jitter_is_not_a_gap():
    # Each picture up to 20% early or late: normal timing noise, not a gap.
    times = [t + (0.2 if i % 2 else -0.2) / 30 for i, t in enumerate(CAMERA)]
    assert find_gaps(times) == []


def test_header_stamp_from_raw_bytes():
    # 4 bytes "little-endian CDR", then sec and nanosec, then the rest of the message.
    data = bytes([0, 1, 0, 0]) + struct.pack('<iI', 1677623038, 421222912) + b'rest of the message'
    assert header_stamp(data) == pytest.approx(1677623038.421222912)
