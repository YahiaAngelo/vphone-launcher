#!/usr/bin/env python3
"""unpack.py PACK...: puts file contents read by the phone itself (tools/pack) into root/data/var; owners and modes stay as copydata.py set them."""
import os,struct,sys
V=os.path.expanduser('~/ios-native/root/data/var')
for a in sys.argv[1:]:
    f=open(a,'rb'); z=os.path.getsize(a); n=new=0
    while f.tell()+4096<z or f.tell()<z:
        k=struct.unpack('<I',f.read(4))[0]; assert 0<k<4096,'lost the thread at %d'%f.tell()
        p=f.read(k).decode(); s=struct.unpack('<Q',f.read(8))[0]; assert p.startswith('/var/mobile/') and '..' not in p.split('/')
        d=f.read(s); o=V+p[4:]
        if len(d)<s: print('pack ends early'); break
        if os.path.islink(o): continue
        if not os.path.exists(o): new+=1; os.makedirs(os.path.dirname(o),exist_ok=True)
        with open(o,'wb') as w: w.write(d)
        if new and 'user.ios' not in os.listxattr(o): os.setxattr(o,'user.ios',b'501 501')
        n+=1
    print(os.path.basename(a),n,'files,',new,'new')
