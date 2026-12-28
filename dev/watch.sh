#!/bin/bash
# watch.sh SECONDS: photographs a running boot once it draws more than the logo, into build/row.png, and sums up its health
cd ~/ios-native; S=$(date +%s); rm -f build/n*.p?m build/n*.png build/row.png; k=0; el() { echo $(( $(date +%s) - S )); }; sleep 6
while [ $(el) -lt $1 ]; do sleep 2; [ $(pgrep -fc '^iosrun ') = 0 ] && { echo "the boot ended at $(el) s"; break; }; f=$(grep -ac 'iosrun: frame' devices/duo/run.log); [ $f -gt 8 ] || continue; k=$((k+1)); [ $k = 1 ] && echo "past the logo at $(el) s"; timeout -s KILL 4 build/view build/n$k.ppm >/dev/null 2>&1; [ $k -ge 12 ] && break; done
for f in build/n*.ppm; do [ -s $f ] && magick $f -resize 18% ${f%.ppm}.png; done; ls build/n*.png >/dev/null 2>&1 && magick $(ls build/n*.png | sort -V) +append build/row.png; rm -f build/n*.ppm build/n*.png
echo "frames $(grep -ac 'iosrun: frame' devices/duo/run.log), programs $(pgrep -fc '^iosrun ')"; D=devices/duo/data/var/log/com.apple.xpc.launchd/launchd.log; echo "not yet quiesced $(grep -ac 'not yet quiesced' $D), service inactive $(grep -ac 'service inactive' $D)"
grep -aoE 'signal [0-9]+, address.*|reims-vgpu: fatal.*|has the guard.*' devices/duo/run.log | sort | uniq -c | head; grep -aE 'with signal 9$' devices/duo/run.log | cut -c1-120 | head -5; [ -f build/row.png ] || cp build/boot.png build/row.png
