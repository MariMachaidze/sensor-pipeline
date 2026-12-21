"""Day 3 step 11: the planting and the triage search, with made-up times (no ROS)."""
import struct

from bag_report import header_stamp
from plant_problems import S, FifoDelay, Planter, shift_stamp
from triage import clock_ahead, grade, late, missing, silent_edges

CAMERA = [i / 30 for i in range(150)]                  # 5 s of a 30-per-second camera


def test_a_cut_is_found_as_missing_messages():
    stamps = [t for t in CAMERA if not 2.5 <= t < 3.0]  # 15 pictures cut out
    found = missing('cam', [s + 0.04 for s in stamps], stamps)
    assert len(found) == 1
    assert found[0]['kind'] == 'missing' and found[0]['text'].startswith('~15 missing')
    assert abs(found[0]['start'] - 2.507) < 0.01      # the last picture before the cut, recorded 40 ms later


def test_a_topic_that_stops_early_is_found_but_a_slow_one_is_not():
    stopped = silent_edges('cam', [t for t in CAMERA if t < 3.5], duration=5.0)
    assert [f['kind'] for f in stopped] == ['stopped']
    lidar = [0.05 + i / 10 for i in range(49)]          # 10 per second, last one 0.15 s before the end
    assert silent_edges('lidar', lidar, duration=5.0) == []


def test_a_delay_is_found_as_late_and_jitter_is_not():
    stamps = CAMERA
    jitter = [s + 0.057 + (0.015 if i % 2 else -0.015) for i, s in enumerate(stamps)]   # +-15 ms
    assert late('cam', jitter, stamps) == []
    delayed = [t + (0.2 if 1.0 <= s < 2.0 else 0) for t, s in zip(jitter, stamps)]
    found = late('cam', delayed, stamps)
    assert len(found) == 1
    assert found[0]['text'].startswith('30 messages')
    assert missing('cam', delayed, stamps) == []        # delayed is not missing: the sensor clock has no gap


def test_a_clock_ahead_is_found_and_a_normal_one_is_not():
    assert clock_ahead('lidar', [s + 0.025 for s in CAMERA], CAMERA) == []
    found = clock_ahead('lidar', [s + 0.025 - 0.5 for s in CAMERA], CAMERA)
    assert found and found[0]['text'].startswith('stamps 475 ms ahead')


def test_fifo_delay_holds_the_window_back_and_nothing_overtakes():
    delay = FifoDelay(1 * S, 2 * S, S // 5)              # 200 ms, from 1 s to 2 s
    times = [round(t * S) for t in CAMERA]
    out = [delay.time(t) for t in times]
    assert all(b >= a for a, b in zip(out, out[1:]))     # never out of order
    assert out[45] == times[45] + S // 5                 # 1.5 s: 200 ms late
    assert out[60] == out[59]                            # 2.0 s: waits for the queue to drain
    assert out[100] == times[100]                        # later: on time again


def test_shift_stamp_moves_only_the_stamp():
    data = bytes([0, 1, 0, 0]) + struct.pack('<iI', 100, 900_000_000) + b'rest of the message'
    moved = shift_stamp(data, 0.5)
    assert abs(header_stamp(moved) - 101.4) < 1e-9
    assert moved[12:] == data[12:] and len(moved) == len(data)


def test_planter_cuts_and_stops_only_its_topics():
    plant = Planter([dict(kind='missing', topic='depth', start=2.5, end=3.0),
                     dict(kind='stopped', topic='right', start=3.5, end=None)], bag_start_ns=0)
    assert plant('depth', b'x', round(2.7 * S)) is None
    assert plant('depth', b'x', round(3.1 * S)) == (round(3.1 * S), b'x')
    assert plant('right', b'x', round(4.0 * S)) is None
    assert plant('other', b'x', round(2.7 * S)) == (round(2.7 * S), b'x')


def test_grading_tells_found_missed_already_there_and_false_alarms():
    key = [dict(kind='missing', topic='depth', start=2.5, end=3.0),
           dict(kind='stopped', topic='right', start=3.5, end=5.0)]
    found = [dict(kind='missing', topic='rgb', start=1.71, end=1.77),       # also in the original
             dict(kind='missing', topic='depth', start=2.49, end=3.03),     # planted: found
             dict(kind='late', topic='left', start=4.0, end=4.1)]           # nobody planted this
    baseline = [dict(kind='missing', topic='rgb', start=1.71, end=1.77)]
    hits, already, false_alarms = grade(found, key, baseline)
    assert [hit for _, hit in hits] == [1, None]                            # depth found, right missed
    assert already == [0] and false_alarms == [2]
