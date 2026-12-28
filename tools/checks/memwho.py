# memwho.py: private memory of a boot split into iOS's own (addresses the phone's programs use) and ours, by mapping size, address and name
import os,re,collections
c=collections.defaultdict(lambda:[0,0,0]); files=collections.defaultdict(lambda:[0,0]); n=0
for p in os.listdir('/proc'):
    if not p.isdigit(): continue
    try:
        if not open(f'/proc/{p}/cmdline','rb').read().startswith((b'iosrun\0',b'build/iosrun')): continue
        t=open(f'/proc/{p}/smaps').read()
    except OSError: continue
    n+=1; key=None
    for l in t.splitlines():
        m=re.match(r'([0-9a-f]+)-([0-9a-f]+) (\S+) (\S+) \S+ \d+ *(.*)',l)
        if m:
            at=int(m[1],16); sz=int(m[2],16)-at; f=m[5]; key=None; fk=None
            if f.startswith('/'): fk=re.sub(r'\d{3,}','N',re.sub('^/home/[^/]*/ios-native/','',f)) if 'aot' in f else ('dyld cache' if 'dyld_shared' in f else 'shm' if 'shm' in f else 'libs' if f.startswith('/usr') else 'root'); fk+=' '+m[3][:3]
            else:
                who='iOS ' if at<0x500000000000 else 'ours'; b=next(s for s in (64,256,1024,4096,16384,65536,1<<40) if sz<=s*1024)
                key=(who,f'{at>>32:#x}' if who=='ours' and 0 else '',f[:40] if f else m[3][:3],b if who=='ours' else 0)
            continue
        q=l.split()
        if q[0]=='Private_Dirty:':
            if key: c[key][0]+=int(q[1])
            else: files[fk][1]+=int(q[1])
        if q[0]=='Pss:':
            if key: c[key][2]+=1; c[key][1]+=int(q[1])
            else: files[fk][0]+=int(q[1])
print(n,'programs')
for k,v in sorted(c.items(),key=lambda x:-x[1][1])[:26]: print(f'{v[1]/1024:7.0f} MB  own {v[0]/1024:6.0f}  {v[2]:6} maps  {k[0]} {k[2]:28} up to {k[3]} KB' if k[3] else f'{v[1]/1024:7.0f} MB  own {v[0]/1024:6.0f}  {v[2]:6} maps  {k[0]} {k[2]}')
for k,v in sorted(files.items(),key=lambda x:-x[1][0])[:12]: print(f'{v[0]/1024:7.0f} MB  own {v[1]/1024:6.0f}  file {k}')
