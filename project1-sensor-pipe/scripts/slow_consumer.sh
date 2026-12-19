#!/usr/bin/env bash
# Day 2 step 12: a fast producer (100 messages/s) and a slow consumer (25 ms each = 40/s).
# Five delivery setups; for each: how many messages were handled, how many dropped, how old they were.
# Usage: bash project1-sensor-pipe/scripts/slow_consumer.sh
set -euo pipefail
cd "$(dirname "$0")/.."                      # the project1-sensor-pipe folder
WS="${WS:-$PWD/ros2_ws}"
OUT="${OUT:-$PWD/results/slow_consumer}"      # the table is saved here too
mkdir -p "$OUT"

echo "Building the image and the code (fast if nothing changed)..."
docker build -q -f docker/Dockerfile.ros -t robot-ros docker >/dev/null
docker run --rm -v "$WS:/ws" robot-ros bash -c \
    'source /opt/ros/jazzy/setup.bash && colcon build --packages-up-to slow_consumer >/dev/null' \
    || { echo "build failed"; exit 1; }

echo "5 runs of 500 messages, about 1.5 minutes..."
docker run --rm -v "$WS:/ws" robot-ros bash -c '
    source install/setup.bash
    run() {   # run <reliable> <keep_all> <depth>
        local args="-p reliable:=$1 -p keep_all:=$2 -p depth:=$3"
        ros2 run slow_consumer consumer --ros-args $args > /tmp/consumer.txt &
        local took
        took=$(ros2 run slow_consumer producer --ros-args $args | sed -n "s/PRODUCER sending took //p")
        wait
        echo "$(sed -n "s/^RESULT //p" /tmp/consumer.txt)  sending took $took"
    }
    run false false 1
    run false false 10
    run true  false 10
    run true  false 100
    run true  true  0' | tee "$OUT/table.txt"
