#!/usr/bin/env bash
# Day 2 step 10: how long a message takes, 1 KB to 4 MB, in three ways:
#   processes = two programs, together = one program that still copies, zerocopy = one program, no copy.
# Usage: bash project1-sensor-pipe/scripts/latency_table.sh
set -euo pipefail
cd "$(dirname "$0")/.."                      # the project1-sensor-pipe folder
WS="${WS:-$PWD/ros2_ws}"                     # the ROS workspace
OUT="${OUT:-$PWD/results/latency}"           # table, chart, and one CSV per run with every delay
mkdir -p "$OUT"

echo "Building the image and the code (fast if nothing changed)..."
docker build -q -f docker/Dockerfile.ros -t robot-ros docker >/dev/null
docker run --rm -v "$WS:/ws" robot-ros bash -c \
    'source /opt/ros/jazzy/setup.bash && colcon build --packages-up-to latency_lab >/dev/null' \
    || { echo "build failed"; exit 1; }

echo "15 runs of 100 messages each, about 2 minutes..."
# Everything runs in ONE container: "separate programs" here means two programs on the same computer.
docker run --rm -v "$WS:/ws" -v "$OUT:/out" robot-ros bash -c '
    set -o pipefail
    source install/setup.bash
    for size in 1024 65536 262144 1048576 4194304; do
        for mode in processes together zerocopy; do
            timeout 60 ros2 launch latency_lab latency.launch.py mode:=$mode size_bytes:=$size \
                    csv:=/out/${mode}_${size}.csv 2>&1 | grep RESULT | sed "s/^.*RESULT/RESULT/" \
                || echo "RESULT $mode $size bytes: no result (timed out?)"
        done
    done | tee /out/results.txt
    ros2 run latency_lab draw_latency /out/results.txt /out/latency.svg >/dev/null'
echo
echo "Chart: $OUT/latency.svg"
