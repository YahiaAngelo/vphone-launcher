#!/bin/sh
# run with a trace: t.sh SECONDS PROGRAM ARGS -> scratch log, tail with names
L=/tmp/claude-1000/s/188331765216/scratchpad/t.log; S=$1; shift
IOSRUN_TRACE=1 timeout $S ~/ios-native/build/iosrun "$@" > $L 2>&1; echo "exit $?"
sed -n '/bsd 366/,$p' $L | cut -c1-230 | grep -v 'mach 14\|bsd 116' | tail -${N:-70} | python3 -I ~/ios-native/dscsym.py -
