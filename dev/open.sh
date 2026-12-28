#!/bin/bash
# open.sh BUNDLE_ID [SECONDS]: unlock, open the app, and picture it (build/a.png); says what stopped it if it ended
cd ~/ios-native; S=build/shot; build/view touch .5 .995 .5 .3 200; sleep 3; N=$(wc -l < devices/duo/run.log); R=$(dev/rpc.sh apps.launch "{\"bundle_id\":\"$1\"}"); P=$(grep -oE '"pid":[0-9]+' <<< "$R" | cut -d: -f2); echo "$R" | head -c 300; sleep ${2:-8}
build/view $S.ppm; magick $S.ppm -resize 30% build/a.png; tail -n +$N devices/duo/run.log > build/open.log
grep -aE "process -?$P |^\{$P " build/open.log | cut -c1-300 | tail -${3:-15}
