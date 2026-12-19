#!/usr/bin/env python3
"""Day 3 step 1: save one camera picture from the r2b recording as a normal image file.

Usage (inside the edge-export container, from the project2-edge-ai folder):
    python3 tools/extract_frame.py /data/r2b_hallway hawk_0_left_rgb_image 75 results/step1/frame.jpg
"""
import argparse
import pathlib
import sys

import cv2
import numpy as np
from rosbags.highlevel import AnyReader
from rosbags.typesys import Stores, get_typestore

CHANNELS = {'rgb8': 3, 'bgr8': 3, 'rgba8': 4, 'bgra8': 4, 'mono8': 1}
TO_BGR = {'rgb8': cv2.COLOR_RGB2BGR, 'rgba8': cv2.COLOR_RGBA2BGR,
          'bgra8': cv2.COLOR_BGRA2BGR, 'mono8': cv2.COLOR_GRAY2BGR}


def image_to_bgr(msg):
    """A sensor_msgs/Image (one long row of bytes) -> a height x width x 3 picture in OpenCV's BGR order."""
    if msg.encoding not in CHANNELS:
        raise ValueError(f'encoding {msg.encoding} not supported')
    channels = CHANNELS[msg.encoding]
    rows = np.asarray(msg.data, dtype=np.uint8).reshape(msg.height, msg.step)   # step = bytes per row
    pixels = rows[:, :msg.width * channels].reshape(msg.height, msg.width, channels)  # drop row padding
    if msg.encoding == 'bgr8':
        return pixels.copy()
    return cv2.cvtColor(pixels, TO_BGR[msg.encoding])


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('bag')
    parser.add_argument('topic')
    parser.add_argument('index', type=int, help='which picture: 0 = the first')
    parser.add_argument('out')
    args = parser.parse_args()

    # A .db3 recording stores only the message bytes, not what they mean: tell rosbags the ROS 2 Jazzy types.
    with AnyReader([pathlib.Path(args.bag)], default_typestore=get_typestore(Stores.ROS2_JAZZY)) as reader:
        connections = [c for c in reader.connections if c.topic == args.topic]
        if not connections:
            sys.exit(f'no topic {args.topic} in {args.bag}')
        for i, (connection, _, raw) in enumerate(reader.messages(connections=connections)):
            if i == args.index:
                msg = reader.deserialize(raw, connection.msgtype)
                break
        else:
            sys.exit(f'{args.topic} has only {i + 1} pictures')

    picture = image_to_bgr(msg)
    pathlib.Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    cv2.imwrite(args.out, picture, [cv2.IMWRITE_JPEG_QUALITY, 95])
    stamp = msg.header.stamp.sec + msg.header.stamp.nanosec / 1e9
    print(f'{args.topic} picture #{args.index}: {msg.width}x{msg.height} {msg.encoding}, '
          f'measured at {stamp:.3f} s -> {args.out}')


if __name__ == '__main__':
    main()
