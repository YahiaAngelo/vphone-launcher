#!/usr/bin/env python3
"""waits.py: from a traced run.log, which services left requests unanswered, and what each of those is doing itself."""
import re,os,collections
d=open(os.path.expanduser('~/ios-native/devices/duo/run.log'),errors='replace')
last={}; pend={}; prog={}; lastl={}; order=[]
for l in d:
    m=re.match(r'  \[(\d+)\] asks launchd: (.*)',l)
    if m:
        w=[x for x in m[2].split() if '.' in x and not x.startswith('/')]
        if w: last[m[1]]=w[0]
        continue
    m=re.match(r'  \[(\d+)\] message (\d+) to (\S+) \(kind 0 of (\d+)\), reply (\S+),',l)
    if m and m[2]=='1073741824' and m[5]!='0': pend[m[1],m[5]]=last.get(m[1],'?'); continue
    m=re.match(r'  \[(\d+)\] received message (\d+) on (\S+) from',l)
    if m: pend.pop((m[1],m[3]),None); continue
    m=re.match(r'\[(\d+)\] is (\S+)',l)
    if m: prog[m[1]]=m[2].split('/')[-1]
who=collections.defaultdict(list)
for (p,_),s in pend.items(): who[s].append(prog.get(p,p))
print(len(pend),'requests unanswered')
for s,w in sorted(who.items(),key=lambda x:-len(x[1]))[:30]: print(len(w),s,'<-',' '.join(w)[:150])
