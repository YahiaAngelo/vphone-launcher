#!/bin/bash
# old.sh [FOLDER]: builds everything on Ubuntu 24.04 in a container (podman, without root) and packs it, so that the package runs on every Linux whose C library is 2.39 or newer, with Qt in it.
# WORK=FOLDER: where the container and the build go (some 9 GB; default a folder in /tmp, which on many systems is memory). What was built there is used again. JOBS=N as in build.sh.
set -e; cd "$(dirname "$(realpath "$0")")/../.."; R=$PWD; O=$(realpath -m "${1:-dist}"); W=${WORK:-/tmp/vphone-launcher-old}; mkdir -p "$W"/{home/ios-native,pod,run} "$O"
command -v podman > /dev/null || { echo "old.sh: podman is missing"; exit 1; }
p() { podman --root "$W/pod" --runroot "$W/run" "$@"; }; N=vphone-launcher-build
if ! p image exists $N; then echo "== Ubuntu 24.04 with its compilers"; p rm -fi made > /dev/null; p run --name made docker.io/library/ubuntu:24.04 bash -c 'set -e; export DEBIAN_FRONTEND=noninteractive; apt-get update -qq
    apt-get install -y -qq --no-install-recommends ca-certificates curl git cmake ninja-build g++-14 clang-18 lld-18 llvm-18 python3 pkg-config patch perl make file p7zip-full xz-utils zstd libfuse3-dev libssl-dev zlib1g-dev libbz2-dev \
        libgl-dev libopengl-dev libegl-dev libxkbcommon-dev libvulkan-dev libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev libxss-dev libxtst-dev libwayland-dev wayland-protocols libdecor-0-dev libdbus-1-dev libglib2.0-0t64 libfontconfig1 libxcb-cursor0 libxcb-icccm4 libxcb-image0 libxcb-keysyms1 libxcb-render-util0 libxcb-shape0 libxcb-xinerama0 libxcb-xkb1 libxkbcommon-x11-0 > /dev/null
    for t in clang clang++ ld64.lld ld.lld; do ln -sf /usr/bin/$t-18 /usr/local/bin/$t; done; for t in "gcc cc" "g++ c++"; do set -- $t; ln -sf /usr/bin/$1-14 /usr/local/bin/$1; ln -sf /usr/bin/$1-14 /usr/local/bin/$2; done
    rm -f /usr/lib/x86_64-linux-gnu/lib{fuse3,ssl,crypto,bz2,z}.so; apt-get clean'; p commit -q made $N > /dev/null; p rm -f made > /dev/null; fi
# the sources as git has them (with changes not committed yet), the other projects as build.sh fetched them here, if it did
git ls-files -z -co --exclude-standard | tar c --null -T - | tar x -C "$W/home/ios-native"; for d in dynarmic third/reims-vgpu third/metal2vulkan third/apfs-fuse; do [ ! -e $d/.git ] || [ -e "$W/home/ios-native/$d/.git" ] || { mkdir -p "$W/home/ios-native/$d"; tar c --exclude=./target -C $d . | tar x -C "$W/home/ios-native/$d"; }; done
p run --rm -v "$W/home":/home/build:z -e HOME=/home/build -e JOBS="${JOBS:-$(nproc)}" -w /home/build/ios-native $N bash tools/linux/inside.sh
cp "$W"/home/ios-native/dist/*.zst* "$O"/; ls -la "$O" | cut -c25-
