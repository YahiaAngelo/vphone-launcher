#!/usr/bin/env python3
"""ringdump.py QMP OUT: freeze a phone VM and write down what its GPU driver sent to the host: every queue's last commands, and the
tasks they name, with object lists, records and command buffers (reims-vgpu docs/testing.md, section 6). The VM goes on afterwards."""
import sys,json,socket,struct,re,os,tempfile
s=socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); f=s.makefile('rw'); f.readline()
def q(c,**a):
    f.write(json.dumps({'execute':c,'arguments':a})+'\n'); f.flush()
    while True:
        r=json.loads(f.readline())
        if 'return' in r: return r['return']
        if 'error' in r: raise SystemExit(r['error'])
q('qmp_capabilities'); q('stop'); hmp=lambda c:q('human-monitor-command',**{'command-line':c}); tmp=tempfile.mkdtemp(); C={}
def pg(n):
    if n not in C:
        p=tmp+'/p'; q('pmemsave',val=n<<14,size=16384,filename=p); C[n]=open(p,'rb').read()
    return C[n]
try:
    m=[l for l in hmp('info mtree').splitlines() if re.search('gfx|pvg|paravirt',l,re.I)]; print(m[:6]); out=open(sys.argv[2],'w')
    bar=int(sys.argv[3],16) if len(sys.argv)>3 else int(re.match(r'\s*([0-9a-f]+)-',[l for l in m if re.search('gfx',l)][0])[1],16)
    rd=lambda o:int(hmp(f'xp/1xw {bar+o:#x}').split(':')[1],16); root=rd(0x101c); print('bar',hex(bar),'root page',hex(root),'version',rd(0x1034),'read',hex(rd(0x100c))); R=pg(root); u=lambda b,o:struct.unpack_from('<I',b,o)[0]; U=lambda b,o:struct.unpack_from('<Q',b,o)[0]
    T={}
    for t in range(256):
        if u(R,4*t): r=pg(u(R,4*t)); T[t]=dict(pt=u(r,0),depth=u(r,4),ol=U(r,8),oll=u(r,0x10),len=U(r,0x14),raw=r[:64].hex())
    def leaf(t,v):
        p=T[t]['pt']; n=v>>14
        for l in range(T[t]['depth']-1,-1,-1):
            p=u(pg(p&0x7fffffff),4*((n>>(12*l))&4095))
            if not p: return 0
        return p
    def rv(t,v,n):
        o=b''
        while n>0:
            l=leaf(t,v); k=min(n,16384-(v&16383)); o+=(pg(l&0x7fffffff)[v&16383:(v&16383)+k] if l else b'\xee'*k); v+=k; n-=k
        return o
    W=lambda b:' '.join('%x'%struct.unpack('<I',b[i:i+4].ljust(4,b'\0'))[0] for i in range(0,len(b),4)); seen={}
    for t in T: print('task',t,T[t]['raw'],file=out)
    for c in range(1,64):
        n=0x400+(c-1)*0x14; wr,re_,fa=struct.unpack_from('<III',R,n); si,run=struct.unpack_from('<HH',R,n+12); pl=u(R,n+16)
        if not run and not pl: continue
        L=[x for x in struct.unpack('<4096I',pg(pl))]; L=L[:L.index(0)] if 0 in L else L; ring=b''.join(pg(x) for x in L); z=len(ring); print(f'\nqueue {c}: written {wr:#x} read {re_:#x} stamp slot {si} running {run} size {z:#x}',file=out)
        # commands have no marks to walk back by: start where a chain of sane headers reaches "written" exactly
        lo=max(0,wr-z); best=None; at=lambda p,k:(ring+ring)[p%z:p%z+k]
        for st in range(max(lo,wr-0x20000)&~3,wr,4):
            p=st; k=0
            while p<wr:
                op,ba,ln,sv=struct.unpack('<HHII',at(p,12))
                if op>69 or ba>64 or ln<12 or ln>z or ln&3: break
                p+=ln; k+=1
            if p==wr: best=st; break
        p=best
        while p is not None and p<wr:
            op,ba,ln,sv=struct.unpack('<HHII',at(p,12)); b=at(p,ln); pay=b[12+8*ba:]; print(f'  op {op} stamp {sv:#x} waits [{W(b[12:12+8*ba])}] [{W(pay)[:1500]}]',file=out)
            if op in(55,67,69):
                t,rc,cb=struct.unpack_from('<III',pay); rs=24 if op==55 else 8
                for i in range(cb):
                    v,n=struct.unpack_from('<QQ',pay,12+rc*rs+16*i)
                    if t in T: print(f'      commands at {v:#x}, {n:#x} bytes: [{W(rv(t,v,min(n,4096)))[:6000]}]',file=out)
                seen[t]=1
            p+=ln
    for t in T:
        if T[t]['oll'] and T[t]['ol']:
            z=rv(t,0,0x20000); print(f'\ntask {t} low memory: '+' '.join('%x:%x'%(4*i,w) for i,w in enumerate(struct.unpack('<32768I',z)) if w and w!=0xeeeeeeee)[:6000]+f' unmapped pages {[i for i in range(8) if not leaf(t,i<<14)]}',file=out); print(f"\ntask {t} objects at {T[t]['ol']:#x}, {T[t]['oll']:#x} bytes",file=out); l=rv(t,T[t]['ol'],T[t]['oll'])
            for i in range(0,len(l)-11,12):
                ty,v=struct.unpack_from('<IQ',l,i)
                if ty and ty!=0xeeeeeeee: print(f'   {i//12}: type {ty&255} at {v:#x}: [{W(rv(t,v,min(ty>>8,400)))}]',file=out)
finally: q('cont'); s.close()
