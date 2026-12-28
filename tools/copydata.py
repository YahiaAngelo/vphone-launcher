#!/usr/bin/env python3
"""copydata.py: the phone's data and user volumes (mounted at mnt/data and mnt/user) into root/data.new/var, owners kept.
Owners go into the attribute user.ios ("uid gid") of files and folders. Diagnostics and files over 100 MB are left out."""
import os,sys,shutil,stat,subprocess
R=os.path.expanduser('~/ios-native/'); N=R+'root/data.new/var'; SKIP=('db/diagnostics','db/uuidtext'); BIG=100<<20
def copy(src,dst):
    n=b=0; dirs=[]; left=[]
    for d,ds,fs in os.walk(src):
        rel=os.path.relpath(d,src); out=os.path.normpath(os.path.join(dst,rel)); os.makedirs(out,exist_ok=True); dirs.append((d,out))
        for x in list(ds):
            p=os.path.join(d,x); r=os.path.normpath(os.path.join(rel,x))
            if os.path.islink(p): fs.append(x); ds.remove(x)
            elif r in SKIP: ds.remove(x); os.makedirs(os.path.join(out,x),exist_ok=True); dirs.append((p,os.path.join(out,x)))
        for x in fs:
            p=os.path.join(d,x); o=os.path.join(out,x); s=os.lstat(p)
            if stat.S_ISLNK(s.st_mode): os.symlink(os.readlink(p),o); continue
            if not stat.S_ISREG(s.st_mode): continue
            if s.st_size>BIG: left.append((s.st_size>>20,p)); continue
            try:
                with open(p,'rb') as i,open(o,'wb') as w: shutil.copyfileobj(i,w,1<<20)
            except OSError as e: left.append((str(e),p)); continue
            if os.path.getsize(o)!=s.st_size: left.append(('short',p))
            n+=1; b+=s.st_size; mark(o,s)
    for p,o in reversed(dirs): mark(o,os.lstat(p))
    print(src,n,'files',b>>20,'MB; left out:',*left,sep='\n  '); 
def mark(o,s):
    f=lambda v:0 if v>0xffff0000 else v
    os.setxattr(o,'user.ios',b'%d %d'%(f(s.st_uid),f(s.st_gid))); os.utime(o,ns=(s.st_atime_ns,s.st_mtime_ns)); os.chmod(o,stat.S_IMODE(s.st_mode)|0o600|(0o100 if stat.S_ISDIR(s.st_mode) else 0))
copy(sys.argv[1],os.path.join(N,sys.argv[2]) if sys.argv[2]!='.' else N)
