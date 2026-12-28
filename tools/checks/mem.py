# mem.py: what a boot uses, by kind and by program (summed PSS)
# where the memory of a boot goes: PSS per kind of mapping, over all its programs
import os,re,collections
tot=collections.Counter(); kinds=collections.defaultdict(collections.Counter); n=0; per=[]
for p in os.listdir('/proc'):
    if not p.isdigit(): continue
    try:
        a=open(f'/proc/{p}/cmdline','rb').read()
        if not a.startswith((b'iosrun',b'build/iosrun')): continue
        t=open(f'/proc/{p}/smaps').read()
    except OSError: continue
    n+=1; mine=0; k=None
    for l in t.splitlines():
        m=re.match(r'([0-9a-f]+)-([0-9a-f]+) (\S+) \S+ \S+ \d+ *(.*)',l)
        if m:
            sz=int(m[2],16)-int(m[1],16); f=m[4]; at=int(m[1],16)
            if f.startswith('/dev/shm/iosrun'): k='shared region'
            elif 'iosrun' in f: k='iosrun itself'
            elif 'dyld_shared_cache' in f: k='dyld cache '+('written' if 'w' in m[3] else 'read only')
            elif f.startswith('/'): k='other files'
            elif f: k=f.split(':')[0]
            elif 'x' in m[3]: k='anon rwx/x, %d MB maps'%(sz>>20)
            else: k='anon %s, %s'%(m[3][:3],'>=64 MB maps' if sz>=64<<20 else '8-64 MB maps' if sz>=8<<20 else '1-8 MB maps' if sz>=1<<20 else '<1 MB maps')
            continue
        q=l.split()
        if q and q[0] in('Pss:','Private_Dirty:','SwapPss:'): kinds[k][q[0]]+=int(q[1]); mine+=int(q[1]) if q[0]=='Pss:' else 0
    per.append((mine,p,a.replace(b'\0',b' ')[:70].decode('utf8','replace')))
print(n,'programs, %.1f GB in all'%(sum(c['Pss:'] for c in kinds.values())/1048576))
for k,c in sorted(kinds.items(),key=lambda x:-x[1]['Pss:'])[:22]: print('%8.0f MB  own dirty %8.0f  swap %6.0f  %s'%(c['Pss:']/1024,c['Private_Dirty:']/1024,c['SwapPss:']/1024,k))
per.sort(reverse=True); print('median program %.0f MB'%(per[n//2][0]/1024))
for m,p,a in per[:8]: print('%6.0f MB %s'%(m/1024,a))
