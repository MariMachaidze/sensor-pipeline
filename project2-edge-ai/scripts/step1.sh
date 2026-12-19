#!/usr/bin/env bash
# Day 3 step 1: take one real r2b camera picture, export YOLO11n to ONNX, find the objects in the
# picture with ONNX Runtime, then run the tests.
# Usage: bash project2-edge-ai/scripts/step1.sh
set -euo pipefail
cd "$(dirname "$0")/.."                       # the project2-edge-ai folder
DATA="$PWD/../project1-sensor-pipe/data"      # the r2b recordings from Day 2 step 5
TOPIC="${TOPIC:-hawk_0_left_rgb_image}"       # the 1920x1200 HAWK camera
FRAME="${FRAME:-75}"                          # picture number 75 of 150 (2.5 s into the recording)
mkdir -p models results/step1

echo "Building the export toolbox (the first time downloads ~1 GB, a few minutes)..."
docker build -q -f docker/Dockerfile.export -t edge-export docker >/dev/null
run() { docker run --rm -v "$PWD:/work" -v "$DATA:/data:ro" -w /work edge-export "$@"; }

echo; echo "=== 1. One picture from the recording"
run python3 tools/extract_frame.py /data/r2b_hallway "$TOPIC" "$FRAME" results/step1/frame.jpg

echo; echo "=== 2. PyTorch -> ONNX"
[ -f models/yolo11n.onnx ] && echo "models/yolo11n.onnx exists, skipping (delete it to export again)" \
    || run python3 tools/export_onnx.py models

echo; echo "=== 3. Find objects with ONNX Runtime only"
run python3 tools/detect_onnx.py models/yolo11n.onnx results/step1/frame.jpg --out results/step1/detections.jpg

echo; echo "=== 4. Tests"
run env PYTHONDONTWRITEBYTECODE=1 python3 -m pytest -p no:cacheprovider -v -s tools
