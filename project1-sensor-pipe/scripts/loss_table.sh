#!/usr/bin/env bash
# Day 2 step 7: two containers, a network that loses packets on purpose, and a table of what arrives.
# Usage: bash project1-sensor-pipe/scripts/loss_table.sh
set -euo pipefail
cd "$(dirname "$0")/.."                      # the project1-sensor-pipe folder
WS="${WS:-$PWD/ros2_ws}"                     # the ROS workspace, shared with both containers
NET=qos-lab
COUNT=100                                    # messages per run (20 per second = 5 s)
# Use the network for everything. Otherwise Fast DDS may use shared memory, which tc can't touch.
DDS=(-e FASTDDS_BUILTIN_TRANSPORTS=UDPv4)

echo "Building the image and the code (fast if nothing changed)..."
docker build -q -f docker/Dockerfile.ros -t robot-ros docker >/dev/null
docker run --rm -v "$WS:/ws" robot-ros bash -c \
    'source /opt/ros/jazzy/setup.bash && colcon build --packages-up-to qos_lab >/dev/null' \
    || { echo "build failed"; exit 1; }

docker network inspect $NET >/dev/null 2>&1 || docker network create $NET >/dev/null
cleanup() { docker rm -f qos-send qos-recv >/dev/null 2>&1 || true; }
trap cleanup EXIT

# One run: run <loss %> <sender reliable?> <receiver reliable?> <bytes per message> [history depth]
run() {
    local depth=${5:-10}
    cleanup
    docker run -d --name qos-recv --network $NET "${DDS[@]}" -v "$WS:/ws" robot-ros bash -c \
        "source install/setup.bash && ros2 run qos_lab receiver --ros-args -p reliable:=$3 -p count:=$COUNT -p depth:=$depth" >/dev/null
    # NET_ADMIN: this container may change its own network settings. Only the SENDER loses packets.
    docker run -d --name qos-send --network $NET --cap-add NET_ADMIN "${DDS[@]}" -v "$WS:/ws" robot-ros bash -c \
        "tc qdisc add dev eth0 root netem loss $1% && source install/setup.bash && \
         ros2 run qos_lab sender --ros-args -p reliable:=$2 -p size_bytes:=$4 -p count:=$COUNT -p depth:=$depth" >/dev/null
    docker wait qos-recv >/dev/null
    local sender
    sender=$([ "$2" = true ] && echo reliable || echo "best effort")
    printf "loss %2s%%  %6s bytes  depth %3s  sender=%-11s " "$1" "$4" "$depth" "$sender"
    docker logs qos-recv 2>&1 | grep RESULT | sed 's/^RESULT //'
}

echo
echo "=== Part 1: QoS mismatch (no packet loss)"
run 0 true false 100
run 0 false true 100
docker logs qos-recv 2>&1 | grep -i -m1 incompatible || true

echo
echo "=== Part 2: loss table"
for loss in 0 5 20; do
    for size in 100 10000; do
        run "$loss" false false "$size"
        run "$loss" true true "$size"
    done
done

