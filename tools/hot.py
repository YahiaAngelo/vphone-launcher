#!/usr/bin/env python3
"""hot.py PERF.DATA [N]: which phone code the samples of `perf record` were in: by library, by function and by block (code of the shared translation image only)."""
import sys,os,struct,subprocess,bisect,collections
import numpy as np
os.chdir(os.path.expanduser('~/ios-native')); f=open('root/aot/system.a64','rb'); h=f.read(8+16+32+0)  # magic, uuid, build_id, code_size, n_blocks, prelude
_,code,n,pre=struct.unpack('<4Q',h[24:56]); K=None
size=os.path.getsize('root/aot/system.a64')
def table(at): f.seek(at); return np.frombuffer(f.read(n*24),dtype='<u8').reshape(-1,3)
for k in range(4,40):                                                                        # the header ends with one word per kind of relocation
    b=table(24+8*6+8*k+16); a=b[:,0]&0xffffffffff
    if ((a>=0x180000000)&(a<0x300000000)).mean()>.95 and (b[:,1]<code).all(): break
else: sys.exit('block table not found')
o=np.argsort(b[:,1]); b=b[o]; off=b[:,1]
base=0x7e0000200000+pre
ips=[int(x,16) for x in subprocess.run(['perf','script','-i',sys.argv[1],'-F','ip'],capture_output=True,text=True).stdout.split()]
B=collections.Counter(); tot=len(ips); hit=0
for ip in ips:
    r=ip-base
    if 0<=r<code:
        i=int(np.searchsorted(off,r,side='right'))-1; pc=int(b[i,0])&0xffffffffffff; pc=pc-(1<<48) if pc>>47 else pc; B[pc&0xffffffffff]+=1; hit+=1
print(f'{tot} samples, {hit} in the image')
pcs=list(B); t=subprocess.run(['python3','-I','dscsym.py',*map(hex,pcs)],capture_output=True,text=True).stdout.split('\n')
L=collections.Counter(); F=collections.Counter(); N={}
for p,l in zip(pcs,t):
    s=l.split(' ',1)[-1].strip(); N[p]=s; L[s.split('`')[0]]+=B[p]; F[s.rsplit('+0x',1)[0]+(' near %x'%(p&~0xfff) if 'redacted' in s else '')]+=B[p]
k=int(sys.argv[2]) if len(sys.argv)>2 else 15
for name,c in (('library',L),('function',F)):
    print('--',name); [print(f'{100*v/tot:6.1f}% {x}') for x,v in c.most_common(k)]
print('-- block'); [print(f'{100*v/tot:6.1f}% {p:#x} {N[p]}') for p,v in B.most_common(k)]
