#!/usr/bin/env python3
"""The crash message Apple's code set before a brk: why.py BRK_ADDRESS. Also lists the code before it with -d."""
import os,struct,sys,subprocess,tempfile
sys.path.insert(0,os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import dscsym as d
a=int(sys.argv[1],16); b=a-0x60; w=struct.unpack('<25I',d.rd(b,100))
for i,x in enumerate(w[:-1]):
    if x&0x9f000000==0x90000000:
        im=((x>>5)&0x7ffff)<<2|((x>>29)&3); im-=(im&0x100000)<<1; p=((b+4*i)&~0xfff)+(im<<12); y=w[i+1]
        if y&0xffc00000==0x91000000:
            s=d.cstr(p+((y>>10)&0xfff))
            if len(s)>8 and s.isprintable(): print(s)
if len(sys.argv)>2:
    s=int(sys.argv[2],16); n=int(sys.argv[3],16)
    f=tempfile.NamedTemporaryFile(suffix='.bin'); f.write(d.rd(s,n)); f.flush()
    o=tempfile.NamedTemporaryFile(suffix='.o'); subprocess.run(['llvm-objcopy','-I','binary','-O','elf64-littleaarch64','--rename-section','.data=.text,code',f.name,o.name],check=True)
    subprocess.run(['llvm-objdump','-d','--mattr=+all','--no-show-raw-insn',f'--adjust-vma={s:#x}',o.name])
