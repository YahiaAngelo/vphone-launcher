#!/bin/bash
# sbmain.sh [N]: the main thread (the one started by dyld) of the program photographed by boot.sh, and threads in calls that wait for others
cd ~/ios-native; timeout 50 python3 -I dscsym.py - < build/where.txt > build/where.sym; python3 -I - ${1:-40} <<'P'
import re,sys
for b in open(__import__('os').path.expanduser('~/ios-native/build/where.sym'),errors='replace').read().split('-- where: ')[1:]:
    f=re.findall(r'#\d+ pc (\S+) ?(\S*)',b); top=b.split('\n')[0]
    if any('UIApplicationMain' in y or 'NSApplicationMain' in y for x,y in f) or any(x.startswith('0x2ff0') for x,y in f): print('MAIN',top[:200]); print('\n'.join('   %s %s'%x for x in f[:int(sys.argv[1])]))
    elif any('with_reply_sync' in y or 'send_with_result_and_wait' in y for x,y in f): print('WAITS',b.split()[1],' < '.join(y.split('`')[0] for x,y in f[4:16]))
P
