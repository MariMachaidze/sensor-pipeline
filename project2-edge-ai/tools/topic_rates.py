#!/usr/bin/env python3
"""Day 3 step 9: count what arrives while a bag is replayed (ros2 bag play), one line per topic.

It subscribes to every topic in the bag RAW: each message stays as bytes and is only counted.
Unpacking 6.9 MB pictures into Python objects would make this counter the slow part, not the replay.
Stops 2 s after the last message (or after max_seconds). Prints READY once it listens.

Usage (edge-ros container, ROS sourced):  python3 tools/topic_rates.py BAG PLAY_RATE [max_seconds]
"""
import sys
import time

import rclpy
import rosbag2_py
from rclpy.qos import qos_profile_sensor_data
from rosidl_runtime_py.utilities import get_message


def main():
    if len(sys.argv) < 3:
        raise SystemExit(__doc__)
    bag, play_rate = sys.argv[1], float(sys.argv[2])
    limit = float(sys.argv[3]) if len(sys.argv) > 3 else 60
    info = rosbag2_py.Info().read_metadata(bag, '')
    duration = info.duration.nanoseconds * 1e-9
    topics = {t.topic_metadata.name: (t.topic_metadata.type, t.message_count) for t in info.topics_with_message_count}

    rclpy.init()
    node = rclpy.create_node('topic_rates')
    arrivals = {name: [] for name in topics}
    for name, (type_name, _) in topics.items():
        # Best effort: never slows the player down; a message we can't keep up with is simply missed.
        node.create_subscription(get_message(type_name), name,
                                 lambda data, name=name: arrivals[name].append(time.monotonic()),
                                 qos_profile_sensor_data, raw=True)
    print('READY', flush=True)
    start = time.monotonic()
    while rclpy.ok() and time.monotonic() - start < limit:
        rclpy.spin_once(node, timeout_sec=0.1)
        last = max((a[-1] for a in arrivals.values() if a), default=None)
        if last is not None and time.monotonic() - last > 2:
            break

    print(f'REPLAY at {play_rate:g}x: the bag is {duration:.2f} s, so it should take {duration / play_rate:.2f} s')
    print(f'  {"topic":<29} {"arrived":>7} {"in bag":>6} {"rate Hz":>7} {"expected":>8}')
    got = sent = 0
    first = min((a[0] for a in arrivals.values() if a), default=0)
    last = max((a[-1] for a in arrivals.values() if a), default=0)
    for name in sorted(topics):
        a, (_, count) = arrivals[name], topics[name]
        got, sent = got + len(a), sent + count
        rate = (len(a) - 1) / (a[-1] - a[0]) if len(a) > 1 and a[-1] > a[0] else None
        want = count / duration * play_rate if count > 1 else None
        print(f'  {name:<29} {len(a):>7} {count:>6} {f"{rate:.1f}" if rate else "-":>7} '
              f'{f"{want:.1f}" if want else "-":>8}')
    print(f'  RESULT {got} of {sent} messages arrived | first to last {last - first:.2f} s '
          f'(should be about {duration / play_rate:.2f})', flush=True)
    node.destroy_node()
    rclpy.try_shutdown()


if __name__ == '__main__':
    main()
