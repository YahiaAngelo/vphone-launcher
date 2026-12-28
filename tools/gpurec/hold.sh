#!/bin/bash
# hold.sh JOB OUT PROGRAM...: record JOB in the first program that takes it, and freeze the phone while its objects are alive (ringdump.py)
cd ~/ios-native; J=$1 O=$2; shift 2; V=~/.cache/vphone/frida/venv; Q=$(pgrep -af qemu-system-aarch | grep -oE '/run/user/1000/vphone-[0-9]+.qmp' | head -1)
for P in "$@"; do rm -f $O.txt; (timeout 45 $V/bin/python tools/gpurec/rec.py 27142 $P $O.txt tools/gpurec/gpurec.js tools/gpurec/pages.js $J > $O.log 2>&1 &)
  for i in $(seq 1 90); do grep -qE 'GPUREC (held|failed)' $O.txt 2>/dev/null && break; grep -q Traceback $O.log && break; sleep .3; done
  if grep -q 'GPUREC held' $O.txt 2>/dev/null; then python3 -I tools/gpurec/ringdump.py $Q $O.ring 30200000 | tail -1; sleep 6; echo "recorded in $P, $(grep -c '"k":"call"' $O.txt) calls"; break; fi; echo "$P: $(grep -aE 'failed|Error' $O.txt $O.log 2>/dev/null | head -1 | cut -c1-300)"; done
