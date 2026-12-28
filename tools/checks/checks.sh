#!/bin/bash
# all test programs at once, without a boot
cd ~/ios-native; ulimit -c 0; D=~/ios-native/build/checks; mkdir -p $D
r(){ timeout -s KILL ${2:-40} build/iosrun /var/$1 $3 > $D/c-$1.txt 2>$D/c-$1.err; echo "$1 exit $?: $(tail -1 $D/c-$1.txt | cut -c1-110)"; }
r iodump & r modeprobe & r keyprobe & r dispprobe & r rwtest & r semprobe & r memprobe & r metalprobe 50 many & wait
grep recycled $D/c-metalprobe.txt; O=$(grep -c "^E" root/devices.txt); echo "device list: $(grep -c "^E" $D/c-iodump.txt) of $O entries answered"
