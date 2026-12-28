#!/bin/bash
# tools/windows/ask.sh logs [NAMES] | ps | in NAME PROGRAM [ARGUMENTS] | autolock [SECONDS] (without a number: never) | awake: a look into the running phone of tools/windows/phone.sh or window.sh (tools/view). In Git Bash.
cd "$(dirname "$0")/../.."; O=build/win/view.exe; bash tools/windows/view.sh || exit 1
export IOSRUN_SYSTEM=$PWD/systems/full IOSRUN_DEVICE=$PWD/systems/full/${PHONE:-phone} IOSRUN_LOG=$PWD/systems/full/${PHONE:-phone}/run.log MSYS2_ARG_CONV_EXCL='*' MSYS2_ENV_CONV_EXCL='*'
# awake: a phone to try apps with does not lock by itself. Said once to each phone, as soon as it takes it (`ios` does the same on Linux)
if [ "$1" = awake ]; then [ ! -e "$IOSRUN_DEVICE/awake" ] || exit 0; for i in $(seq 90); do sleep 10; [ -e "$IOSRUN_DEVICE/boot" ] && bash tools/windows/ask.sh autolock > /dev/null 2>&1 && { : > "$IOSRUN_DEVICE/awake"; exit 0; }; done; exit 1; fi
[ "$1" = autolock ] || exec $O "$@"
N=autolock-$(date +%s%N); T=$IOSRUN_DEVICE/data/var/$N; cp tools/autolock/autolock "$T"; $O in SpringBoard "/var/$N" ${2:-2147483647}; R=$?; rm -f "$T"; exit $R
