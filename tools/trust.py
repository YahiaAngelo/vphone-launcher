#!/usr/bin/env python3
"""trust.py ROOT OUT [APPS]: the phone's trust cache, made again from its system disk: the signature hash (first 20 bytes) of every program there, sorted.
The real one comes with the kernel's firmware and lists the same programs; 'is this hash in it' is AMFI call 95 (src/kern.cpp).
APPS: the folder of installed apps. Apple's removable ones (Safari, Maps) are signed without a certificate, which a phone allows only to programs in the list."""
import glob,hashlib,os,plistlib,struct,sys
from concurrent.futures import ProcessPoolExecutor
def slice_hashes(f,at):
    f.seek(at); h=f.read(32)
    if len(h)<32 or h[:4]!=b'\xcf\xfa\xed\xfe': return
    n,sz=struct.unpack('<II',h[16:24]); c=f.read(sz); k=0
    for _ in range(n):
        cmd,l=struct.unpack_from('<II',c,k)
        if cmd==0x1d:
            off,ln=struct.unpack_from('<II',c,k+8); f.seek(at+off); s=f.read(ln)
            if s[:4]!=b'\xfa\xde\x0c\xc0': return
            for i in range(struct.unpack_from('>I',s,8)[0]):
                ty,o=struct.unpack_from('>II',s,12+8*i)
                if ty==0 or 0x1000<=ty<0x1006:
                    b=s[o:o+struct.unpack_from('>I',s,o+4)[0]]; yield {1:hashlib.sha1,4:hashlib.sha384}.get(b[37],hashlib.sha256)(b).digest()[:20]
        k+=l
def folder(d):
    r=set()
    for p,_,fs in d:
        for n in fs:
            q=os.path.join(p,n)
            try:
                if os.path.islink(q) or getattr(os.lstat(q),'st_reparse_tag',0) or os.path.getsize(q)<4096: continue
                with open(q,'rb') as f:
                    m=f.read(8)
                    if m[:4]==b'\xcf\xfa\xed\xfe': r.update(slice_hashes(f,0))
                    elif m[:4]==b'\xca\xfe\xba\xbe':
                        t=f.read(20*min(struct.unpack('>I',m[4:])[0],8))
                        for i in range(len(t)//20): r.update(slice_hashes(f,struct.unpack_from('>I',t,20*i+8)[0]))
            except (OSError,struct.error,IndexError): print('unreadable',q,file=sys.stderr)
    return r
if __name__=='__main__':
    w=[(p,None,fs) for p,_,fs in os.walk(sys.argv[1]) if fs]; r=set()
    apps=sys.argv[3] if len(sys.argv)>3 else '/nowhere'   # one folder for each app, or (as Apple ships them) the apps themselves
    for a in glob.glob(apps+'/*/*.app/Info.plist')+glob.glob(apps+'/*.app/Info.plist'):
        if plistlib.load(open(a,'rb')).get('CFBundleIdentifier','').startswith('com.apple.'): w+=[(p,None,fs) for p,_,fs in os.walk(os.path.dirname(a)) if fs]
    with ProcessPoolExecutor(8) as e:
        for x in e.map(folder,[w[i:i+400] for i in range(0,len(w),400)]): r|=x
    open(sys.argv[2]+'.new','wb').write(b''.join(sorted(r))); os.replace(sys.argv[2]+'.new',sys.argv[2]); print(len(r),'hashes')
