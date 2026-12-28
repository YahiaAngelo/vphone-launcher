#!/bin/bash
# rawboot.sh FRAMES [SECONDS]: build, boot, record raw frames into build/raw, end the boot once that many frames were shown
cd ~/ios-native; E=$(ninja -C build 2>&1 | grep -E 'error:|undefined'); [ -n "$E" ] && { echo "$E" | cut -c1-250; exit 1; }; rm -rf build/raw; mkdir build/raw; export IOSRUN_RAW=$PWD/build/raw IOSRUN_FRAMES=1 IOSRUN_GPULOG=${IOSRUN_GPULOG:-warn} IOSRUN_SYSLOG=1
S=$(date +%s); ./l.sh ${2:-110} > build/go.out 2>&1 & L=$!; while kill -0 $L 2>/dev/null; do sleep 1; [ $(grep -ac 'iosrun: frame' devices/duo/run.log) -ge $1 ] && { [ -n "$AT" ] && bash -c "$AT"; P=$(pgrep -P $L | head -1); pkill -KILL -P $P; break; }; done; wait $L; echo "$(( $(date +%s) - S )) s, $(grep -ac 'iosrun: frame' devices/duo/run.log) frames, $(ls build/raw | wc -l) recorded"
