#!/bin/bash
# Real iPhone programs on Windows: tools/windows/programs.sh [PROGRAM args...], in Git Bash. They need a part of a system in systems/mini (sys, dsc, devices.txt, data/var, data/tmp; see docs/WINDOWS.md), which is never in git.
# Without a program: 19 of them, compared (but for numbers) with what the Linux build in WSL says (tools/windows/linuxcheck.sh makes it, with the same files in ~/ios-native-check/mini). Development only.
cd "$(dirname "$0")/../.."; R=$(pwd); M=$R/systems/mini; export IOSRUN_SYSTEM=$M IOSRUN_DATA=$M/data IOSRUN_DEVICE=$M MSYS2_ARG_CONV_EXCL='*' MSYS2_ENV_CONV_EXCL='*'
[ $# = 0 ] || exec build/win/iosrun.exe "$@"
P="/bin/df /bin/ps /sbin/ifconfig /sbin/mount_nfs /sbin/route"; for p in brctl csfdiagnose footprint hidutil hpmdiagnose kbdebug lsdiagnose ltop nfsstat taskinfo truncate umtool vm_stat zprint; do P="$P /usr/bin/$p"; done
O=build/programs; mkdir -p $O; rm -f $O/*.win $O/*.lin
for p in $P; do b=$O/$(basename $p); (timeout 20 build/win/iosrun.exe $p > $b.win 2>&1 < /dev/null; echo "exit $?" >> $b.win) & done
wsl.exe -- bash -s 2> /dev/null <<E2 | tar xf - -C $O
cd ~/ios-native-check; export IOSRUN_SYSTEM=\$PWD/mini IOSRUN_DATA=\$PWD/mini/data IOSRUN_DEVICE=\$PWD/mini; T=\$(mktemp -d)
for p in $P; do b=\$T/\$(basename \$p); (timeout 20 now/build/iosrun \$p > \$b.lin 2>&1 < /dev/null; echo "exit \$?" >> \$b.lin) & done; wait; cd \$T; tar cf - *.lin; rm -r \$T
E2
wait; n=0; same=0; clean() { sed -E 's/\r//; s/\b(0x)?[0-9a-f]*[0-9][0-9a-f]*\b/N/g; s/ +/ /g' "$1"; }
for p in $P; do b=$O/$(basename $p); n=$((n + 1)); if [ -s $b.lin ] && [ "$(clean $b.win)" = "$(clean $b.lin)" ]; then same=$((same + 1)); else echo "differs: $p: $(tail -1 $b.win) on Windows, $(tail -1 $b.lin) on Linux"; diff <(clean $b.win) <(clean $b.lin) | head -5; fi; done; echo "$same of $n say the same as on Linux and end alike ($(cat $O/*.win | grep -c '^exit 0') with 0)"
