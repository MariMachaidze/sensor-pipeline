#!/usr/bin/env bash
# Day 3 step 2: one camera node, many cameras. Switch the camera with a parameter, no rebuild.
# Then add a NEW camera in another package and show the node's program file did not change.
# Usage: bash project2-edge-ai/scripts/step2.sh
set -euo pipefail
cd "$(dirname "$0")/.."                         # the project2-edge-ai folder
P2="$PWD"
R2B="$P2/../project1-sensor-pipe/data"          # the r2b recordings from Day 2 step 5
mkdir -p data results/step2

echo "Building the ROS image (first time: a few minutes)..."
docker build -q -f docker/Dockerfile.ros -t edge-ros docker >/dev/null
ros() {   # run a command in the ROS container, with the workspace, recordings, video and results
    docker run --rm -v "$P2/ros2_ws:/ws" -v "$R2B:/data:ro" -v "$P2/data:/videos" -v "$P2/results/step2:/results" \
        -e MAKEFLAGS=-j3 edge-ros bash -c "source /opt/ros/jazzy/setup.bash; [ -f install/setup.bash ] && source install/setup.bash; $1"
}

if [ ! -f data/hallway.mp4 ]; then
    echo; echo "=== 0. Make a video file from the recording (for the video-file camera)"
    docker run --rm -v "$P2:/work" -v "$R2B:/data:ro" -w /work edge-export \
        python3 tools/make_video.py /data/r2b_hallway hawk_0_left_rgb_image data/hallway.mp4
fi

echo; echo "=== 1. Build camera_hal: the interface, 4 cameras, the node"
ros 'colcon build --packages-select camera_hal --event-handlers console_cohesion- >/dev/null && echo built'
ros 'echo "camera_node fingerprint: $(md5sum install/camera_hal/lib/camera_hal/camera_node | cut -c1-12)";
     echo "camera code linked into camera_node: $(ldd install/camera_hal/lib/camera_hal/camera_node | grep -c camera_hal_plugins) libraries"'

echo; echo "=== 2. The SAME program, 3 cameras + 1 wrong name, chosen by parameter (3 s each)"
ros 'run() { echo; echo "--- $1"; timeout -s INT 3 ros2 run camera_hal camera_node --ros-args "${@:2}" 2>&1 \
              | sed -E "s/^\[[A-Z]+\] \[[0-9.]+\] \[camera\]: //" || true; }
     run "simulated"  -p camera_type:=camera_hal::SimCamera -p save_picture:=/results/sim.jpg
     run "video file" -p camera_type:=camera_hal::VideoFileCamera -p path:=/videos/hallway.mp4 \
                      -p save_picture:=/results/video.jpg
     run "recording"  -p camera_type:=camera_hal::RecordedCamera -p path:=/data/r2b_hallway \
                      -p topic:=hawk_0_left_rgb_image -p save_picture:=/results/recorded.jpg
     run "a camera nobody installed" -p camera_type:=camera_hal::UsbCamera'

echo; echo "=== 3. Another team adds a camera in a NEW package. camera_hal is not rebuilt."
ros 'colcon build --packages-select extra_cameras --event-handlers console_cohesion- >/dev/null && echo built extra_cameras'
ros 'echo "camera_node fingerprint: $(md5sum install/camera_hal/lib/camera_hal/camera_node | cut -c1-12)  (same as before?)"
     timeout -s INT 3 ros2 run camera_hal camera_node --ros-args -p camera_type:=extra_cameras::ColourBarsCamera \
         -p save_picture:=/results/colour_bars.jpg 2>&1 | sed -E "s/^\[[A-Z]+\] \[[0-9.]+\] \[camera\]: //" || true'

echo; echo "=== 4. Tests (each camera made by name through pluginlib)"
ros 'colcon test --packages-select camera_hal --event-handlers console_cohesion- >/dev/null; colcon test-result --verbose'
echo; echo "Pictures: project2-edge-ai/results/step2/{sim,video,recorded,colour_bars}.jpg"
