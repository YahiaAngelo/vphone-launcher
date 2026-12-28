#!/bin/bash
# sum.sh: which services ran, and what stopped the ones that did not
cd ~/ios-native; echo "spawned $(grep -ac 'spawn ' devices/duo/run.log), stops:"; grep -aoE 'iosrun: exception 8 at 0x[0-9a-f]+' devices/duo/run.log | sort | uniq -c | sort -rn | head -${1:-12} | while read n _ _ _ _ a; do echo "$n x $a: $(python3 -I dev/why.py $a 2>&1 | tail -4 | tr '\n' '|' | cut -c1-260)"; done
grep -aE 'iosrun: ' devices/duo/run.log | grep -av 'exception 8\|host pc' | sed 's/lr 0x.*//;s/0x[0-9a-f]\{5,\}/X/g;s/([0-9a-f ]*)//' | cut -c1-170 | sort | uniq -c | sort -rn | head -${1:-12}
grep -aE 'exited due to|terminated by' devices/duo/data/var/log/com.apple.xpc.launchd/launchd.log | grep -aoE 'exited due to .*' | cut -c1-110 | sort | uniq -c | sort -rn | head -12
