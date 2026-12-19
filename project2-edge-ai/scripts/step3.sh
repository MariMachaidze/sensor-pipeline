#!/usr/bin/env bash
# Day 3 step 3: send the real 1920x1200 HAWK pictures (6.9 MB each, 30 per second) from one
# container to another, and count how many arrive. Then try each fix ON ITS OWN against the start:
#   0. own networks            each container has its own network (the Docker default)
#   1. own networks + buffers  bigger waiting rooms for arriving packets
#   2. shared network          --network host: both containers use the same network
#   3. shared net + memory     --network host --ipc host: they also see the same memory
# Usage: bash project2-edge-ai/scripts/step3.sh
set -euo pipefail
cd "$(dirname "$0")/.."                       # the project2-edge-ai folder
P2="$PWD"
R2B="$P2/../project1-sensor-pipe/data"
OUT="$P2/results/step3"
NET=edge-net
SEND_SECONDS=10
mkdir -p "$OUT"

echo "Building (fast if nothing changed)..."
docker build -q -f docker/Dockerfile.ros -t edge-ros docker >/dev/null
docker run --rm -v "$P2/ros2_ws:/ws" -e MAKEFLAGS=-j3 edge-ros bash -c \
    'source /opt/ros/jazzy/setup.bash && colcon build --packages-select camera_hal transport_lab >/dev/null' \
    || { echo "build failed"; exit 1; }
docker network inspect $NET >/dev/null 2>&1 || docker network create $NET >/dev/null
docker rm -f edge-recv >/dev/null 2>&1 || true

BUFFERS=(-e FASTRTPS_DEFAULT_PROFILES_FILE=/config/fastdds_big_buffers.xml)
SYSCTLS=(--sysctl net.core.rmem_max=33554432 --sysctl net.core.wmem_max=33554432
         --sysctl net.ipv4.ipfrag_high_thresh=134217728 --sysctl net.ipv4.ipfrag_time=3)
ROS='source /opt/ros/jazzy/setup.bash && source install/setup.bash &&'

run_setup() {   # $1 = name, the rest = docker options for BOTH containers
    local name="$1"; shift
    echo; echo "=== $name"
    # Receiver: in the background, listens for SEND_SECONDS + 6 s. Before and after, it copies the
    # kernel's UDP counters: RcvbufErrors = packets thrown away because the waiting room was full.
    # (With --network host these counters are the whole computer's, but nothing else is sending.)
    docker run -d --name edge-recv "$@" -v "$P2/ros2_ws:/ws" -v "$P2/config:/config:ro" edge-ros bash -c \
        "$ROS grep Udp: /proc/net/snmp | sed 's/^/BEFORE /';
         timeout -s INT $((SEND_SECONDS + 6)) ros2 run transport_lab picture_counter;
         grep Udp: /proc/net/snmp | sed 's/^/AFTER /'" >/dev/null
    sleep 1
    # Sender: the step 2 camera node with the RECORDED camera, 30 pictures per second.
    docker run --rm --name edge-send "$@" -v "$P2/ros2_ws:/ws" -v "$P2/config:/config:ro" -v "$R2B:/data:ro" \
        edge-ros bash -c "$ROS sleep 2 && timeout -s INT $SEND_SECONDS ros2 run camera_hal camera_node --ros-args \
        -p camera_type:=camera_hal::RecordedCamera -p path:=/data/r2b_hallway -p topic:=hawk_0_left_rgb_image \
        -p wait_for_listener:=true" > "$OUT/send.log" 2>&1 || true
    docker wait edge-recv >/dev/null
    docker logs edge-recv > "$OUT/recv.log" 2>&1
    docker rm edge-recv >/dev/null
    local sent received
    sent=$(grep -oE 'SENT [0-9]+' "$OUT/send.log" | grep -oE '[0-9]+' || echo 0)
    received=$(grep -oE 'RESULT received [0-9]+' "$OUT/recv.log" | grep -oE '[0-9]+' || echo 0)
    grep -E 'last second' "$OUT/recv.log" | sed -E 's/^\[[A-Z]+\] \[[0-9.]+\] \[picture_counter\]: /  receiver: /' | head -3
    grep -E '^RESULT' "$OUT/recv.log" | sed 's/^/  /'
    local drops
    drops=$(awk '/^BEFORE Udp: [A-Z]/ { for (i = 3; i <= NF; i++) if ($i == "RcvbufErrors") c = i }
                 /^BEFORE Udp: [0-9]/ { before = $c }  /^AFTER Udp: [0-9]/ { after = $c }
                 END { print after - before }' "$OUT/recv.log")
    echo "  kernel: $drops pieces thrown away because the waiting room (socket buffer) was full"
    local age_avg age_worst
    age_avg=$(grep -oE 'age average [0-9.]+' "$OUT/recv.log" | grep -oE '[0-9.]+$' || echo -)
    age_worst=$(grep -oE 'worst [0-9.]+' "$OUT/recv.log" | grep -oE '[0-9.]+$' || echo -)
    awk -v n="$name" -v s="$sent" -v r="$received" -v a="$age_avg" -v w="$age_worst" -v d="$drops" 'BEGIN {
        lost = (s > 0) ? 100 * (s - r) / s : 0
        printf "  sent %d, received %d: lost %.0f%%, so about %.0f of 30 pictures per second arrive\n", s, r, lost, 30 * (100 - lost) / 100
        printf "%-26s %5d %9d %6.0f%% %10s %10s %11s\n", n, s, r, lost, a, w, d >> "'"$OUT"'/table.txt" }'
}

printf "%-26s %5s %9s %7s %10s %10s %11s\n" setup sent received lost "age avg ms" "worst ms" "room full" > "$OUT/table.txt"
run_setup "0. own networks"            --network $NET
run_setup "1. own networks + buffers"  --network $NET "${SYSCTLS[@]}" "${BUFFERS[@]}"
# Row 2 is a TRAP with Fast DDS: both containers now have the same network addresses, so DDS thinks
# "same computer" and writes pictures into shared memory, but without --ipc host that memory is NOT
# shared. Measured: alone, 0 of ~280 arrived (3 runs); inside this script, some runs fall back to the
# network and flood the small 229 KB waiting room instead. Never use --network host without --ipc host.
run_setup "2. shared network"          --network host
run_setup "3. shared net + memory"     --network host --ipc host

echo; echo "=== Summary (also in project2-edge-ai/results/step3/table.txt)"
cat "$OUT/table.txt"
