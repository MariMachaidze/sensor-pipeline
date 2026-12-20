#!/usr/bin/env bash
# Day 3 step 6: the optimization ladder on the CPU: FP32 -> graph optimizations -> INT8.
# (TensorRT FP16/INT8 needs an NVIDIA GPU: not on the Mac.)
#   1. pictures   2. make the INT8 models   3. the ladder on 100 robot pictures
#   4. accuracy on labelled pictures (COCO128)   5. live: FP32 vs INT8 in the detector node   6. chart
# Usage: bash project2-edge-ai/scripts/step6.sh        (RUN_SECONDS=12 by default)
set -euo pipefail
cd "$(dirname "$0")/.."                         # the project2-edge-ai folder
P2="$PWD"
R2B="$P2/../project1-sensor-pipe/data"          # the r2b recordings from Day 2 step 5
RUN_SECONDS=${RUN_SECONDS:-12}
OUT=results/step6
mkdir -p "$OUT"

echo "Building the images (cached after step 5)..."
docker build -q -f docker/Dockerfile.ros -t edge-ros docker >/dev/null
docker build -q -f docker/Dockerfile.export -t edge-export docker >/dev/null

# (the filter hides ONNX Runtime's quantization warnings; "|| true": an empty result is not an error)
py() { docker run --rm -v "$P2:/work" -v "$R2B:/data:ro" -w /work edge-export "$@" 2>&1 \
       | { grep -vE "^WARNING|Please consider to run pre-processing" || true; }; }
ros() {
    docker run --rm --shm-size=256m -e FASTRTPS_DEFAULT_PROFILES_FILE=/config/fastdds_big_shm.xml \
        -v "$P2/ros2_ws:/ws" -v "$P2/../day1-cpp/include:/day1/include:ro" -v "$R2B:/data:ro" \
        -v "$P2/models:/models:ro" -v "$P2/config:/config:ro" -v "$P2/results:/results" \
        -e MAKEFLAGS=-j3 edge-ros \
        bash -c "source /opt/ros/jazzy/setup.bash; [ -f install/setup.bash ] && source install/setup.bash; $1"
}

echo; echo "=== 1. Pictures: 100 to test on (left camera), 30 to calibrate INT8 with (right camera)"
py python3 tools/extract_frames.py /data/r2b_hallway hawk_0_left_rgb_image 100 data/step6/test
py python3 tools/extract_frames.py /data/r2b_hallway hawk_0_right_rgb_image 30 data/step6/calibration

echo; echo "=== 2. Make the INT8 models"
py python3 tools/quantize.py models/yolo11n.onnx data/step6/calibration models

echo; echo "=== 3. The ladder: speed, memory, and agreement with FP32 on the 100 robot pictures"
py python3 tools/ladder.py data/step6/test "$OUT/ladder.csv"

echo; echo "=== 4. Accuracy on COCO128 (128 labelled pictures; first time downloads 7 MB)"
py python3 tools/coco_accuracy.py "$OUT/coco.csv" models/yolo11n.onnx models/yolo11n_int8_dynamic.onnx \
    models/yolo11n_int8_all.onnx models/yolo11n_int8.onnx | grep RESULT

echo; echo "=== 5. Live: camera (30 pictures/s) -> detector node (1 seat, 4 threads), $RUN_SECONDS s each"
live() {   # $1 = name, $2 = model file
    echo; echo "--- $1 ($2)"
    ros "timeout -s INT $RUN_SECONDS ros2 run camera_hal camera_node --ros-args \
             -p camera_type:=camera_hal::RecordedCamera -p path:=/data/r2b_hallway \
             -p topic:=hawk_0_left_rgb_image -p wait_for_listener:=true > /results/step6/camera_$1.log 2>&1 &
         timeout -s INT $((RUN_SECONDS + 3)) ros2 run detector detector_node --ros-args -p threads:=4 \
             -p seats:=1 -p model:=/models/$2 -p timing_csv:=/results/step6/live_$1.csv \
             > /results/step6/detector_$1.log 2>&1
         wait"
    grep -E "^SENT" "$OUT/camera_$1.log"
    grep -E "^PICTURES" "$OUT/detector_$1.log"
    sed -n '/^RESULT/,/camera -> boxes/p' "$OUT/detector_$1.log" | grep -vE "travel|postprocess|publish"
}
ros 'colcon build --packages-select camera_hal detector --event-handlers console_cohesion- >/dev/null'
live fp32 yolo11n.onnx
live int8 yolo11n_int8.onnx

echo; echo "=== 6. The chart"
py python3 tools/plot_ladder.py "$OUT/ladder.csv" "$OUT/coco.csv" "$OUT/ladder.png"
echo; echo "Files: project2-edge-ai/results/step6/ ladder.png, ladder.csv, coco.csv, live_*.csv"
