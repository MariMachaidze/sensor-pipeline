#!/usr/bin/env python3
"""Day 3 step 11: plant problems in a real recording, for the triage tool to find.

Copies the r2b hallway bag message by message into a new MCAP bag, and on the way plants four
classic robot failures (the answer key, PROBLEMS below, is also saved as JSON):
  missing      the depth camera drops out for 0.5 s (a RealSense on a busy USB link)
  stopped      the right camera's driver crashes at 3.5 s and never comes back
  late         the left camera is delivered 200 ms late for 1 s (a busy CPU); nothing is lost
  clock_ahead  the lidar's clock runs 0.5 s ahead (it lost its time sync)
Times are seconds after the bag starts, on the recorded clock.

The triage tool (tools/triage.py) never reads the key: only the grading at the very end does.

Usage (edge-ros container, ROS sourced): python3 tools/plant_problems.py SOURCE_BAG OUT_BAG KEY.json
"""
import heapq
import json
import struct
import sys
import time

PROBLEMS = [
    dict(kind='missing', topic='d455_1_depth_image', start=2.5, end=3.0,
         story='the depth camera drops out for 0.5 s (a RealSense on a busy USB link)'),
    dict(kind='stopped', topic='hawk_0_right_rgb_image', start=3.5, end=None,
         story="the right camera's driver crashes at 3.5 s and never comes back"),
    dict(kind='late', topic='hawk_0_left_rgb_image', start=1.0, end=2.0, delay=0.2,
         story='the left camera is delivered 200 ms late for 1 s (a busy CPU); nothing is lost'),
    dict(kind='clock_ahead', topic='pandar_xt_32_0_lidar', start=0.0, end=None, offset=0.5,
         story="the lidar's clock runs 0.5 s ahead (it lost its time sync)"),
]
S = 1_000_000_000     # one second in nanoseconds


# ---- The planting: plain Python, no ROS, so tests can check it ----

class FifoDelay:
    """Holds messages from [start, end) back by `delay`. First in, first out: a message after the
    window can't overtake the delayed ones, so the queue drains right after the window, as a real one does."""

    def __init__(self, start_ns, end_ns, delay_ns):
        self.start, self.end, self.delay = start_ns, end_ns, delay_ns
        self.last = 0

    def time(self, t_ns):
        new = t_ns + self.delay if self.start <= t_ns < self.end else t_ns
        self.last = max(new, self.last)
        return self.last


def shift_stamp(data, seconds):
    """The same message with its header stamp moved by `seconds` (the stamp: bytes 4-12, see step 9)."""
    order = '<' if data[1] == 1 else '>'
    sec, nanosec = struct.unpack_from(order + 'iI', data, 4)
    total = sec * S + nanosec + round(seconds * S)
    out = bytearray(data)
    struct.pack_into(order + 'iI', out, 4, total // S, total % S)
    return bytes(out)


class Planter:
    """Decides, message by message, what happens to it: (new recorded time, bytes), or None = dropped."""

    def __init__(self, problems, bag_start_ns):
        self.by_topic = {p['topic']: p for p in problems}
        self.start = bag_start_ns
        self.delays = {p['topic']: FifoDelay(bag_start_ns + round(p['start'] * S), bag_start_ns + round(p['end'] * S),
                                             round(p['delay'] * S))
                       for p in problems if p['kind'] == 'late'}
        self.dropped = {p['topic']: 0 for p in problems}

    def __call__(self, topic, data, t_ns):
        p = self.by_topic.get(topic)
        if p is None:
            return t_ns, data
        after = (t_ns - self.start) / S                     # seconds after the bag starts
        if p['kind'] == 'missing' and p['start'] <= after < p['end']:
            self.dropped[topic] += 1
            return None
        if p['kind'] == 'stopped' and after >= p['start']:
            self.dropped[topic] += 1
            return None
        if p['kind'] == 'late':
            return self.delays[topic].time(t_ns), data
        if p['kind'] == 'clock_ahead':
            return t_ns, shift_stamp(data, p['offset'])
        return t_ns, data


# ---- Copying the bag (needs ROS) ----

def main():
    if len(sys.argv) != 4:
        raise SystemExit(__doc__)
    import rosbag2_py

    source, out, key_path = sys.argv[1:]
    started = time.monotonic()
    info = rosbag2_py.Info().read_metadata(source, '')
    reader = rosbag2_py.SequentialCompressionReader() if info.compression_format else rosbag2_py.SequentialReader()
    reader.open(rosbag2_py.StorageOptions(uri=source, storage_id=info.storage_identifier),
                rosbag2_py.ConverterOptions('', ''))
    writer = rosbag2_py.SequentialWriter()          # MCAP, squeezed with zstd in chunks (as step 9)
    writer.open(rosbag2_py.StorageOptions(uri=out, storage_id='mcap', storage_preset_profile='zstd_fast'),
                rosbag2_py.ConverterOptions('', ''))
    for topic in reader.get_all_topics_and_types():
        writer.create_topic(topic)                      # same names, types and QoS as the original

    plant = Planter(PROBLEMS, info.starting_time.nanoseconds)
    waiting = []                                        # delayed messages, earliest first (a heap)
    written = order = 0
    while reader.has_next():
        topic, data, t_ns = reader.read_next()          # the file gives messages in time order
        planted = plant(topic, data, t_ns)
        if planted is None:
            continue
        heapq.heappush(waiting, (planted[0], order, topic, planted[1]))
        order += 1
        # Nothing read later can be earlier than t_ns, so everything due by now can be written.
        while waiting and waiting[0][0] <= t_ns:
            new_t, _, name, data_out = heapq.heappop(waiting)
            writer.write(name, data_out, new_t)
            written += 1
    while waiting:                                      # the last delayed ones
        new_t, _, name, data_out = heapq.heappop(waiting)
        writer.write(name, data_out, new_t)
        written += 1
    writer.close()

    duration = info.duration.nanoseconds / S
    key = [dict(p, end=duration if p['end'] is None else p['end']) for p in PROBLEMS]
    with open(key_path, 'w') as f:
        json.dump(key, f, indent=2)
    print(f'PLANTED {len(PROBLEMS)} problems: {info.message_count} messages in, {written} out, '
          f'in {time.monotonic() - started:.1f} s -> {out}')
    for p in PROBLEMS:
        dropped = f' ({plant.dropped[p["topic"]]} messages removed)' if plant.dropped[p['topic']] else ''
        print(f'  {p["kind"]:<12} {p["topic"]:<24} {p["story"]}{dropped}')
    print(f'  answer key: {key_path} (the triage tool does not read it)')


if __name__ == '__main__':
    main()
