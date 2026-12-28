#!/bin/bash
# relist.sh: makes the phone's app list anew (needed after a change to what lsd sees): takes the two files away, boots until lsd has written them, and ends that boot
cd ~/ios-native; export IOSRUN_DEVICE=${IOSRUN_DEVICE:-$PWD/devices/duo}; ./ios stop; sleep 1; C=$(echo "$IOSRUN_DEVICE"/data/var/mobile/Containers/Data/InternalDaemon/C7D0F94F*/Library/Caches); rm -f "${C:?}"/*LaunchServices-33554481-v2.csstore
(IOSRUN_SYSLOG=1 ./l.sh ${1:-40} > build/relist.out 2>&1 &); for i in $(seq ${1:-40}); do sleep 1; [ "$(ls "$C"/*-v2.csstore 2>/dev/null | wc -l)" = 2 ] && [ $i -gt 12 ] && find "$C" -name '*-v2.csstore' -mmin +0.1 | grep -q '/com.apple' && break; done
sleep 6; ./ios stop; echo "after $i s:"; ls -la "$C"/*-v2.csstore | awk '{print $5,$8}'
