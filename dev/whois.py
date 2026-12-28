#!/usr/bin/env python3
"""whois.py NAME [FROM [COUNT]]: a traced process's lines in run.log, all its threads, from a line number (default: the last 60)."""
import re,sys
L=open('devices/duo/run.log','rb').read().decode('utf8','replace').split('\n'); n=sys.argv[1]; P=[m[1] for l in L if (m:=re.match(r'\[(\d+)\] is .*/%s$'%re.escape(n),l))]
if n.isdigit(): P=[n]
for p in P[:3]:
    T={p}|{m[1] for l in L if (m:=re.match(r'\[(\d+)\] thread of %s$'%p,l))}; pat=re.compile(r' *\[(%s)\]|\{%s '%('|'.join(T),p)); m=[i for i,l in enumerate(L) if pat.match(l)]
    a=int(sys.argv[2]) if len(sys.argv)>2 else 0; k=int(sys.argv[3]) if len(sys.argv)>3 else 60; s=[i for i in m if i>=a][:k] if a else m[-k:]
    print('== pid',p,'threads',len(T),'lines',len(m)); [print(i,L[i][:180]) for i in s]
