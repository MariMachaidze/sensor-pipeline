#!/usr/bin/env bash
# Day 2 step 14: everything live for Foxglove on the Mac.
#   the real r2b LiDAR + camera (replayed on a loop), the robot's frames (step 9),
#   the detector + motor (step 5) and foxglove_bridge, which streams it all on port 8765.
# Usage: bash project1-sensor-pipe/scripts/dashboard.sh
#   then in Foxglove: Open connection -> Foxglove WebSocket -> ws://localhost:8765
#   Ctrl+C stops everything.
set -euo pipefail
cd "$(dirname "$0")/.."                      # the project1-sensor-pipe folder
WS="${WS:-$PWD/ros2_ws}"
DATA="$PWD/data"

echo "Building the image and the code (fast if nothing changed)..."
docker build -q -f docker/Dockerfile.ros -t robot-ros docker >/dev/null
docker run --rm -v "$WS:/ws" robot-ros bash -c \
    'source /opt/ros/jazzy/setup.bash && colcon build --packages-up-to obstacle_stop robot_frames >/dev/null' \
    || { echo "build failed"; exit 1; }

docker rm -f dashboard >/dev/null 2>&1 || true
TTY=$([ -t 0 ] && echo -it || echo -i)       # a real terminal: SPACE pauses the replay
# -p 8765:8765: the Mac's port 8765 leads to the container's port 8765 (where the bridge listens).
docker run --rm $TTY --name dashboard -p 8765:8765 -v "$WS:/ws" -v "$DATA:/data:ro" robot-ros bash -c '
    source install/setup.bash
    ros2 launch robot_frames robot.launch.py >/tmp/frames.log 2>&1 &
    ros2 launch obstacle_stop obstacle_stop.launch.py &
    ros2 launch foxglove_bridge foxglove_bridge_launch.xml >/tmp/bridge.log 2>&1 &
    sleep 3
    echo
    echo "=== Ready. In Foxglove: Open connection -> Foxglove WebSocket -> ws://localhost:8765"
    echo "=== Ctrl+C here stops everything."
    echo
    ros2 bag play /data/r2b_hallway --regex "pandar_xt_32_0_lidar|d455_1_rgb_image$" --loop 2>&1 \
        | grep -v -E "Press|keyboard|Set rate|Playback until"'
