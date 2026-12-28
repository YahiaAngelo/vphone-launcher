#!/usr/bin/env python3
"""show.py RECORDING [all]: a gpurec recording in words; without "all" the calls every program makes at the start are left out"""
import json,sys
w=lambda h:' '.join('%x'%int.from_bytes(bytes.fromhex(h[i:i+8]),'little') for i in range(0,len(h or ''),8)); a=len(sys.argv)>2
for l in open(sys.argv[1]):
    if not l.startswith('GPUREC {'): continue
    j=json.loads(l[7:])
    if j['k']=='step': print('--',j['s'][:200])
    elif j['k']=='call' and (a or j['sel'] not in(2,0,4,265,6,14,24,26,5,12)): print(hex(j['sel']),'in',j.get('in'),'|',w(j['sin'])[:900],'| wants',j['wants'],'out',j.get('out'),'|',w(j.get('sout'))[:260],'kr',j['kr'])
    elif j['k']=='trap' and (a or j['idx'] not in(257,260)) and 'kr' in j: print('trap',j['idx'],j['a'][:4],'kr',j['kr'])
    elif j['k']=='page' and j['name'].startswith('shmem'): print(j['why'],j['name'],j['words'][:1500])
