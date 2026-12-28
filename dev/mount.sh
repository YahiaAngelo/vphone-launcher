#!/bin/sh
# mount.sh: the phone's system disk, read-only, at mnt/sys
cd ~/ios-native; fusermount3 -u mnt/sys 2>/dev/null; ~/vphone-linux/.build/apfs-fuse/build/apfsfuse -v ${1:-0} ~/vphone-ab-vms/sshtest/Disk.img $PWD/mnt/sys; ls mnt/sys/root | tr '\n' ' '
