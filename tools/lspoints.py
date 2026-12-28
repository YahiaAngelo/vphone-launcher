# lspoints.py CSSTORE...: the extension points an app list defines, by name (all but the first file: against the first)
import re,sys
def pts(f):
    d=open(f,'rb').read(); r={}
    for m in re.finditer(rb'bplist00',d):
        n=d[m.start():m.start()+5000]; e=n.find(b'bplist00',8); n=n[:e] if e>0 else n
        if b'NSExtensionPointName' not in n: continue
        for x in re.findall(rb'(?:com\.apple|com|_)[A-Za-z0-9_.-]{5,110}',n):
            x=x.decode()
            if x.startswith('com.') : r[x]=r.get(x,0)+1; 
    return r
a=pts(sys.argv[1]); print(sys.argv[1][-50:],len(a),'com.apple.posterkit.provider' in a)
for f in sys.argv[2:]: b=pts(f); print(f[-60:],len(b),'missing',sorted(set(a)-set(b))[:60],'new',sorted(set(b)-set(a))[:12])
