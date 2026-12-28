# lastwords.py [run.log]: the passes in flight when the GPU library ended, with each object's latest format
import re,sys
L=open(sys.argv[1] if len(sys.argv)>1 else __import__('os').path.expanduser('~/ios-native/devices/duo/run.log'),errors='replace').read().split('\n')
end=next(i for i,l in enumerate(L) if 'GPU library ended' in l); obj={}; hist={}
for l in L[:end]:
    m=re.match(r'iosrun: (\S+): GPU object( by (0x\w+))?: (.*)',l)
    if not m: continue
    w=[int(x,16) for x in m[4].split()]; who=m[1]
    if m[3]: n=w[1] if m[3]=='0x105' else w[0]; r=(m[3],w)
    else:
        if len(w)<24: continue
        n=w[23]; r=('mem%d'%(w[22]&255),w)
    obj[who,n]=r; hist[who,n]=hist.get((who,n),0)+1
def fmt(who,n):
    if (who,n) not in obj: return 'none'
    k,w=obj[who,n]
    if k=='0x101' and w[1]==0xe:
        b=b''.join(x.to_bytes(4,'little') for x in w[5:]); o={}; c=b[0]
        for i in range(c): o[b[1+6*i]]=int.from_bytes(b[3+6*i:7+6*i],'little')
        t=[]; a=o.get(8)
        if a:
            for i in range(int.from_bytes(b[a:a+4],'little')):
                e=a+int.from_bytes(b[a+4+4*i:a+8+4*i],'little'); e2=e; q={}
                for j in range(b[e2]): q[b[e2+1+6*j]]=int.from_bytes(b[e2+3+6*j:e2+7+6*j],'little')
                t.append('%s:%s'%(q.get(0),q.get(1)))
        return 'pipeline V%s F%s colours %s depth %s x%d'%(o.get(1),o.get(2),t,o.get(9),hist[who,n])
    if k in('0x100','0x105'):
        d=w[4] if k=='0x100' else w[4 if w[2]==0x34 else {0x37:10-0,0x38:6,0x1b:6}.get(w[2],6)]
        return '%s cmd %x word %x fmt %d x%d'%(k,w[2] if k=='0x105' else w[1],d,(d>>8&0xffff)&0x3ff,hist[who,n])
    if k in('mem6','mem2'): i=w.index(0x38,30) if 0x38 in w[30:] else w.index(0x34,28)+0; d=w[i+2]; return '%s fmt %d x%d'%(k,d>>8&0x3ff,hist[who,n])
    return k
who=None; run=[]
def show():
    if not run: return
    i=0; o=0; print('--',who,len(run),'words')
    if run[2]==0x1a:
        print('   pass depth',fmt(who,run[4])); [print('   colour',j,hex(run[23+15*j]),fmt(who,run[23+15*j])) for j in range(8) if 23+15*j<len(run) and run[23+15*j]]
    for i in range(len(run)-2):
        if run[i]==0x74 and run[i+1]==0xc: print('   state',hex(run[i+2]),fmt(who,run[i+2]))
for l in L[end:]:
    m=re.match(r'  it is of (\S+):',l)
    if m: show(); run=[]; who=m[1]
    m=re.match(r'  run (\d+) \+(\w+):(.*)',l)
    if m:
        if m[2]=='0': show(); run=[]
        run+=[int(x,16) for x in m[3].split()]
    if l.startswith('reims-vgpu') : break
show()
