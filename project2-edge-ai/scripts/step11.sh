#!/usr/bin/env bash
# Day 3 step 11: the triage report. Plant problems in a real recording, then find them.
#   1. test the planting and the search with made-up times
#   2. triage the ORIGINAL r2b hallway bag: what is already wrong in it (step 9 saw some)
#   3. copy it with four problems planted (needs about 1.6 GB of disk, in data/step11)
#   4. triage the planted copy, then grade it against the answer key
#   5. draw each planted problem next to the original: its fingerprint
# Usage: bash project2-edge-ai/scripts/step11.sh
set -euo pipefail
cd "$(dirname "$0")/.."                         # the project2-edge-ai folder
P2="$PWD"
R2B="$P2/../project1-sensor-pipe/data"          # the r2b recordings from Day 2 step 5
OUT=results/step11
mkdir -p "$OUT"
rm -rf "$P2/data/step11" && mkdir -p "$P2/data/step11"   # the planted copy from an earlier run

ros() {
    docker run --rm -v "$P2:/work" -v "$R2B:/data:ro" -w /work edge-ros \
        bash -c "source /opt/ros/jazzy/setup.bash; $1" 2>&1 | grep -v '^\[INFO'
}

echo "=== 1. Test the planting and the search (made-up times, no ROS)"
ros "cd tools && python3 -m pytest -q -p no:cacheprovider test_triage.py | tail -1"

echo; echo "=== 2. Triage the original bag: what is already wrong in it?"
ros "python3 tools/triage.py /data/r2b_hallway --json $OUT/findings_original.json \
     --signals $OUT/signals_original.csv" | tee "$OUT/triage_original.txt"

echo; echo "=== 3. Plant four problems in a copy"
ros "python3 tools/plant_problems.py /data/r2b_hallway data/step11/hallway_planted $OUT/planted.json" \
    | tee "$OUT/planted.txt"

echo; echo "=== 4. Triage the planted copy, then grade it"
ros "python3 tools/triage.py data/step11/hallway_planted --baseline $OUT/findings_original.json \
     --key $OUT/planted.json --signals $OUT/signals_planted.csv" | tee "$OUT/triage_planted.txt"

echo; echo "=== 5. The picture: each planted problem next to the original"
docker build -q -f docker/Dockerfile.export -t edge-export docker >/dev/null      # the Python image that drew steps 6 and 7 charts
docker run --rm -v "$P2:/work" -w /work edge-export python3 tools/plot_triage.py \
    "$OUT/signals_original.csv" "$OUT/signals_planted.csv" "$OUT/planted.json" "$OUT/fingerprints.png"

echo; echo "Files: project2-edge-ai/results/step11/ fingerprints.png, triage_original.txt, planted.txt, triage_planted.txt (+ json, csv)"
echo "The planted bag (not in git, about 1.6 GB): project2-edge-ai/data/step11/hallway_planted"
