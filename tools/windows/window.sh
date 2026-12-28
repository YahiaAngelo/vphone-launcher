#!/bin/bash
# tools/windows/window.sh [SECONDS [PICTURE.bmp]]: the phone of tools/windows/phone.sh in a window (window.cpp). In Git Bash.
cd "$(dirname "$0")/../.."; . third/win/env.sh; S=$(pwd)/systems/full; D=$S/${PHONE:-phone}; O=build/win/window.exe
[ $O -nt tools/windows/window.cpp ] && [ $O -nt src/os_windows.cpp ] || clang++ -std=c++20 -O2 -static -Wl,--disable-high-entropy-va,--disable-dynamicbase,--disable-reloc-section,--image-base=0x6f0000000000 -o $O tools/windows/window.cpp src/os_windows.cpp -lwinpthread -lgdi32 -luser32 || exit 1
export IOSRUN_SYSTEM=$S IOSRUN_DEVICE=$D IOSRUN_LOG=$D/run.log IOSRUN_MEMORY=${MEM:-$(awk '/MemTotal/{print int($2/1048576*3/4)}' /proc/meminfo)} MSYS2_ARG_CONV_EXCL='*' MSYS2_ENV_CONV_EXCL='*'; rm -f "$D/data/var/run/syslog"; : > "$D/run.log"
[ -e "$D/awake" ] || bash tools/windows/ask.sh awake > /dev/null 2>&1 &                       # the first time: auto-lock off
exec $O "${1:-0}" ${2:+"$2"} < /dev/null
