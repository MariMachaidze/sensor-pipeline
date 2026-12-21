#!/usr/bin/env python3
"""Day 3 step 10: does the black box bag hold the 30 s before the error?

Reads the bag the black box saved and checks three things:
  1. the /error message is in it, and nothing comes after it
  2. nothing is older than 30 s before the error (the ring forgot that)
  3. the 30 s are all there: the oldest message is from (almost) 30 s before the error
Then it tells the story in the bag: when the pictures, the boxes and the health status last came.
All times are recorded times: when the message reached the black box.

Usage (edge-ros container, ROS sourced): python3 tools/check_black_box.py BAG [seconds] [timeline.csv]
timeline.csv gets every message's time, for the picture (tools/plot_black_box.py).
"""
import csv
import sys

from bag_report import read_bag, report     # step 9: the rate and gap table

TOLERANCE_S = 0.5     # "almost 30 s": boxes come every 33 ms, so the oldest should be within this


def messages(uri, topic):
    """Every message of one topic, unpacked: [(recorded time in s, message), ...]."""
    import rosbag2_py
    from rclpy.serialization import deserialize_message
    from rosidl_runtime_py.utilities import get_message

    reader = rosbag2_py.SequentialReader()
    reader.open(rosbag2_py.StorageOptions(uri=uri, storage_id='mcap'), rosbag2_py.ConverterOptions('', ''))
    types = {t.name: t.type for t in reader.get_all_topics_and_types()}
    if topic not in types:
        return []
    reader.set_filter(rosbag2_py.StorageFilter(topics=[topic]))
    found = []
    while reader.has_next():
        _, data, recorded_ns = reader.read_next()
        found.append((recorded_ns * 1e-9, deserialize_message(data, get_message(types[topic]))))
    return found


def main():
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    uri, seconds = sys.argv[1], float(sys.argv[2]) if len(sys.argv) > 2 else 30.0
    report(uri)                                   # step 9's table: counts, rates, gaps
    _, topics, _, _ = read_bag(uri)

    errors = messages(uri, '/error')
    if not errors:
        print('CHECK the bag holds the 30 s before the error: NO (no /error message in it)')
        sys.exit(1)
    error_t, error = errors[-1]
    print(f'\nTHE ERROR "{error.data}"')
    print(f'  {"topic":<20} {"count":>5}  {"oldest":>7}  {"newest":>7}   (seconds before the error)')
    for name, t in sorted(topics.items()):
        print(f'  {name:<20} {len(t["times"]):>5}  {error_t - t["times"][0]:>7.2f}  {error_t - t["times"][-1]:>7.2f}')

    # The story the bag tells: was it the camera, the detector, or the computer?
    print('\nTHE STORY')
    health = [(t, m.status[0]) for t, m in messages(uri, '/diagnostics')]
    names = {0: 'OK', 1: 'WARN', 2: 'ERROR', 3: 'STALE'}
    levels = [names[s.level[0]] for _, s in health]
    print(f'  health, one status a second: {" ".join(levels)}')
    for t, s in health[-2:]:
        print(f'    {error_t - t:4.1f} s before: {names[s.level[0]]:<5} {s.message} | '
              + ', '.join(f'{v.key} {v.value}' for v in s.values))
    for name, what in (('/detections', 'boxes'), ('/camera/image_raw', 'pictures (one per second kept)')):
        if name in topics:
            print(f'  last {what}: {error_t - topics[name]["times"][-1]:.2f} s before the error')

    oldest = min(t['times'][0] for t in topics.values())
    newest = max(t['times'][-1] for t in topics.values())
    after = newest - error_t
    held = error_t - oldest
    checks = [('/error is the newest message', after <= 0),
              (f'nothing older than {seconds:g} s', held <= seconds),
              (f'the full {seconds:g} s are there (oldest {held:.2f} s before)', held >= seconds - TOLERANCE_S)]
    print('\nCHECK ' + ' | '.join(f'{what}: {"yes" if ok else "NO"}' for what, ok in checks))
    print(f'CHECK the bag holds the {seconds:g} s before the error: {"yes" if all(ok for _, ok in checks) else "NO"}')

    if len(sys.argv) > 3:
        # Every message: when it reached the black box, and (boxes, pictures) its camera stamp, both as
        # seconds before the error. Same computer, same clock, so the two can be compared.
        rows = [(name, error_t - when, '' if not t['stamps'] else f'{error_t - t["stamps"][i]:.4f}', '')
                for name, t in topics.items() if name not in ('/diagnostics', '/error')
                for i, when in enumerate(t['times'])]
        rows += [('/diagnostics', error_t - when, '', names[s.level[0]]) for when, s in health]
        rows += [('/error', error_t - when, '', m.data) for when, m in errors]
        with open(sys.argv[3], 'w', newline='') as f:
            out = csv.writer(f)
            out.writerow(['topic', 'seconds_before_error', 'stamp_before_error', 'note'])
            out.writerows((name, f'{before:.4f}', stamp, note) for name, before, stamp, note in sorted(rows))


if __name__ == '__main__':
    main()
