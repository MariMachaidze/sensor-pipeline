#!/usr/bin/env python3
"""Day 3 step 2: turn one camera of the r2b recording into a normal video file (for the video-file camera).

Usage (inside the edge-export container, from the project2-edge-ai folder):
    python3 tools/make_video.py /data/r2b_hallway hawk_0_left_rgb_image data/hallway.mp4 --width 960
"""
import argparse
import pathlib

import cv2
from rosbags.highlevel import AnyReader
from rosbags.typesys import Stores, get_typestore

from extract_frame import image_to_bgr


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('bag')
    parser.add_argument('topic')
    parser.add_argument('out')
    parser.add_argument('--width', type=int, default=960, help='smaller than the camera, like a dashcam file')
    parser.add_argument('--fps', type=float, default=30.0)
    args = parser.parse_args()

    pathlib.Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    video = None
    count = 0
    with AnyReader([pathlib.Path(args.bag)], default_typestore=get_typestore(Stores.ROS2_JAZZY)) as reader:
        connections = [c for c in reader.connections if c.topic == args.topic]
        for connection, _, raw in reader.messages(connections=connections):
            picture = image_to_bgr(reader.deserialize(raw, connection.msgtype))
            height = round(picture.shape[0] * args.width / picture.shape[1])
            picture = cv2.resize(picture, (args.width, height), interpolation=cv2.INTER_AREA)
            if video is None:   # 'mp4v' = MPEG-4, a format almost every player can read
                video = cv2.VideoWriter(args.out, cv2.VideoWriter_fourcc(*'mp4v'), args.fps, (args.width, height))
            video.write(picture)
            count += 1
    video.release()
    size = pathlib.Path(args.out).stat().st_size
    print(f'{count} pictures {args.width}x{height} at {args.fps:.0f} per second -> {args.out} ({size / 1e6:.1f} MB)')


if __name__ == '__main__':
    main()
