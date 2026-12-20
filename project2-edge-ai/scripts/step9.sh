#!/usr/bin/env bash
# Day 3 step 9: a rosbag2 toolkit on the real r2b recording (5 s, 15 topics, 2001 messages, 1.35 GB).
#   1. what's inside (ros2 bag info)
#   2. convert to MCAP: without compression, and with zstd (needs about 5 GB of disk, in data/step9)
#   3. the rate and gap report on all three bags (the fingerprints must match)
#   4. replay at half and double speed, and count what arrives
# Usage: bash project2-edge-ai/scripts/step9.sh
set -euo pipefail
cd "$(dirname "$0")/.."                         # the project2-edge-ai folder
P2="$PWD"
R2B="$P2/../project1-sensor-pipe/data"          # the r2b recordings from Day 2 step 5
OUT=results/step9
mkdir -p "$OUT" data/step9

# One container per command. 512 MB of shared memory: the player and the counter each get a 32 MB area.
ros() {
    docker run --rm --shm-size=512m -e FASTRTPS_DEFAULT_PROFILES_FILE=/config/fastdds_big_shm.xml \
        -v "$P2:/work" -v "$R2B:/data:ro" -v "$P2/config:/config:ro" -w /work edge-ros \
        bash -c "source /opt/ros/jazzy/setup.bash; $1"
}

echo "=== 1. What's inside: ros2 bag info (a few of the 15 topics)"
ros "ros2 bag info /data/r2b_hallway" | grep -E "Bag size|Storage id|Duration|Messages|hawk_0_left_rgb_image|d455_1_imu|lidar"

echo; echo "=== 2. Convert to MCAP: once without compression, once with zstd"
for name in mcap mcap_zstd; do
    ros "rm -rf /work/data/step9/hallway_$name      # convert refuses to overwrite a bag
         start=\$(date +%s%N)
         ros2 bag convert -i /data/r2b_hallway -o /config/bag_$name.yaml > /dev/null 2>&1
         echo \"  hallway_$name: \$(du -sh /work/data/step9/hallway_$name | cut -f1) on disk, converted in \$(( (\$(date +%s%N) - start) / 1000000 )) ms\""
done

echo; echo "=== 3. The rate and gap report: the original, then the two MCAP copies"
ros "cd tools && python3 -m pytest -q -p no:cacheprovider test_bag_report.py | tail -1"
ros "python3 tools/bag_report.py /data/r2b_hallway data/step9/hallway_mcap data/step9/hallway_mcap_zstd" \
    2>&1 | grep -v '^\[INFO' | tee "$OUT/report.txt"

# The counter starts first and says READY. The player then waits 3 s (--delay): messages sent before
# the counter has found a topic are simply lost, and finding 15 topics while the player is busy
# unpacking its first messages took up to 1.5 s in tests. It reads at most 300 messages ahead
# (the default, 1000, held 1.8 GB of pictures in memory).
# While it plays, the player's own memory peak (VmHWM in /proc) is read every 0.1 s.
echo; echo "=== 4. Replay the MCAP + zstd bag at half and double speed"
for rate in 0.5 2.0; do
    ros "python3 tools/topic_rates.py data/step9/hallway_mcap_zstd $rate 40 > /tmp/rates.txt 2>&1 &
         until grep -q READY /tmp/rates.txt; do sleep 0.2; done
         ros2 bag play data/step9/hallway_mcap_zstd --rate $rate --delay 3 --read-ahead-queue-size 300 \
             --disable-keyboard-controls > /tmp/play.log 2>&1 &
         player=\$!; peak=0
         while kill -0 \$player 2>/dev/null; do
             kb=\$(awk '/VmHWM/ {print \$2}' /proc/\$player/status 2>/dev/null || true); [ -n \"\$kb\" ] && peak=\$kb
             sleep 0.1
         done
         wait
         grep -vE 'READY' /tmp/rates.txt
         echo \"  PLAYER memory peak \$(( peak / 1024 )) MB | warnings: \$(grep -c WARN /tmp/play.log || true)\"" \
        | tee "$OUT/replay_${rate}x.txt" | grep -E "REPLAY|topic|hawk_0_left_rgb_image|d455_1_imu|lidar|RESULT|PLAYER"
done
echo; echo "Files: project2-edge-ai/results/step9/ report.txt, replay_0.5x.txt, replay_2.0x.txt"
echo "Bags (not in git, about 5 GB): project2-edge-ai/data/step9/"
