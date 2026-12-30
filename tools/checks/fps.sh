#!/bin/bash
# fps.sh [DEVICE]: frames per second while Settings scrolls for 7 s, and where a frame's time goes. Needs a boot with IOSRUN_FPS=1.
R=$(cd "$(dirname "$(realpath "$0")")/../.." && pwd); H=${VPHONE_LAUNCHER_DATA:-$R}; cd "$R" || exit 1; D=${1:-duo}; export IOSRUN_DEVICE=$H/devices/$D; ./ios -d $D open com.apple.Preferences > /dev/null; sleep 4; build/view build/fps.ppm > /dev/null; m=$(wc -l < "$IOSRUN_DEVICE/run.log"); S=$(date +%s%N)
for i in 1 2; do build/view touch .5 .85 .5 .3 1500; sleep .3; build/view touch .5 .3 .5 .85 1500; sleep .3; done
T=$(( ($(date +%s%N) - S) / 1000000 )); tail -n +$((m + 1)) "$IOSRUN_DEVICE/run.log" | grep -a 'fps:' > build/fps.txt
python3 -I - $T <<'P'
import re,sys
v=[tuple(map(float,re.findall(r'([\d.]+) ms since the last, fetch ([\d.]+), compose ([\d.]+)',l)[0])) for l in open('build/fps.txt',errors='replace')]
T=int(sys.argv[1])/1000; g=sorted(x[0] for x in v); q=lambda p: g[int(len(g)*p)]; mid=lambda i: sorted(x[i] for x in v)[len(v)//2]
m=[x for x in g if x<30]; print(f'in motion {1000*len(m)/sum(m):.0f} frames a second, {100*sum(x<9.5 for x in m)/len(m):.0f}% on time for 120; with the pauses {len(v)/T:.1f} ({len(v)} in {T:.1f} s); between two: middle {q(.5):.1f} ms, slow tenth {q(.9):.1f} ms, slowest {g[-1]:.0f} ms; of that fetch {mid(1):.1f}, compose {mid(2):.1f}')
P
