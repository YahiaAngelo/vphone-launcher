#!/bin/bash
# boot.sh SECONDS [NAME]: build, boot, photograph the screen, sum up; NAME: also where that program's threads are. T=1 traces, N=lines
cd ~/ios-native; E=$(ninja -C build 2>&1 | grep -E 'error:|undefined|FAILED' | head -5); [ -n "$E" ] && { echo "$E"; exit 1; }; S=${1:-34}
[ "${T:-0}" = 1 ] && export IOSRUN_TRACE=1; rm -f build/boot.ppm build/where.txt; IOSRUN_SYSLOG=1 ./l.sh $S >build/go.out 2>&1 & L=$!
for i in $(seq $((S - 8))); do sleep 1; [ $i = 9 ] && [ $(pgrep -fc "^iosrun ") -lt 20 ] && { echo "only $(pgrep -fc "^iosrun ") programs after 9 s"; pkill -KILL -P $(pgrep -P $L | head -1) 2>/dev/null; break; }; ! kill -0 $L 2>/dev/null && { echo "launchd ended after $i s"; break; }; done
for n in SpringBoard backboardd runningboardd lsd configd logd CommCenter; do printf "$n $(pgrep -fc "^iosrun .*/$n\$"), "; done; echo "all $(pgrep -fc '^iosrun ')"
pgrep -af '^iosrun .*(appex|\.app)/' | cut -d' ' -f3- | sed 's/.*\///' | sort | uniq -c | tr '\n' ';'; echo
timeout -s KILL 4 build/view build/boot.ppm 2>&1 | tail -1; [ -f build/boot.ppm ] && magick build/boot.ppm -format 'picture mean %[fx:mean]\n' -write info: -resize 33% build/boot.png
for n in ${2//,/ }; do P=$(pgrep -f "^iosrun .*/$n\$" | head -1); [ -n "$P" ] && { a=$(wc -l < devices/duo/run.log); kill -43 $P; sleep 1.5; tail -n +$((a + 1)) devices/duo/run.log > build/where.$n; cp build/where.$n build/where.txt; }; done   # NAME: one or several, with commas
wait $L; cat build/go.out
grep -aE '^\[?[0-9]*\]? ?iosrun:' devices/duo/run.log | grep -v 'host pc' | sed 's/lr 0x[0-9a-f]*//;s/([0-9a-f ]*)//' | cut -c1-150 | sort | uniq -c | sort -rn | head -${N:-30}
grep -a ' says: ' devices/duo/run.log | cut -c1-300 | sort -u
grep -a '^{' devices/duo/run.log | grep -vE 'objc\[|uarpd|EarlyBoot|dirs_cleaner|tzinit' | cut -c1-240 | grep -iE 'error|fail|fatal|terminat|unable|assert' | awk '!s[$0]++' | head -${N:-30}
