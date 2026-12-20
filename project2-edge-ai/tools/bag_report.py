#!/usr/bin/env python3
"""Day 3 step 9: rate and gap report for a ROS 2 bag (SQLite or MCAP, compressed or not).

For every topic: how many messages, how often (Hz), how big, how long after the sensor's stamp each
one was recorded, and the gaps (a pause longer than 1.5 x the usual pause).

A bag has TWO clocks for every message:
  recorded time   when the recorder wrote it. `ros2 bag info` and `ros2 bag play` use this one.
  sensor stamp    when the sensor took the picture or measurement (the header inside the message).
Gaps are looked for on both. A gap on the recorded clock only = the recorder was late (jitter), the
message is there. A gap on the sensor clock too = a message really is missing. Only those are listed.
The counts and rates are checked against the bag's own metadata, which is what `ros2 bag info` prints.

With several bags (the same recording in other formats), each one gets a fingerprint of every
message's topic, recorded time and bytes. Same fingerprint = nothing lost or changed.

Usage (edge-ros container, ROS sourced):  python3 tools/bag_report.py BAG [BAG ...]
"""
import hashlib
import os
import statistics
import struct
import sys
import time

GAP_FACTOR = 1.5      # a pause longer than 1.5 x the usual pause is a gap


# ---- The calculations: plain Python, no ROS, so tests can check them with made-up times ----

def rate_hz(times):
    """Messages per second, from first to last: 150 messages 1/30 s apart -> 30.0. None if < 2."""
    if len(times) < 2 or times[-1] == times[0]:
        return None
    return (len(times) - 1) / (times[-1] - times[0])


def find_gaps(times, factor=GAP_FACTOR):
    """Pauses longer than factor x the usual (median) pause: [(time before the pause, pause), ...]."""
    if len(times) < 3:
        return []
    pauses = [b - a for a, b in zip(times, times[1:])]
    usual = statistics.median(pauses)
    return [(times[i], pause) for i, pause in enumerate(pauses) if pause > factor * usual]


def header_stamp(data):
    """The sensor's time stamp (seconds) from a message's raw bytes, without unpacking the message.
    Raw ROS 2 bytes (CDR) start with 4 bytes saying how they are stored (byte 1 = 1: little-endian).
    For messages that begin with a std_msgs/Header, the next 8 bytes are the stamp: int32 sec, uint32 nanosec."""
    order = '<' if data[1] == 1 else '>'
    sec, nanosec = struct.unpack_from(order + 'iI', data, 4)
    return sec + nanosec * 1e-9


# ---- Reading a bag (needs ROS) ----

def read_bag(uri):
    import rosbag2_py
    from rosidl_runtime_py.utilities import get_message

    info = rosbag2_py.Info().read_metadata(uri, '')
    # Compressed per message or per file (rosbag2 compression): the compression reader unpacks it.
    # MCAP's own chunk compression is unpacked by the MCAP plugin itself, so the plain reader works.
    reader = rosbag2_py.SequentialCompressionReader() if info.compression_format else rosbag2_py.SequentialReader()
    reader.open(rosbag2_py.StorageOptions(uri=uri, storage_id=info.storage_identifier),
                rosbag2_py.ConverterOptions('', ''))
    types = {t.name: t.type for t in reader.get_all_topics_and_types()}
    # Does the message start with a Header? (Image, Imu, PointCloud2, CameraInfo do; TFMessage doesn't.)
    has_header = {name: next(iter(get_message(t).get_fields_and_field_types().items()), None)
                  == ('header', 'std_msgs/Header') for name, t in types.items()}
    topics = {name: {'type': t, 'times': [], 'stamps': [], 'bytes': 0} for name, t in types.items()}
    fingerprint = hashlib.blake2b(digest_size=8)
    started = time.monotonic()
    while reader.has_next():
        name, data, recorded_ns = reader.read_next()
        topic = topics[name]
        recorded = recorded_ns * 1e-9
        topic['times'].append(recorded)
        topic['bytes'] += len(data)
        if has_header[name]:
            topic['stamps'].append(header_stamp(data))
        fingerprint.update(f'{name} {recorded_ns} {len(data)}'.encode())
        fingerprint.update(data)
    return info, topics, fingerprint.hexdigest(), time.monotonic() - started


def disk_size(uri):
    return sum(os.path.getsize(os.path.join(uri, f)) for f in os.listdir(uri))


def report(uri, table=True):
    info, topics, fingerprint, read_s = read_bag(uri)
    duration = info.duration.nanoseconds * 1e-9
    start = info.starting_time.nanoseconds * 1e-9
    compression = (f'{info.compression_format} per {info.compression_mode.lower()}' if info.compression_format
                   else 'no rosbag2 compression')
    print(f'BAG {uri} | {info.storage_identifier}, {compression} | {disk_size(uri) / 1e9:.2f} GB on disk | '
          f'{duration:.2f} s | {info.message_count} messages | read in {read_s:.1f} s')
    if table:
        print(f'  {"topic":<29} {"type":<11} {"count":>5} {"bag info":>8} {"rate Hz":>7} {"count/dur":>9} '
              f'{"size MB":>7} {"MB/s":>5} {"recorded-stamp":>14} {"gaps: recorded":>14} {"sensor":>6}')
    expected = {t.topic_metadata.name: t.message_count for t in info.topics_with_message_count}
    counts_ok, rate_notes, missing, total_bytes = True, [], [], 0
    for name in sorted(topics):
        t = topics[name]
        times, stamps, n = t['times'], t['stamps'], len(t['times'])
        total_bytes += t['bytes']
        counts_ok &= n == expected.get(name)
        rate, info_rate = rate_hz(times), n / duration       # ros2 bag info implies: count / bag duration
        span = times[-1] - times[0]
        if rate and abs(rate - info_rate) > 0.01 * info_rate:
            rate_notes.append(f'{name} {rate:.2f} vs {info_rate:.2f} Hz: its messages span only {span:.2f} of '
                              f'the {duration:.2f} s, and count / duration assumes the whole bag')
        recorded_gaps = find_gaps(times)
        sensor_gaps = find_gaps(stamps)
        for before, pause in sensor_gaps:
            usual = statistics.median(b - a for a, b in zip(stamps, stamps[1:]))
            missing.append(f'{name}: {pause * 1e3:.0f} ms pause at {before - start:.2f} s '
                           f'(about {round(pause / usual) - 1} message(s) missing)')
        delay = statistics.median(r - s for r, s in zip(times, stamps)) * 1e3 if stamps else None
        if not table:
            continue
        print(f'  {name:<29} {t["type"].split("/")[-1]:<11} {n:>5} {expected.get(name, "?"):>8} '
              f'{f"{rate:.2f}" if rate else "-":>7} {f"{info_rate:.2f}" if rate else "-":>9} '
              f'{t["bytes"] / n / 1e6:>7.2f} {(t["bytes"] / span / 1e6) if span else 0:>5.0f} '
              f'{f"{delay:.0f} ms" if delay is not None else "-":>14} {len(recorded_gaps):>14} '
              f'{len(sensor_gaps) if stamps else "-":>6}')
    print(f'  GAPS the sensor clock confirms (a message really missing): {len(missing) or "none"}')
    for line in missing if table else []:
        print(f'    {line}')
    print(f'  CHECK counts match ros2 bag info: {"yes" if counts_ok else "NO"} | '
          f'rates within 1% of count / duration: {"yes" if not rate_notes else f"all but {len(rate_notes)}"} | '
          f'all data together {total_bytes / duration / 1e6:.0f} MB/s')
    for note in rate_notes if table else []:
        print(f'    {note}')
    print(f'  FINGERPRINT {fingerprint}')
    return fingerprint


def main():
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    # The full table for the first bag; for the others (same recording, other formats) only the checks.
    prints = [report(uri, table=(i == 0)) for i, uri in enumerate(sys.argv[1:])]
    if len(prints) > 1:
        same = all(p == prints[0] for p in prints)
        print(f'SAME MESSAGES, TIMES AND BYTES IN ALL {len(prints)} BAGS: {"yes" if same else "NO"}')


if __name__ == '__main__':
    main()
