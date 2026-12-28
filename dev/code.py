#!/usr/bin/env python3
"""dis.py ADDR LEN: a shared cache function's code (hex numbers), with calls and the strings it uses named"""
import sys,os,re,subprocess,tempfile
sys.path.insert(0,os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import dscsym as d
a,n=int(sys.argv[1],16),int(sys.argv[2],16)
f=tempfile.NamedTemporaryFile(suffix='.bin'); f.write(d.rd(a,n)); f.flush()
o=''
for c in ('llvm-objdump','aarch64-linux-gnu-objdump','objdump'):
    try: r=subprocess.run([c,'-D','-b','binary','-m','aarch64',f'--adjust-vma={a:#x}',f.name],capture_output=True,text=True)
    except FileNotFoundError: continue
    if r.returncode==0: o=r.stdout; break
if not o:
    g=f.name+'.o'; subprocess.run(['llvm-objcopy','-I','binary','-O','elf64-littleaarch64','--rename-section=.data=.text,code',f.name,g],check=True); o=subprocess.run(['llvm-objdump','-d','--mattr=+all','--no-show-raw-insn',f'--adjust-vma={a:#x}',g],capture_output=True,text=True).stdout; os.unlink(g)
page={}
base=0 if re.search(rf'^\s*{a:x}:',o,re.M) else a   # some versions ignore the start address
if base: o=re.sub(r'(?m)^(\s*)([0-9a-f]+):',lambda m:m[1]+f'{int(m[2],16)+base:x}:',o); o=re.sub(r'\b((?:adrp|adr|b|bl|b\.\w+|cbz|cbnz|tbz|tbnz)\s+(?:\w+, )?(?:#0x\w+, )?)0x([0-9a-f]+)',lambda m:m[1]+hex((int(m[2],16)+(base&~0xfff if m[1].startswith('adrp') else base))&(1<<64)-1),o)
for l in o.splitlines():
    m=re.match(r'\s*([0-9a-f]+):\s+(.*)',l)
    if not m: continue
    l=re.sub(r'<_binary[^>]*>','',m[1]+'  '+m[2].replace('\t',' ')); t=''
    q=re.search(r'adrp\s+(\w+), (0x[0-9a-f]+)',l)
    if q: page[q[1]]=int(q[2],16)
    q=re.search(r'add\s+(\w+), (\w+), #(0x[0-9a-f]+)',l)
    if q and q[2] in page:
        v=page[q[2]]+int(q[3],16)
        try: s=d.cstr(v); t='   ; '+hex(v)+(' "'+s[:90]+'"' if len(s)>3 and s.isprintable() else '')
        except Exception: pass
    q=re.search(r'\bbl?\s+(0x[0-9a-f]+)',l)
    if q and re.search(r'\bbl ',l):
        s=subprocess.run([sys.executable,os.path.join(os.path.dirname(os.path.abspath(__file__)),'dscsym.py'),q[1]],capture_output=True,text=True).stdout.strip(); t='   ; '+s[-90:]
    print(l+t)
