"""Day 3 step 10: the black box's ring buffer, with made-up times (no ROS)."""
from health.ring import OnePer, TimeRing

S = 1_000_000_000   # one second in nanoseconds


def test_keeps_only_the_last_30_seconds():
    ring = TimeRing(seconds=30, max_bytes=10**9)
    for i in range(451):                       # one message every 0.1 s, from 0 s to 45 s
        ring.push(i * S // 10, '/a', b'x')
    assert ring.items[0][0] == 15 * S          # 45 - 30: everything older fell out
    assert len(ring.items) == 301              # 15.0, 15.1, ... 45.0
    assert ring.seconds_held() == 30.0


def test_over_budget_the_oldest_go_first():
    ring = TimeRing(seconds=30, max_bytes=1000)
    for i in range(15):                        # 15 x 100 bytes, all within 30 s, budget 1000
        ring.push(i * S, '/a', bytes(100))
    assert len(ring.items) == 10
    assert ring.items[0][0] == 5 * S           # 0..4 dropped, the newest 10 kept
    assert ring.bytes == 1000
    assert ring.dropped_for_space == 5


def test_snapshot_forgets_old_messages_even_when_nothing_new_came():
    ring = TimeRing(seconds=30, max_bytes=10**9)
    for i in range(11):                        # messages at 0..10 s, then silence
        ring.push(i * S, '/a', b'x')
    saved = ring.snapshot(now_ns=35 * S)       # error at 35 s: only 5 s and later count
    assert [t for t, _, _ in saved] == [s * S for s in range(5, 11)]


def test_snapshot_shares_the_bytes_and_stays_put():
    ring = TimeRing(seconds=30, max_bytes=10**9)
    picture = bytes(6_912_000)                 # one 1920 x 1200 x 3 picture
    ring.push(0, '/camera', picture)
    saved = ring.snapshot(now_ns=0)
    assert saved[0][2] is picture              # the same object: 6.9 MB not copied
    for i in range(1, 40):                     # the ring moves on: the picture falls out of it
        ring.push(i * S, '/a', b'x')
    assert ring.items[0][2] is not picture
    assert saved[0][2] is picture              # the saved list still has it


def test_one_picture_per_second_from_30_per_second():
    keep = OnePer(seconds=1.0)
    kept = [i for i in range(300) if keep.keep(i * S // 30)]   # 10 s of pictures at 30 per second
    assert len(kept) == 10
    assert all(b - a >= 30 for a, b in zip(kept, kept[1:]))     # at least 1 s apart
