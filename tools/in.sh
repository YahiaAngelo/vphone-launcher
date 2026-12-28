#!/bin/bash
# tools/in.sh NAME PROGRAM [ARGS]: runs a phone program inside the running boot, with the services and the user of the program NAME there
cd ~/ios-native; DEV=${IOSRUN_DEVICE:-$PWD/devices/duo}; P=$(for p in $(pgrep -f "^iosrun .*/$1\$"); do tr "\\0" "\\n" < /proc/$p/environ 2>/dev/null | grep -qxF "IOSRUN_DEVICE=$DEV" && { echo $p; break; }; done); [ -z "$P" ] && { echo "no $1 in a boot"; exit 1; }; N=$1; shift
S=$(tr '\0' '\n' < /proc/$P/environ | grep ^IOSRUN_JOIN=); W=$(tr '\0' '\n' < /proc/$P/environ | grep ^IOSRUN_NET=)
exec nsenter -t $P -U -n -p --preserve-credentials env "$S" "$W" IOSRUN_AS=$N timeout -s KILL ${T:-20} build/iosrun "$@"
