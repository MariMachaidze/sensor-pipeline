#!/usr/bin/env bash
# Day 3 step 5: the frame queue. The ROS callback moves each picture into Day 1's drop-oldest queue
# and returns at once; a worker thread runs the model on the newest picture.
#   1. build   2. live, the same camera and model (4 threads) three ways   3. the chart
# Usage: bash project2-edge-ai/scripts/step5.sh        (RUN_SECONDS=12 by default)
set -euo pipefail
cd "$(dirname "$0")/.."                         # the project2-edge-ai folder
P2="$PWD"
R2B="$P2/../project1-sensor-pipe/data"          # the r2b recordings from Day 2 step 5
RUN_SECONDS=${RUN_SECONDS:-12}
OUT=results/step5
mkdir -p "$OUT"

echo "Building the images (cached after step 4)..."
docker build -q -f docker/Dockerfile.ros -t edge-ros docker >/dev/null
docker build -q -f docker/Dockerfile.export -t edge-export docker >/dev/null

# Same container setup as step 4, plus Day 1's headers (the drop-oldest queue) at /day1/include.
ros() {
    docker run --rm --shm-size=256m -e FASTRTPS_DEFAULT_PROFILES_FILE=/config/fastdds_big_shm.xml \
        -v "$P2/ros2_ws:/ws" -v "$P2/../day1-cpp/include:/day1/include:ro" -v "$R2B:/data:ro" \
        -v "$P2/models:/models:ro" -v "$P2/config:/config:ro" -v "$P2/results:/results" \
        -e MAKEFLAGS=-j3 edge-ros \
        bash -c "source /opt/ros/jazzy/setup.bash; [ -f install/setup.bash ] && source install/setup.bash; $1"
}
py() { docker run --rm -v "$P2:/work" -w /work edge-export "$@"; }

echo; echo "=== 1. Build (the detector now includes day1-cpp/include/robot/drop_oldest_queue.hpp)"
ros 'colcon build --packages-select camera_hal detector --event-handlers console_cohesion- >/dev/null && echo built'

# The camera plays the r2b hallway recording at 30 pictures/s and stops after RUN_SECONDS.
# The detector stops 3 s later, so every picture the camera sent had time to arrive:
# then   sent - reached us = pictures lost inside ROS   (nothing else can explain the gap).
echo "run,sent,reached,thrown_by_us,checked,left" > "$OUT/pictures.csv"
live() {   # $1 = name, $2 = seats (0 = step 4 way: no queue of ours)
    echo; echo "--- $1"
    ros "timeout -s INT $RUN_SECONDS ros2 run camera_hal camera_node --ros-args \
             -p camera_type:=camera_hal::RecordedCamera -p path:=/data/r2b_hallway \
             -p topic:=hawk_0_left_rgb_image -p wait_for_listener:=true > /results/step5/camera_$1.log 2>&1 &
         timeout -s INT $((RUN_SECONDS + 3)) ros2 run detector detector_node --ros-args -p threads:=4 \
             -p seats:=$2 -p timing_csv:=/results/step5/live_$1.csv > /results/step5/detector_$1.log 2>&1
         wait"
    grep -E "queue" "$OUT/detector_$1.log" | head -1 | sed -E 's/^\[[A-Z]+\] \[[0-9.]+\] \[detector\]: //'
    local sent reached thrown checked left
    sent=$(sed -nE 's/^SENT ([0-9]+).*/\1/p' "$OUT/camera_$1.log")
    read -r reached thrown checked left < <(sed -nE \
        's/^PICTURES reached us ([0-9]+) \| thrown out by our queue ([0-9]+) \| checked ([0-9]+) \| left at the end ([0-9]+)/\1 \2 \3 \4/p' \
        "$OUT/detector_$1.log")
    echo "PICTURES camera sent $sent | lost inside ROS $((sent - reached)) | reached us $reached" \
         "| thrown out by our queue $thrown | checked $checked"
    sed -n '/^RESULT/,/camera -> boxes/p' "$OUT/detector_$1.log"
    echo "$1,$sent,$reached,$thrown,$checked,$left" >> "$OUT/pictures.csv"
}
echo; echo "=== 2. Live: HAWK camera (30 pictures/s) -> detector (4 threads), $RUN_SECONDS s each"
live no_queue 0
live 5_seats 5
live 1_seat 1

echo; echo "=== 3. The chart"
py python3 tools/plot_age.py "$OUT" "$OUT/age.png"
echo; echo "Files: project2-edge-ai/results/step5/ age.png, pictures.csv, live_*.csv"
