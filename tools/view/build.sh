#!/bin/bash
# tools/view/build.sh: builds the commands for a running phone. They read the shared region's layout (src/ipc.h, src/screen.h), so they have to match iosrun.
cd "$(dirname "$(realpath "$0")")/../../build" || exit 1
[ view -nt ../tools/view/view.cpp ] && [ view -nt ../src/ipc.h ] && [ view -nt ../src/screen.h ] && exit 0
F=$(ninja -t commands iosrun | grep 'src/ipc.cpp' | head -1 | grep -oE '(-I|-isystem )[^ ]+|-D[^ ]+' | tr '\n' ' ')
clang++ -O2 -std=c++20 $F -w -o view.new ../tools/view/view.cpp && mv view.new view
