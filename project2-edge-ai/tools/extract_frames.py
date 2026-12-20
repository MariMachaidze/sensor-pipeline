#!/usr/bin/env python3
"""Day 3 step 6: save many camera pictures from the r2b recording, spread evenly over it.

Used for two different sets, so a model is never tested on the pictures it was tuned with:
    test pictures         (100 from the left camera)  -> speed and accuracy of every rung
    calibration pictures  (30 from the right camera)  -> INT8 learns the range of each layer's numbers

Usage (inside the edge-export container, from the project2-edge-ai folder):
    python3 tools/extract_frames.py /data/r2b_hallway hawk_0_left_rgb_image 100 data/step6/test
"""
import argparse
import pathlib
import sys

import cv2
from rosbags.highlevel import AnyReader
from rosbags.typesys import Stores, get_typestore

from extract_frame import image_to_bgr          # step 1: one sensor_msgs/Image -> a BGR picture


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('bag')
    parser.add_argument('topic')
    parser.add_argument('count', type=int)
    parser.add_argument('out_dir')
    args = parser.parse_args()

    out = pathlib.Path(args.out_dir)
    if out.is_dir() and len(list(out.glob('*.jpg'))) == args.count:
        print(f'{out}: {args.count} pictures already there, skipping')
        return
    out.mkdir(parents=True, exist_ok=True)

    with AnyReader([pathlib.Path(args.bag)], default_typestore=get_typestore(Stores.ROS2_JAZZY)) as reader:
        connections = [c for c in reader.connections if c.topic == args.topic]
        if not connections:
            sys.exit(f'no topic {args.topic} in {args.bag}')
        total = sum(c.msgcount for c in connections)
        if args.count > total:
            sys.exit(f'{args.topic} has only {total} pictures')
        # e.g. 100 of 150: pictures 0, 2, 3, 5, 6, ... 149 (evenly spread, first and last included)
        wanted = {round(i * (total - 1) / max(args.count - 1, 1)) for i in range(args.count)}
        saved = 0
        for i, (connection, _, raw) in enumerate(reader.messages(connections=connections)):
            if i in wanted:
                picture = image_to_bgr(reader.deserialize(raw, connection.msgtype))
                cv2.imwrite(str(out / f'{i:04d}.jpg'), picture, [cv2.IMWRITE_JPEG_QUALITY, 95])
                saved += 1
    print(f'{args.topic}: saved {saved} of {total} pictures -> {out}')


if __name__ == '__main__':
    main()
