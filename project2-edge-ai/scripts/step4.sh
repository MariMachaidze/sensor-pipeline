#!/usr/bin/env bash
# Day 3 step 4: the detector as a ROS 2 node (C++, ONNX Runtime) on the real HAWK camera pictures,
# with every stage timed.
#   1. build   2. Python vs C++ on the same picture   3. how many threads?   4. live, camera -> detector
#   5. the per-stage chart
# Usage: bash project2-edge-ai/scripts/step4.sh        (RUN_SECONDS=12 by default)
set -euo pipefail
cd "$(dirname "$0")/.."                         # the project2-edge-ai folder
P2="$PWD"
R2B="$P2/../project1-sensor-pipe/data"          # the r2b recordings from Day 2 step 5
RUN_SECONDS=${RUN_SECONDS:-12}
OUT=results/step4
mkdir -p "$OUT"

echo "Building the images (first time: a few minutes)..."
docker build -q -f docker/Dockerfile.ros -t edge-ros docker >/dev/null
docker build -q -f docker/Dockerfile.export -t edge-export docker >/dev/null

# Camera and detector run in ONE container (step 3's lesson: shared memory, no network packets),
# with the bigger shared-memory area (config/fastdds_big_shm.xml). /dev/shm needs room for it.
ros() {
    docker run --rm --shm-size=256m -e FASTRTPS_DEFAULT_PROFILES_FILE=/config/fastdds_big_shm.xml \
        -v "$P2/ros2_ws:/ws" -v "$P2/../day1-cpp/include:/day1/include:ro" -v "$R2B:/data:ro" -v "$P2/models:/models:ro" -v "$P2/config:/config:ro" \
        -v "$P2/results:/results" -e MAKEFLAGS=-j3 edge-ros \
        bash -c "source /opt/ros/jazzy/setup.bash; [ -f install/setup.bash ] && source install/setup.bash; $1"
}
py() { docker run --rm -v "$P2:/work" -w /work edge-export "$@"; }

echo; echo "=== 1. Build the detector package"
ros 'colcon build --packages-select camera_hal detector --event-handlers console_cohesion- >/dev/null && echo built'

echo; echo "=== 2. Same picture (HAWK #75), same model: Python (step 1) vs C++ (today)"
echo "--- Python"
py python3 tools/detect_onnx.py models/yolo11n.onnx results/step1/frame.jpg | tail -3
echo "--- C++"
ros 'ros2 run detector detect_picture /models/yolo11n.onnx /results/step1/frame.jpg 20' | tail -3
echo "--- tests (the C++ answers must match Python)"
ros 'colcon test --packages-select detector --event-handlers console_cohesion- >/dev/null;
     colcon test-result --test-result-base build/detector --verbose'

echo; echo "=== 3. The model alone, no camera: how many threads? (median of 20 runs)"
echo "threads,inference_ms" > "$OUT/threads.csv"
for t in 1 2 3 4 5 6 8 0; do
    ms=$(ros "ros2 run detector detect_picture /models/yolo11n.onnx /results/step1/frame.jpg 20 $t" \
         | sed -nE 's/.*inference ([0-9.]+) ms.*/\1/p' | tail -1)
    label=$t; [ "$t" = 0 ] && label="default"
    printf "  %-8s threads: inference %5s ms\n" "$label" "$ms"
    echo "$label,$ms" >> "$OUT/threads.csv"
done

# The camera plays the r2b hallway recording at 30 pictures a second (1920x1200, 6.9 MB each),
# starting only when the detector listens. The detector runs RUN_SECONDS, then prints its summary.
live() {   # $1 = name, $2 = model threads
    echo; echo "--- $1"
    ros "timeout -s INT $((RUN_SECONDS + 5)) ros2 run camera_hal camera_node --ros-args \
             -p camera_type:=camera_hal::RecordedCamera -p path:=/data/r2b_hallway \
             -p topic:=hawk_0_left_rgb_image -p wait_for_listener:=true > /results/step4/camera_$1.log 2>&1 &
         timeout -s INT $RUN_SECONDS ros2 run detector detector_node --ros-args -p threads:=$2 -p seats:=0 \
             -p timing_csv:=/results/step4/live_$1.csv -p save_picture:=/results/step4/detections_$1.jpg \
             > /results/step4/detector_$1.log 2>&1
         wait"
    grep -E "model loaded" "$OUT/detector_$1.log" | sed -E 's/^\[[A-Z]+\] \[[0-9.]+\] \[detector\]: //'
    sed -n '/^RESULT/,/camera -> boxes/p' "$OUT/detector_$1.log"
    grep SENT "$OUT/camera_$1.log"
}
echo; echo "=== 4. Live: HAWK camera (30 pictures/s) -> detector, $RUN_SECONDS s each"
live default_threads 0
live 4_threads 4

echo; echo "=== 5. The chart"
py python3 tools/plot_stages.py "$OUT/threads.csv" "$OUT/live_default_threads.csv" "$OUT/live_4_threads.csv" "$OUT/stages.png"
echo; echo "Files: project2-edge-ai/results/step4/ stages.png, detections_4_threads.jpg, live_*.csv, *.log"
