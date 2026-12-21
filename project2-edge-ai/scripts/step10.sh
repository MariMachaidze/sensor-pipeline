#!/usr/bin/env bash
# Day 3 step 10: the black box. It keeps the last 30 s of the robot's topics in memory and saves them
# as a bag when anything publishes on /error.
# Three containers, as on a robot where each part can fail alone:
#   edge-box  the black box (1 GB of memory)
#   edge-det  the detector + the step 8 health monitor (step 7's budget: 2 CPUs, 2 GB)
#   edge-cam  the camera: the r2b hallway recording, 30 pictures per second
# What happens:
#   0 s   the camera starts, the detector finds boxes, the health is OK; the black box fills up
#   40 s  the detector is killed (kill -9). The monitor sees it at its next once-a-second check:
#         ERROR -> one message on /error -> the black box saves the 30 s before it, in data/step10/
# Then the check reads the bag back: does it hold the 30 s before the error? And draws what is in it.
# Usage: bash project2-edge-ai/scripts/step10.sh
set -euo pipefail
cd "$(dirname "$0")/.."                         # the project2-edge-ai folder
P2="$PWD"
R2B="$P2/../project1-sensor-pipe/data"          # the r2b recordings from Day 2 step 5
OUT=results/step10
mkdir -p "$OUT"
rm -rf "$P2/data/step10" && mkdir -p "$P2/data/step10"   # bags from earlier runs (about 200 MB each)
BUDGET=(--cpus=2 --memory=2g --memory-swap=2g)
SHARED=(--network host --ipc host -e FASTRTPS_DEFAULT_PROFILES_FILE=/config/fastdds_big_shm.xml
        -v "$P2/ros2_ws:/ws" -v "$P2/config:/config:ro")
SETUP='source /opt/ros/jazzy/setup.bash; source install/setup.bash;'
KILL_AT=40
cleanup() { docker rm -f edge-cam edge-det edge-box >/dev/null 2>&1 || true; }
clean_shm() { docker run --rm --ipc host edge-ros bash -c "source /opt/ros/jazzy/setup.bash; fastdds shm clean" >/dev/null; }
trap cleanup EXIT
cleanup
clean_shm

echo "Building the image (cached after step 7)..."
docker build -q -f docker/Dockerfile.ros -t edge-ros docker >/dev/null

echo; echo "=== 1. Build, and test the ring buffer and the health rules (no ROS needed for those)"
docker run --rm -v "$P2/ros2_ws:/ws" -v "$P2/../day1-cpp/include:/day1/include:ro" -e MAKEFLAGS=-j3 edge-ros \
    bash -c "$SETUP colcon build --packages-select camera_hal detector health --event-handlers console_cohesion- \
             >/dev/null && echo built && cd src/health && python3 -m pytest -q -p no:cacheprovider test | tail -1"

echo; echo "=== 2. Live: the black box reports every 5 s. >>> lines = what the script does."
# Each program stops on its own (timeout sends Ctrl+C), a few seconds after the kill.
docker run -d --name edge-box --memory=1g --memory-swap=1g "${SHARED[@]}" -v "$P2/data/step10:/bags" \
    edge-ros bash -c "$SETUP timeout -s INT $((KILL_AT + 9)) install/health/lib/health/black_box \
        --ros-args -p out:=/bags" >/dev/null
docker run -d --name edge-det "${BUDGET[@]}" "${SHARED[@]}" -v "$P2/models:/models:ro" -v "$P2/results:/results" \
    edge-ros bash -c "$SETUP
    install/detector/lib/detector/detector_node --ros-args -p threads:=2 -p seats:=1 \
        -p model:=/models/yolo11n_int8.onnx > /results/step10/detector.log 2>&1 &
    timeout -s INT $((KILL_AT + 7)) install/health/lib/health/health_monitor" >/dev/null
docker logs -f edge-box 2>&1 | grep --line-buffered '^BLACKBOX' | tee "$OUT/live.txt" &
box_lines=$!
docker logs -f edge-det 2>&1 | grep --line-buffered '^HEALTH sent' | tee -a "$OUT/live.txt" &
det_lines=$!
docker run -d --name edge-cam "${SHARED[@]}" -v "$R2B:/data:ro" edge-ros bash -c "$SETUP
    timeout -s INT $((KILL_AT + 5)) ros2 run camera_hal camera_node --ros-args \
        -p camera_type:=camera_hal::RecordedCamera -p path:=/data/r2b_hallway \
        -p topic:=hawk_0_left_rgb_image -p wait_for_listener:=true" >/dev/null

sleep "$KILL_AT"
docker exec edge-det pkill -9 -x detector_node && echo "      >>> $KILL_AT s: the detector was killed (kill -9)"
docker wait edge-cam edge-det edge-box >/dev/null
wait "$box_lines" "$det_lines" || true
docker logs edge-box > "$OUT/blackbox.log" 2>&1
docker logs edge-det > "$OUT/health.log" 2>&1
docker logs edge-cam > "$OUT/camera.log" 2>&1
clean_shm                                        # the killed detector left its shared memory behind

echo; echo "=== 3. The check: does the bag hold the 30 s before the error?"
bag=$(ls -td data/step10/blackbox_* 2>/dev/null | head -1 || true)
if [ -z "$bag" ]; then echo "  NO bag was saved: see project2-edge-ai/$OUT/blackbox.log"; exit 1; fi
docker run --rm -v "$P2:/work" -w /work edge-ros bash -c "source /opt/ros/jazzy/setup.bash
    python3 tools/check_black_box.py $bag 30 $OUT/timeline.csv" 2>&1 | grep -v '^\[INFO' | tee "$OUT/check.txt"
docker build -q -f docker/Dockerfile.export -t edge-export docker >/dev/null      # the Python image that drew steps 6 and 7 charts
docker run --rm -v "$P2:/work" -w /work edge-export \
    python3 tools/plot_black_box.py "$OUT/timeline.csv" "$OUT/timeline.png" "$KILL_AT" 30 >/dev/null
echo; echo "Files: project2-edge-ai/results/step10/ timeline.png, check.txt, live.txt, timeline.csv (+ logs)"
echo "The bag (not in git): project2-edge-ai/$bag"
