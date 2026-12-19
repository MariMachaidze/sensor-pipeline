#!/usr/bin/env bash
# Day 2 step 11: replay the real r2b camera + IMU and pair them by timestamp, with four rules.
# Usage: bash project1-sensor-pipe/scripts/sync_check.sh
set -euo pipefail
cd "$(dirname "$0")/.."                      # the project1-sensor-pipe folder
WS="${WS:-$PWD/ros2_ws}"                     # the ROS workspace
DATA="$PWD/data"                             # the r2b recordings (downloaded in step 5)
OUT="${OUT:-$PWD/results/sync}"              # one CSV per rule with every pair
mkdir -p "$OUT"

echo "Building the image and the code (fast if nothing changed)..."
docker build -q -f docker/Dockerfile.ros -t robot-ros docker >/dev/null
docker run --rm -v "$WS:/ws" robot-ros bash -c \
    'source /opt/ros/jazzy/setup.bash && colcon build --packages-select sensor_sync >/dev/null' \
    || { echo "build failed"; exit 1; }

echo "4 replays of the 5-second recording, about 1 minute..."
docker run --rm -v "$WS:/ws" -v "$DATA:/data:ro" -v "$OUT:/out" robot-ros bash -c '
    source install/setup.bash
    # use_sim_time + --clock: the node reads the RECORDING time as "now", so "age on arrival"
    # means the same as when the robot recorded it. 1000 = clock updates every 1 ms.
    run() {
        ros2 run sensor_sync sync_check --ros-args -p use_sim_time:=true \
            -p policy:=$1 -p tolerance_ms:=$2 -p csv:=/out/$1_$2ms.csv &
        # --regex, not --topics: these r2b topic names have no leading "/" and --topics then matches nothing.
        ros2 bag play /data/r2b_hallway --regex "d455_1_(rgb_image|imu)$" \
            --clock 1000 --delay 2 >/dev/null 2>&1
        wait
        echo
    }
    for rule in "exact 0" "approximate 5" "approximate 10" "approximate 20"; do
        run $rule
    done | sed -n "s/^RESULT //p; /^$/p"'
