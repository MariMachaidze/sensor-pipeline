#!/usr/bin/env bash
# Day 2 step 8: how ROS 2 programs in two containers find each other.
# Usage: bash project1-sensor-pipe/scripts/discovery_lab.sh
set -euo pipefail
cd "$(dirname "$0")/.."                      # the project1-sensor-pipe folder
WS="${WS:-$PWD/ros2_ws}"
NET=dds-lab
FAST=(-e RMW_IMPLEMENTATION=rmw_fastrtps_cpp)
CYCLONE=(-e RMW_IMPLEMENTATION=rmw_cyclonedds_cpp)

echo "Building the image and the code (fast if nothing changed)..."
docker build -q -f docker/Dockerfile.ros -t robot-ros docker >/dev/null
docker run --rm -v "$WS:/ws" robot-ros bash -c \
    'source /opt/ros/jazzy/setup.bash && colcon build --packages-select hello_robot dds_lab >/dev/null' \
    || { echo "build failed"; exit 1; }

# Our own little network. Fixed addresses for Part 4 are .10 and .11; the rest get .128 and up.
docker network inspect $NET >/dev/null 2>&1 || \
    docker network create --subnet 172.29.88.0/24 --ip-range 172.29.88.128/25 $NET >/dev/null
cleanup() { docker rm -f dds-talker dds-watch >/dev/null 2>&1 || true; }
trap cleanup EXIT

# Container 1: the step 3 talker. Its settings come from the -e options given here.
start_talker() {
    docker rm -f dds-talker >/dev/null 2>&1 || true
    docker run -d --name dds-talker --network $NET "$@" -v "$WS:/ws" robot-ros bash -c \
        "source install/setup.bash && ros2 run hello_robot talker" >/dev/null
    sleep 2   # let it start up
}

# Container 2: the stopwatch. Prints how long it took to find the talker.
find_it() {
    docker run --rm --network $NET "$@" -v "$WS:/ws" robot-ros bash -c \
        "source install/setup.bash && ros2 run dds_lab find_timer" 2>&1 | grep RESULT | sed 's/^RESULT //'
}

echo
echo "=== Part 1: domain IDs (ROS_DOMAIN_ID)"
start_talker -e ROS_DOMAIN_ID=0
printf "talker 0, stopwatch 0:  "; find_it -e ROS_DOMAIN_ID=0
printf "talker 0, stopwatch 1:  "; find_it -e ROS_DOMAIN_ID=1
start_talker -e ROS_DOMAIN_ID=1
printf "talker 1, stopwatch 1:  "; find_it -e ROS_DOMAIN_ID=1

echo
echo "=== Part 2: the 'hello' messages on the network (the first 6, while the talker starts)"
for domain in 0 1; do
    cleanup
    echo "--- talker in domain $domain"
    docker run -d --name dds-watch --network $NET robot-ros \
        timeout 5 tcpdump -i eth0 -n -l -c 6 'udp and dst net 239.0.0.0/8' >/dev/null
    sleep 1   # tcpdump is listening before the talker starts
    start_talker -e ROS_DOMAIN_ID=$domain
    docker wait dds-watch >/dev/null
    docker logs dds-watch 2>/dev/null | sed -E 's/^[0-9:.]+ IP //'
done

echo
echo "=== Part 3: Fast DDS vs Cyclone DDS (3 tries each)"
start_talker "${FAST[@]}"
for i in 1 2 3; do printf "talker Fast DDS,    stopwatch: "; find_it "${FAST[@]}"; done
for i in 1 2 3; do printf "talker Fast DDS,    stopwatch: "; find_it "${CYCLONE[@]}"; done
start_talker "${CYCLONE[@]}"
for i in 1 2 3; do printf "talker Cyclone DDS, stopwatch: "; find_it "${CYCLONE[@]}"; done

echo
echo "=== Part 4: a network that doesn't pass 'hello to everyone' (common on robot Wi-Fi)"
# LOCALHOST: only look for others on this same computer, no shouting to the whole network.
cleanup
start_talker --ip 172.29.88.10 -e ROS_AUTOMATIC_DISCOVERY_RANGE=LOCALHOST
printf "no shouting:                    "; find_it --ip 172.29.88.11 -e ROS_AUTOMATIC_DISCOVERY_RANGE=LOCALHOST
# STATIC_PEERS: "I know your address, I'll knock on your door directly." Only the stopwatch knows it.
printf "no shouting, but address known: "; find_it --ip 172.29.88.11 -e ROS_AUTOMATIC_DISCOVERY_RANGE=LOCALHOST \
    -e ROS_STATIC_PEERS=172.29.88.10
