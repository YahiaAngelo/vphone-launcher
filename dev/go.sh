#!/bin/bash
# go.sh SECONDS: build, start launchd traced, and sum up what stopped or was missing
cd ~/ios-native; dev/b.sh; IOSRUN_TRACE=${T:-1} ./l.sh ${1:-8}
grep -aE 'not handled|unknown|gave up|abort|iosrun:|never fires' devices/duo/run.log | sed 's/lr 0x[0-9a-f]*//;s/^\[[0-9]*\] //' | cut -c1-190 | sort | uniq -c | sort -rn | head -${N:-40}
for a in $(grep -aoE 'exception 8 at 0x[0-9a-f]+' devices/duo/run.log | awk '{print $4}' | sort -u | head -3); do echo "stop at $a:"; python3 -I dev/why.py $a 2>&1 | tail -3; done
if grep -qa '^-- ' devices/duo/run.log; then grep -a -A22 -m1 '^-- ' devices/duo/run.log | grep -aoE '^-- .*|#[0-9]+ pc 0x[0-9a-f]+' | head -16 | python3 -I dscsym.py - ; grep -a -B${B:-12} -m1 '^-- ' devices/duo/run.log | cut -c1-200; fi
echo "--- console"; tail -${C:-12} devices/duo/data/console.log; : > devices/duo/data/console.log
