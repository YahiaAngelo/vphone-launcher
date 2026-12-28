#!/usr/bin/env python3
"""drv.py IMAGE: every IOConnect... call in a shared cache library, with the constants set before it. drv.py -d ADDR|SYMBOL [N]: disassemble."""
import sys,struct,os,re,bisect
sys.path.insert(0,os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import dscsym as d
import capstone
md=capstone.Cs(capstone.CS_ARCH_ARM64,capstone.CS_MODE_ARM); md.skipdata=True
def images(n): return [(a,d.H[po:po+300].split(b'\0')[0].decode()) for a,po in d.I if d.H[po:po+300].split(b'\0')[0].decode().split('/')[-1]==n]
def follow(t):
    for _ in range(4):
        w=struct.unpack('<4I',d.rd(t,16))
        if w[0]&0x9f000000==0x90000000 and w[1]&0xffc00000==0x91000000 and w[2]&0xfffffc00 in(0xd61f0000,0xd61f0800):
            im=((w[0]>>5)&0x7ffff)<<2|((w[0]>>29)&3); im-=(im&0x100000)<<1; t=(t&~0xfff)+(im<<12)+((w[1]>>10)&0xfff); continue
        if w[0]&0xfc000000==0x14000000: o=w[0]&0x3ffffff; o-=(o&0x2000000)<<1; t+=o*4; continue
        break
    return t
def sel(t):
    # an Objective-C call stub: the method name it sends
    w=struct.unpack('<2I',d.rd(t,8))
    if w[0]&0x9f00001f!=0x90000001: return
    im=((w[0]>>5)&0x7ffff)<<2|((w[0]>>29)&3); im-=(im&0x100000)<<1; a=(t&~0xfff)+(im<<12)
    if w[1]&0xffc003ff==0x91000021: a+=(w[1]>>10)&0xfff
    elif w[1]&0xffc003ff==0xf9400021: a=(struct.unpack('<Q',d.rd(a+((w[1]>>10)&0xfff)*8,8))[0]&0x3ffffffff)+0x180000000
    else: return
    try: return '['+d.rd(a,120).split(b'\0')[0].decode()+']'
    except Exception: return
def methods(a):
    # {code address: method name} of an image, from its relative method lists
    r={}
    h=d.rd(a,0x8000); i=h.find(b'__objc_methlist\0')
    if i<0: return r
    va,sz=struct.unpack('<QQ',h[i+32:i+48]); b=d.rd(va,sz); k=0; B=0x180000000
    base=selbase()
    while k+8<=sz:
        e,n=struct.unpack('<II',b[k:k+8])
        if (e&0xfffc)!=12 or not e&0x80000000 or n>20000: k+=4; continue
        for j in range(n):
            o=k+8+j*12
            if o+12>sz: break
            q,t,f=struct.unpack('<iii',b[o:o+12]); 
            try: r[va+o+8+f]=(d.rd(base+q,120) if e&0x40000000 else d.rd((struct.unpack('<Q',d.rd(va+o+q,8))[0]&0x3ffffffff)+B,120)).split(b'\0')[0].decode()
            except Exception: pass
        k+=8+n*12
    return r
def selbase():
    o=struct.unpack('<Q',d.rd(0x180000000+0x1d0,8))[0]; return 0x180000000+struct.unpack('<Q',d.rd(0x180000000+o+0x30,8))[0]
N={}
def nm(a):
    if a not in N: N[a]=sel(a) or d.name(follow(a)) or hex(a)
    return N[a]
def text(a):
    s=[x for x in d.segs(a)[0] if x[0]=='__TEXT'][0]; h=d.rd(a,0x4000); i=h.find(b'__text\0'); lo,sz=struct.unpack('<QQ',h[i+32:i+48]); return lo,sz
def find(sym,im=None):
    for a,po in d.I:
        if im and not d.H[po:po+300].split(b'\0')[0].decode().endswith('/'+im): continue
        for v,s in d.syms(a):
            if s=='_'+sym: return v
def dis(a,n):
    for i in md.disasm(d.rd(a,n*4),a):
        x=i.op_str; m=re.match(r'#0x([0-9a-f]+)$',x)
        if i.mnemonic in('bl','b') and m: x+='  ; '+nm(int(m[1],16))
        yield i,x
if __name__=='__main__':
    if sys.argv[1]=='-m':                                          # -m IMAGE [TEXT]: its Objective-C methods, by address
        for a,p in images(sys.argv[2]):
            for x,n in sorted(methods(a).items()):
                if len(sys.argv)<4 or sys.argv[3] in n: print(f'{x:x} {n}')
    elif sys.argv[1]=='-c':                                        # -c IMAGE TEXT: calls that send a method whose name contains TEXT
        for a,p in images(sys.argv[2]):
            lo,sz=text(a); m=sorted(methods(a).items())
            for i,x in enumerate(struct.unpack(f'<{sz//4}I',d.rd(lo,sz&~3))):
                if x>>26 in(0x25,5):
                    o=x&0x3ffffff; o-=(o&0x2000000)<<1; t=lo+i*4+o*4
                    if lo<=t<lo+sz: continue
                    try: y=nm(t)
                    except Exception: continue
                    if y.startswith('[') and sys.argv[3] in y:
                        j=bisect.bisect_right(m,(lo+i*4,'~'))-1; print(f'{lo+i*4:x} {y} in {m[j][1] if j>=0 else ""}+{lo+i*4-m[j][0]:#x}')
    elif sys.argv[1]=='-d':
        t=sys.argv[2]; a=int(t,16) if t.startswith('0x') else find(*t.split('@')); 
        for i,x in dis(a,int(sys.argv[3]) if len(sys.argv)>3 else 60): print(f'{i.address:x}  {i.mnemonic:8}{x}')
    else:
        for a,p in images(sys.argv[1]):
            lo,sz=text(a); w=struct.unpack(f'<{sz//4}I',d.rd(lo,sz)); S=[s for s in d.syms(a)]; print('#',p,hex(lo),sz)
            for i,x in enumerate(w):
                if x&0xfc000000!=0x94000000 and x&0xfc000000!=0x14000000: continue
                o=x&0x3ffffff; o-=(o&0x2000000)<<1; t=lo+i*4+o*4
                if lo<=t<lo+sz: continue
                n=nm(t)
                if 'IOConnect' not in n and 'IOServiceOpen' not in n: continue
                r={}
                for k in md.disasm(d.rd(lo+max(0,i-28)*4,28*4),0):
                    if k.mnemonic in('bl','ret','blr','blraa'): r={}
                    m=re.match(r'([wx]\d+), (.*)',k.op_str)
                    if m and k.mnemonic in('mov','movz','add','movk','adrp','orr'): r['x'+m[1][1:]]=m[2] if k.mnemonic!='movk' else r.get('x'+m[1][1:],'')+'|'+m[2]
                j=bisect.bisect_right(S,(lo+i*4,'\xff'))-1; f=S[j]; print(f'{lo+i*4:x} {f[1]}+{lo+i*4-f[0]:#x}  {n.split("`")[1]}  '+' '.join(f'{k}={v}' for k,v in sorted(r.items(),key=lambda z:int(z[0][1:]) if z[0][1:].isdigit() else 99) if int(k[1:] if k[1:].isdigit() else 99)<8))
