#!/usr/bin/env python3
"""Name the functions behind shared cache addresses: dscsym.py ADDR... (or - to rewrite the addresses in stdin).
Uses the exported symbols of the image that holds the address (read from the cache files of the iOS version in the folder IOSRUN_SYSTEM, or root)."""
import bisect,glob,os,re,struct,sys
D=(os.environ.get('IOSRUN_SYSTEM') or os.path.dirname(os.path.abspath(__file__))+'/root')+'/dsc/'; M=[]
main=D+'dyld_shared_cache_arm64e_x1'; main=main if os.path.exists(main) else main[:-3]
for p in sorted(glob.glob(main+'*')):
    if 'rebased' in p or 'symbols' in p: continue
    f=open(p,'rb'); h=f.read(0x200); o,n=struct.unpack('<II',h[0x10:0x18]); f.seek(o)
    for _ in range(n):
        a,s,fo,_,_=struct.unpack('<QQQII',f.read(32)); M.append((a,s,fo,f))
M.sort(key=lambda m:m[0]); A=[m[0] for m in M]
def rd(a,n):
    i=bisect.bisect_right(A,a)-1; b,s,fo,f=M[i]
    f.seek(fo+a-b); return f.read(n)
def cstr(a): return rd(a,300).split(b'\0')[0].decode(errors='replace')
f=open(main,'rb'); h=f.read(0x200); to,tn=struct.unpack('<QQ',h[0x88:0x98]); io,ic=struct.unpack('<II',h[0x1c0:0x1c8])
f.seek(io); I=[]
for _ in range(ic):
    a,_,_,po,_=struct.unpack('<QQQII',f.read(32)); I.append((a,po))
f.seek(0); H=f.read(0xbc000); T=[]
def segs(a):
    n,sz=struct.unpack('<II',rd(a,24)[16:24]); d=rd(a+32,sz); k=0; r=[]; st=None
    for _ in range(n):
        c,cs=struct.unpack('<II',d[k:k+8])
        if c==0x19: r.append((d[k+8:k+24].split(b'\0')[0].decode(),*struct.unpack('<QQQQ',d[k+24:k+56])))
        if c==2: st=struct.unpack('<IIII',d[k+8:k+24])
        k+=cs
    return r,st
for a,po in I:
    s,_=segs(a)
    for n,va,sz,_,_ in s:
        if n.startswith('__TEXT'): T.append((va,va+sz,a,H[po:po+300].split(b'\0')[0].decode()))
T.sort(); C={}
def syms(a):
    if a in C: return C[a]
    s,st=segs(a); so,n,stro,strs=st; le=[x for x in s if x[0]=='__LINKEDIT'][0]; b=le[1]-le[3]
    nl=rd(b+so,n*16); S=[]; strs_=rd(b+stro,strs)
    for i in range(n):
        x,t,_,_,v=struct.unpack('<IBBHQ',nl[i*16:i*16+16])
        if t&0xe==0xe and v: S.append((v,strs_[x:strs_.find(b'\0',x)].decode(errors='replace')))
    S.sort(); C[a]=S; return S
def name(a):
    i=bisect.bisect_right(T,(a,1<<63))-1
    if i<0 or a>=T[i][1]: return None
    im=T[i][3].split('/')[-1]; S=syms(T[i][2]); j=bisect.bisect_right(S,(a,'\xff'))-1
    return f'{im}`{S[j][1]}+{a-S[j][0]:#x}' if j>=0 else im
if __name__=='__main__':
    if sys.argv[1:]==['-']:
        for l in (sys.stdin.reconfigure(errors="replace") or sys.stdin): sys.stdout.write(re.sub(r'(#\d+|lr|pc) 0x([0-9a-f]+)',lambda m:m[0]+' '+(name(int(m[2],16)) or '') if 0x180000000<=int(m[2],16)<0x300000000 else m[0],l))
    else:
        for x in sys.argv[1:]: print(x,name(int(x,16)))
