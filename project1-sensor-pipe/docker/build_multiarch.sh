#!/usr/bin/env bash
# Day 2 step 2: build the slim image for two chip types, then check each one.
# Usage: bash project1-sensor-pipe/docker/build_multiarch.sh
set -euo pipefail            # stop at the first error
cd "$(dirname "$0")/../.."   # go to the repo root

build_and_check() {
    local arch=$1
    local image="sensor-stats:$arch"
    local start=$SECONDS

    # --no-cache: build everything from zero, so the two times are fair to compare
    # --load: put the finished image in the local image list
    docker buildx build --platform "linux/$arch" --no-cache --load \
        -f project1-sensor-pipe/docker/Dockerfile.slim -t "$image" day1-cpp
    local build_time=$((SECONDS - start))

    echo "=== $arch results"
    echo "build time: $build_time s"
    echo "chip:       $(docker run --rm --platform "linux/$arch" "$image" uname -m)"
    echo "program:    $(docker run --rm --platform "linux/$arch" "$image")"
}

build_and_check arm64   # this Mac, a Jetson, a Raspberry Pi
build_and_check amd64   # most laptops, servers and cloud machines
