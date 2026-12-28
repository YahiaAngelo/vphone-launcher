#!/usr/bin/env python3
"""xref.py IMAGE TEXT...: where a shared cache library's code uses strings that contain TEXT (directly or through a CFString)."""
import sys,os,re,struct
sys.path.insert(0,os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import dscsym as d, drv
import numpy as np
im=sys.argv[1]; pats=[x.encode() for x in sys.argv[2:]]
for a,p in drv.images(im):
    want={}
    for n,va,sz,_,_ in d.segs(a)[0]:
        if n.startswith('__TEXT') :
            b=d.rd(va,sz)
            for q in pats:
                for m in re.finditer(re.escape(q),b):
                    s=b.rfind(b'\0',0,m.start())+1; want[va+s]=b[s:b.find(b'\0',s)].decode(errors='replace')
    # CFStrings: 32 bytes {isa, flags, text, length}; pointers in the cache are packed, low 34 bits are the offset from its start
    cf={}
    for n,va,sz,_,_ in d.segs(a)[0]:
        if n.startswith(('__DATA','__AUTH')):
            b=np.frombuffer(d.rd(va,sz&~7),'<u8')
            for s,t in list(want.items()):
                for i in np.nonzero((b&0x3ffffffff)==s-0x180000000)[0]: cf[va+int(i)*8-16]='@'+t
    want.update(cf); lo,sz=drv.text(a); w=np.frombuffer(d.rd(lo,sz&~3),'<u4').astype(np.int64)
    pc=lo+np.arange(len(w))*4; ad=(w&0x9f000000)==0x90000000; imm=(((w>>5)&0x7ffff)<<2)|((w>>29)&3); imm=np.where(imm&0x100000,imm-0x200000,imm); page=(pc&~0xfff)+(imm<<12)
    for k in range(1,6):
        n=np.roll(w,-k); ok=ad&((n&0xffc00000)==0x91000000)&(((n>>5)&31)==(w&31)); t=page+((n>>10)&0xfff)
        for i in np.nonzero(ok&np.isin(t,np.array(list(want) or [0])))[0]: print(hex(int(pc[i])),want[int(t[i])][:120])
