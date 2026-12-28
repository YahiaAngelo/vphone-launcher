#!/bin/bash
# iotest.sh: the native device registry against the real phone's (build/ioreg)
cd ~/ios-native; R=build/ioreg; ( time timeout 50 build/iosrun /var/iodump > $R/mine.txt 2>$R/mine.err ) 2>&1 | grep real; head -5 $R/mine.err
echo "every fact: $(wc -l < $R/reg.txt) real, $(wc -l < $R/mine.txt) ours, differing $(diff $R/reg.txt $R/mine.txt | grep -c '^[<>]')"; diff $R/reg.txt $R/mine.txt | head -${1:-6} | cut -c1-200
f() { sed 's/, busy [^>]*>/>/;s/retain [0-9]*//' $1 | grep -v IOKitDiagnostics; }
for p in IOService IODeviceTree IOPower; do timeout 30 build/iosrun /usr/sbin/ioreg -p $p -l -w0 > $R/$p.mine 2>/dev/null; echo "Apple's ioreg, $p: lines $(f $R/$p.txt | wc -l) real, $(f $R/$p.mine | wc -l) ours, differing $(diff <(f $R/$p.txt) <(f $R/$p.mine) | grep -c '^[<>]')"; done
