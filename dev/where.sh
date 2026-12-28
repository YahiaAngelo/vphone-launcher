#!/bin/sh
# where.sh NAME...: ask running phone programs for all their threads' stacks (named); the threads' reports go through the phone's run.log
cd ~/ios-native; L=${IOSRUN_DEVICE:-devices/duo}/run.log; for n; do for p in $(pgrep -f "^iosrun .*/$n\$"); do a=$(wc -l < "$L"); kill -43 $p; sleep 0.5; echo "== $n"; tail -n +$((a + 1)) "$L" | grep -A28 -e '-- where' | grep -v '^   x' | python3 -I dscsym.py - ; done; done
