#!/usr/bin/env bash
# Day 3 step 7: a small budget, like a small robot computer.
# The camera runs in its own container with no limits: it plays the sensor.
# The detector runs in a second container with a CPU and a memory limit (docker run --cpus --memory).
# They talk like step 3's best setup: same network (--network host) + same shared memory (--ipc host).
#   1. build   2. whole Mac vs the budget (2 CPUs, 2 GB)   3. cut the CPU while it runs
#   4. too little memory   5. the charts
# Usage: bash project2-edge-ai/scripts/step7.sh        (RUN_SECONDS=12 by default)
set -euo pipefail
cd "$(dirname "$0")/.."                         # the project2-edge-ai folder
P2="$PWD"
R2B="$P2/../project1-sensor-pipe/data"          # the r2b recordings from Day 2 step 5
RUN_SECONDS=${RUN_SECONDS:-12}
OUT=results/step7
mkdir -p "$OUT"
# --memory-swap = --memory: no swap space either, so 2g really means 2 GB.
BUDGET=(--cpus=2 --memory=2g --memory-swap=2g)
SMALL_MEMORY=${SMALL_MEMORY:-128m}

echo "Building the images (cached after step 6)..."
docker build -q -f docker/Dockerfile.ros -t edge-ros docker >/dev/null
docker build -q -f docker/Dockerfile.export -t edge-export docker >/dev/null

SHARED=(--network host --ipc host -e FASTRTPS_DEFAULT_PROFILES_FILE=/config/fastdds_big_shm.xml
        -v "$P2/ros2_ws:/ws" -v "$P2/config:/config:ro")
SETUP='source /opt/ros/jazzy/setup.bash; source install/setup.bash;'
py() { docker run --rm -v "$P2:/work" -w /work edge-export "$@"; }
cleanup() { docker rm -f edge-cam edge-det >/dev/null 2>&1 || true; }
# A program killed with signal 9 (section 4) can't delete its shared-memory files: they stay in
# /dev/shm, 35 MB each, until someone removes them. Fast DDS has a tool that removes only unused ones.
clean_shm() { docker run --rm --ipc host edge-ros bash -c "source /opt/ros/jazzy/setup.bash; fastdds shm clean" >/dev/null; }
trap cleanup EXIT
cleanup
clean_shm

echo; echo "=== 1. Build (the detector now also records its CPU limit for every picture)"
docker run --rm -v "$P2/ros2_ws:/ws" -v "$P2/../day1-cpp/include:/day1/include:ro" -e MAKEFLAGS=-j3 edge-ros \
    bash -c "source /opt/ros/jazzy/setup.bash; colcon build --packages-select camera_hal detector \
             --event-handlers console_cohesion- >/dev/null && echo built"

# The detector, in the background, in a container with the limits given ($5...).
# The node program is started directly, not with "ros2 run": that is a Python program which would
# sit in the same container, use memory too, and hide the exit code (section 4 below needs it).
# When it stops, the same container prints what the KERNEL counted for it (/sys/fs/cgroup):
#   usage_usec     CPU time used, all threads together
#   nr_periods     100-ms windows it wanted CPU in (only counted when there is a CPU limit)
#   nr_throttled   windows where it used up its allowance and was paused until the next window
#   memory.peak    the most memory it ever held (including file cache the kernel could drop)
#   oom_kill       times the kernel killed a program here for going over the memory limit
start_detector() {   # $1 = name, $2 = seconds, $3 = model file, $4 = model threads, then docker limits
    local name=$1 seconds=$2 model=$3 threads=$4; shift 4
    docker run -d --name edge-det "$@" "${SHARED[@]}" -v "$P2/models:/models:ro" -v "$P2/results:/results" \
        edge-ros bash -c "$SETUP
        timeout -s INT $seconds install/detector/lib/detector/detector_node --ros-args -p threads:=$threads -p seats:=1 \
            -p model:=/models/$model -p timing_csv:=/results/step7/live_$name.csv
        echo DETECTOR EXIT \$?
        cat /sys/fs/cgroup/cpu.stat; echo memory_peak \$(cat /sys/fs/cgroup/memory.peak)
        sed 's/^/memory_/' /sys/fs/cgroup/memory.events" >/dev/null
}
# The camera: 30 pictures/s from the r2b hallway recording, starts when the detector listens.
camera() {   # $1 = name, $2 = seconds
    docker run --rm --name edge-cam "${SHARED[@]}" -v "$R2B:/data:ro" edge-ros bash -c "$SETUP
        timeout -s INT $2 ros2 run camera_hal camera_node --ros-args -p camera_type:=camera_hal::RecordedCamera \
            -p path:=/data/r2b_hallway -p topic:=hawk_0_left_rgb_image -p wait_for_listener:=true" \
        > "$OUT/camera_$1.log" 2>&1 || true
}
# Wait for the detector to stop, keep its log, and print the results + what the kernel counted.
finish() {   # $1 = name, $2 = label for the table
    docker wait edge-det >/dev/null
    local log="$OUT/detector_$1.log"
    docker logs edge-det > "$log" 2>&1
    docker rm edge-det >/dev/null
    grep -oE "model threads.*" "$log" | sed 's/^/  /'
    local sent reached thrown checked left rate age_med age_p95 used periods paused peak
    sent=$(sed -nE 's/^SENT ([0-9]+).*/\1/p' "$OUT/camera_$1.log")
    read -r reached thrown checked left < <(sed -nE \
        's/^PICTURES reached us ([0-9]+) \| thrown out by our queue ([0-9]+) \| checked ([0-9]+) \| left at the end ([0-9]+)/\1 \2 \3 \4/p' \
        "$log") || true
    rate=$(sed -nE 's/^RESULT checked [0-9]+ pictures in [0-9.]+ s = ([0-9.]+) per second/\1/p' "$log")
    read -r age_med age_p95 < <(sed -nE 's/^ +camera -> boxes sent +([0-9.]+) +([0-9.]+) .*/\1 \2/p' "$log") || true
    used=$(awk '/^usage_usec/ {print $2}' "$log")
    periods=$(awk '/^nr_periods/ {print $2}' "$log")
    paused=$(awk '/^nr_throttled/ {print $2}' "$log")
    peak=$(awk '/^memory_peak/ {print $2}' "$log")
    echo "  PICTURES camera sent $sent | lost inside ROS $((sent - reached)) | thrown out by our queue $thrown" \
         "| checked $checked = $rate per second"
    sed -n '/^ *ms per picture/,/camera -> boxes/p' "$log" | grep -vE "travel|postprocess|publish"
    awk -v u="$used" -v c="$checked" -v w="$periods" -v n="$paused" -v m="$peak" 'BEGIN {
        if (w > 0) paused = sprintf("used up its allowance in %d of %d windows", n, w)
        else       paused = "no limit, never paused"
        printf "  KERNEL CPU time %.1f s = %.0f ms per checked picture | %s | memory peak %.0f MB\n",
               u / 1e6, u / 1e3 / c, paused, m / 1048576 }'
    echo "$1,\"$2\",$sent,$reached,$thrown,$checked,$rate,$age_med,$age_p95,$used,$periods,$paused,$peak" >> "$OUT/runs.csv"
}
live() {   # $1 = name, $2 = label, $3 = model file, $4 = threads, then docker limits
    local name=$1 label=$2 model=$3 threads=$4; shift 4
    echo; echo "--- $label"
    start_detector "$name" $((RUN_SECONDS + 4)) "$model" "$threads" "$@"
    camera "$name" "$RUN_SECONDS"
    finish "$name" "$label"
}

echo "run,label,sent,reached,thrown,checked,per_second,age_median_ms,age_p95_ms,cpu_usec,windows,paused_windows,memory_peak_bytes" \
    > "$OUT/runs.csv"
echo; echo "=== 2. The budget: camera (30 pictures/s) -> detector (1 seat), $RUN_SECONDS s each"
live whole_mac "whole Mac, INT8, 4 threads"     yolo11n_int8.onnx 4
live default   "2 CPUs, INT8, threads not set"  yolo11n_int8.onnx 0 "${BUDGET[@]}"
live 2_threads "2 CPUs, INT8, 2 threads"        yolo11n_int8.onnx 2 "${BUDGET[@]}"
live fp32      "2 CPUs, FP32, 2 threads"        yolo11n.onnx      2 "${BUDGET[@]}"

# A hot robot computer slows itself down to cool off. Here: cut the CPU limit while it runs.
echo; echo "=== 3. Cut the CPU while it runs: 2 CPUs -> 1 -> 0.5 -> back to 2, about 10 s each"
start_detector cut 50 yolo11n_int8.onnx 2 "${BUDGET[@]}"
camera cut 46 &
camera_pid=$!
for step in "12 1" "10 0.5" "10 2"; do
    read -r wait cpus <<< "$step"
    sleep "$wait"
    docker update --cpus="$cpus" edge-det >/dev/null && echo "  CPU limit -> $cpus"
done
wait "$camera_pid"
finish cut "cut: 2 -> 1 -> 0.5 -> 2 CPUs"
grep -E "last second" "$OUT/detector_cut.log" | sed -E 's/^\[[A-Z]+\] \[[0-9.]+\] \[detector\]: /    /; s/ \| latest.*//'

echo; echo "=== 4. Too little memory: the same detector, 2 CPUs and only $SMALL_MEMORY"
start_detector small_memory 14 yolo11n_int8.onnx 2 --cpus=2 --memory="$SMALL_MEMORY" --memory-swap="$SMALL_MEMORY"
camera small_memory 10
docker wait edge-det >/dev/null
docker logs edge-det > "$OUT/detector_small_memory.log" 2>&1
docker rm edge-det >/dev/null
# (|| true: if it died early these lines are missing, and that is not an error of this script)
{ grep -E "model loaded|last second|^PICTURES" "$OUT/detector_small_memory.log" || echo "(no other lines)"; } | head -4 \
    | sed -E 's/^\[[A-Z]+\] \[[0-9.]+\] \[detector\]: /  /; s/ \| latest.*//'
awk '/^DETECTOR EXIT/ { code = $3 } /^memory_peak/ { peak = $2 } /^memory_oom_kill / { kills = $2 }
     END { printf "  detector exit code %s (normal stop = 124, timeout'"'"'s code; 137 = 128 + 9, killed by signal 9)\n" \
                  "  KERNEL killed a program here for memory: %d time(s) | memory peak %.0f MB\n",
                  code, kills, peak / 1048576 }' "$OUT/detector_small_memory.log"
echo "  camera: $(grep -E '^SENT' "$OUT/camera_small_memory.log" || echo 'sent nothing')"
clean_shm   # the killed detector left its shared memory behind

echo; echo "=== 5. The charts"
py python3 tools/plot_budget.py "$OUT" "$OUT/budget.png" "$OUT/cut.png"
echo; echo "Files: project2-edge-ai/results/step7/ budget.png, cut.png, runs.csv, live_*.csv"
