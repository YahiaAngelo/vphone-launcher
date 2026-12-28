#!/usr/bin/env python3
"""copysys.py DEST MOUNT...: copy the phone's system from read-only mounts of its disk, one worker per mount.
Leaves out the dyld shared cache (root/dsc has it) and the update ramdisk. Owners other than 0:0 go to user.ios."""
import os,sys,shutil,multiprocessing as mp
SKIP=('/usr/standalone/update/ramdisk',); CACHE='com.apple.dyld'
def meta(s,t,st,link=False):
    if not link: os.chmod(t,st.st_mode&0o7777|0o600)
    if (st.st_uid,st.st_gid)!=(0,0) and not link: os.setxattr(t,'user.ios',b'%d %d'%(st.st_uid,st.st_gid))
    if not link and st.st_mode&0o7777!=(st.st_mode&0o7777|0o600): os.chmod(t,st.st_mode&0o7777)
    os.utime(t,ns=(st.st_mtime_ns,st.st_mtime_ns),follow_symlinks=False)
def entry(root,dest,rel):
    s,t=root+rel,dest+rel; st=os.lstat(s); m=st.st_mode&0o170000
    if m==0o120000:
        if not os.path.lexists(t): os.symlink(os.readlink(s),t)
        meta(s,t,st,True)
    elif m==0o100000:
        if os.path.exists(t) and os.stat(t).st_size==st.st_size and os.stat(t).st_mtime_ns==st.st_mtime_ns: return 0
        if st.st_mode&0o400 or st.st_size: shutil.copyfile(s,t)
        else: open(t,'wb').close()
        meta(s,t,st)
        return st.st_size
    return 0
def work(q,done,root,dest):
    while (d:=q.get()) is not None:
        n=b=0; bad=[]
        for name in os.listdir(root+d) if d else os.listdir(root):
            rel=d+'/'+name
            try:
                if not os.path.isdir(root+rel) or os.path.islink(root+rel): b+=entry(root,dest,rel); n+=1
            except OSError as e: bad.append('%s: %s'%(rel,e))
        done.put((n,b,bad))
if __name__=='__main__':
    dest,mounts=sys.argv[1],[m+'/root' for m in sys.argv[2:]]; q,done=mp.Queue(),mp.Queue(); dirs=[]
    W=[mp.Process(target=work,args=(q,done,m,dest)) for m in mounts]
    [w.start() for w in W]
    def walk(d):
        subs=[]
        with os.scandir((mounts[0]+d)) as it:
            for e in it:
                if e.is_dir(follow_symlinks=False): subs.append(d+'/'+e.name)
        dirs.append(d)
        if d: os.makedirs(dest+d,exist_ok=True)
        q.put(d)
        for s in subs:
            if s in SKIP: continue
            if s.endswith('/'+CACHE) and 'Library/Caches' in s: os.makedirs(dest+s,exist_ok=True); continue
            walk(s)
    walk(''); [q.put(None) for _ in W]; n=b=0; bad=[]
    for _ in dirs: x=done.get(); n+=x[0]; b+=x[1]; bad+=x[2]
    [w.join() for w in W]
    for d in reversed(dirs):
        if d: meta(mounts[0]+d,dest+d,os.lstat(mounts[0]+d))
    print('%d folders, %d files, %d MB, %d failed'%(len(dirs),n,b>>20,len(bad))); print('\n'.join(bad[:20]))
