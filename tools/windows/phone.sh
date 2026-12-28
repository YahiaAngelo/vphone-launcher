#!/bin/bash
# tools/windows/phone.sh SECONDS: starts a whole phone (/sbin/launchd) for a while, in Git Bash, with the complete system in systems/full (never in git) and its disk in systems/full/phone. The log is run.log there. It may use MEM gigabytes (three quarters of the RAM).
cd "$(dirname "$0")/../.."; S=$(pwd)/systems/full; D=$S/${PHONE:-phone}; export IOSRUN_SYSTEM=$S IOSRUN_DEVICE=$D IOSRUN_LOG=$D/run.log IOSRUN_MEMORY=${MEM:-$(awk '/MemTotal/{print int($2/1048576*3/4)}' /proc/meminfo)} MSYS2_ARG_CONV_EXCL='*' MSYS2_ENV_CONV_EXCL='*'
rm -f "$D/data/var/run/syslog"; : > "$D/run.log"; timeout -s KILL "$1" build/win/iosrun.exe /sbin/launchd < /dev/null; echo "ended $?"; wc -l "$D/run.log"
