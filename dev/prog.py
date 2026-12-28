#!/usr/bin/env python3
"""prog.py PROGRAM ADDR [N]: disassemble a phone program (path on its system disk), with its strings, stubs and the functions they call named."""
import sys,os,re,struct,capstone,bisect
f=os.path.expanduser('~/ios-native/mnt/sys/root')+sys.argv[1]; d=open(f,'rb').read(); md=capstone.Cs(capstone.CS_ARCH_ARM64,0); md.skipdata=True
n=struct.unpack('<I',d[16:20])[0]; k=32; S=[]; X=[]; sy=dy=None
for _ in range(n):
    c,z=struct.unpack('<II',d[k:k+8])
    if c==0x19:
        va,vs,fo,fs=struct.unpack('<4Q',d[k+24:k+56]); S.append((va,vs,fo)); ns=struct.unpack('<I',d[k+64:k+68])[0]
        for i in range(ns):
            q=k+72+i*80; X.append((d[q:q+16].split(b'\0')[0].decode(),*struct.unpack('<QQI',d[q+32:q+52]),*struct.unpack('<II',d[q+68:q+76]),struct.unpack('<I',d[q+64:q+68])[0]))
    if c==2: sy=struct.unpack('<4I',d[k+8:k+24])
    if c==0xb: dy=struct.unpack('<18I',d[k+8:k+80])
    if c==0x80000034: ch=struct.unpack('<II',d[k+8:k+16])
    k+=z
def off(a):
    for va,vs,fo in S:
        if va<=a<va+vs: return a-va+fo
def symn(i): o=sy[0]+i*16; x=struct.unpack('<I',d[o:o+4])[0]+sy[2]; return d[x:x+200].split(b'\0')[0].decode()
stub={}
for nm,va,sz,fo,r1,r2,fl in X:
    if nm.startswith('__auth_stubs') or nm=='__stubs':
        for i in range(sz//r2): 
            j=struct.unpack('<I',d[dy[12]+4*(r1+i):dy[12]+4*(r1+i)+4])[0]; stub[va+i*r2]=symn(j) if j<sy[1] else '?'
R={}
a=int(sys.argv[2],16); N=int(sys.argv[3]) if len(sys.argv)>3 else 60; o=off(a)
for i in md.disasm(d[o:o+N*4],a):
    x=i.op_str; t=''; m=re.match(r'(x\d+), #(0x\w+)$',x)
    if i.mnemonic=='adrp' and m: R[m[1]]=int(m[2],16)
    m=re.match(r'(x\d+), (x\d+), #(0x\w+)$',x)
    if i.mnemonic=='add' and m and m[2] in R:
        q=off(R[m[2]]+int(m[3],16)); s=d[q:q+160].split(b'\0')[0] if q else b''
        if len(s)>2 and all(32<=c<127 for c in s): t='   "'+s.decode()+'"'
    m=re.search(r'#(0x\w+)$',x)
    if i.mnemonic in('bl','b') and m and int(m[1],16) in stub: t='   ; '+stub[int(m[1],16)]
    print(f'{i.address:x}  {i.mnemonic:7}{x}{t}')
