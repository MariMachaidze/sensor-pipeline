#!/usr/bin/env bash
# Day 2 step 15: build every ROS 2 package with AddressSanitizer, run all their tests, then the
# Python tests. GitHub Actions runs exactly this script. You can run it the same way:
#   docker run --rm -v "$PWD:/repo" -w /repo ros:jazzy-ros-base bash project1-sensor-pipe/scripts/ci_test.sh
set -eo pipefail                          # stop at the first failure (no -u: ROS setup files need it off)
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
# How many things to compile at once. ASan builds are memory hungry: 2 fits an 8 GB Mac
# (more got "Killed": out of memory). GitHub's machines have 16 GB, so CI sets JOBS=4.
JOBS="${JOBS:-2}"
export MAKEFLAGS="-j$JOBS"
WS="$(mktemp -d)"                         # a throw-away folder: never mixes with your normal build
cp -r "$REPO/project1-sensor-pipe/ros2_ws/src" "$WS/"
source /opt/ros/jazzy/setup.bash
cd "$WS"

echo "=== Build with AddressSanitizer"
colcon build --parallel-workers 1 --event-handlers console_cohesion+ --cmake-args -DCMAKE_BUILD_TYPE=Debug \
    "-DCMAKE_CXX_FLAGS=-fsanitize=address -fno-omit-frame-pointer" -DDAY1_DIR="$REPO/day1-cpp"

echo "=== C++ tests (a memory error or leak = a failed test)"
colcon test --return-code-on-test-failure --event-handlers console_cohesion+
colcon test-result --verbose

echo "=== Python tests"
PYTHONDONTWRITEBYTECODE=1 python3 -m pytest -p no:cacheprovider -v "$REPO/project1-sensor-pipe/tools"
