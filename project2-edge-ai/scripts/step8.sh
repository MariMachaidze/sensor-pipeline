#!/usr/bin/env bash
# Day 3 step 8: the health monitor. One status line per second about the detector: fps, latency, CPU, RAM.
# The detector and the monitor share one container with step 7's budget (2 CPUs, 2 GB), so the monitor
# reads the same limits the detector lives under. The camera runs in its own container, no limits.
# Then the script makes trouble on purpose, and the monitor should notice each one:
#   ~10 s  CPU limit cut to 0.5 (a hot robot computer)
#   ~18 s  CPU limit back to 2
#   ~26 s  the camera stops: the detector is still running, but gets no pictures
#   ~30 s  the detector is killed (kill -9)
# Usage: bash project2-edge-ai/scripts/step8.sh
set -euo pipefail
cd "$(dirname "$0")/.."                         # the project2-edge-ai folder
P2="$PWD"
R2B="$P2/../project1-sensor-pipe/data"          # the r2b recordings from Day 2 step 5
OUT=results/step8
mkdir -p "$OUT"
BUDGET=(--cpus=2 --memory=2g --memory-swap=2g)
SHARED=(--network host --ipc host -e FASTRTPS_DEFAULT_PROFILES_FILE=/config/fastdds_big_shm.xml
        -v "$P2/ros2_ws:/ws" -v "$P2/config:/config:ro")
SETUP='source /opt/ros/jazzy/setup.bash; source install/setup.bash;'
cleanup() { docker rm -f edge-cam edge-det >/dev/null 2>&1 || true; }
clean_shm() { docker run --rm --ipc host edge-ros bash -c "source /opt/ros/jazzy/setup.bash; fastdds shm clean" >/dev/null; }
trap cleanup EXIT
cleanup
clean_shm

echo "Building the image (cached after step 7)..."
docker build -q -f docker/Dockerfile.ros -t edge-ros docker >/dev/null

echo; echo "=== 1. Build, and test the health rules (no ROS needed for those)"
docker run --rm -v "$P2/ros2_ws:/ws" -v "$P2/../day1-cpp/include:/day1/include:ro" -e MAKEFLAGS=-j3 edge-ros \
    bash -c "$SETUP colcon build --packages-select camera_hal detector health --event-handlers console_cohesion- \
             >/dev/null && echo built && cd src/health && python3 -m pytest -q -p no:cacheprovider test | tail -1"

echo; echo "=== 2. Live: the monitor prints one line per second. >>> lines = trouble made on purpose."
# One container, two programs: the detector in the background, the monitor in front (stops after 36 s).
# Both are started directly (not with "ros2 run"), so the monitor finds the process named detector_node.
docker run -d --name edge-det "${BUDGET[@]}" "${SHARED[@]}" -v "$P2/models:/models:ro" -v "$P2/results:/results" \
    edge-ros bash -c "$SETUP
    install/detector/lib/detector/detector_node --ros-args -p threads:=2 -p seats:=1 \
        -p model:=/models/yolo11n_int8.onnx > /results/step8/detector.log 2>&1 &
    timeout -s INT 36 install/health/lib/health/health_monitor --ros-args -p csv:=/results/step8/health.csv" >/dev/null
docker logs -f edge-det 2>&1 | grep --line-buffered -E '^(HEALTH|SUMMARY)' &   # show the lines as they come
lines_pid=$!
docker run -d --name edge-cam "${SHARED[@]}" -v "$R2B:/data:ro" edge-ros bash -c "$SETUP
    timeout -s INT 26 ros2 run camera_hal camera_node --ros-args -p camera_type:=camera_hal::RecordedCamera \
        -p path:=/data/r2b_hallway -p topic:=hawk_0_left_rgb_image -p wait_for_listener:=true" >/dev/null

sleep 10
docker update --cpus=0.5 edge-det >/dev/null && echo "      >>> CPU limit cut to 0.5 (a hot robot computer)"
sleep 8
docker update --cpus=2 edge-det >/dev/null && echo "      >>> CPU limit back to 2"
docker wait edge-cam >/dev/null && echo "      >>> the camera stopped (the detector is still running)"
sleep 4
docker exec edge-det pkill -9 -x detector_node && echo "      >>> the detector was killed (kill -9)"
docker wait edge-det >/dev/null
wait "$lines_pid" || true
docker logs edge-cam > "$OUT/camera.log" 2>&1
clean_shm                                        # the killed detector left its shared memory behind

echo; echo "=== 3. The check: one status line per second?"
awk -F, 'NR > 1 { n++; if (n == 1) first = $1; last = $1; count[$2]++ }
     END { printf "  %d status lines from %.0f s to %.0f s = %.2f per second | OK %d, WARN %d, ERROR %d\n",
                  n, first, last, (n - 1) / (last - first), count["OK"], count["WARN"], count["ERROR"] }' \
    "$OUT/health.csv"
# kill -9 gives a program no chance to say anything: its log just stops, with no summary at the end.
echo "  detector.log: $(grep -c '^RESULT' "$OUT/detector.log" || true) summary lines (RESULT). It just stops at:"
tail -1 "$OUT/detector.log" | sed -E 's/^\[[A-Z]+\] \[[0-9.]+\] \[detector\]: /    /; s/ \| latest.*//'
echo; echo "Files: project2-edge-ai/results/step8/ health.csv, detector.log, camera.log"
