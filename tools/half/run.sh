#!/bin/bash
# tools/half/run.sh [CASES]: src/half.h against qemu-aarch64 on random cases
cd ~/ios-native/tools/half; B=~/ios-native/build/half; mkdir -p $B; clang --target=aarch64-linux-gnu -march=armv8.6-a -O1 -nostdlib -static -ffreestanding -fuse-ld=lld -o $B/arm arm.c && g++ -O2 -std=c++20 -o $B/check check.cpp && $B/check make ${1:-300000} > $B/cases && qemu-aarch64-static -cpu max $B/arm < $B/cases > $B/answers; $B/check test $B/cases $B/answers
