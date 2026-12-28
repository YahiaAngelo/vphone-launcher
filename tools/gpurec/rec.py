#!/usr/bin/env python3
"""rec.py PORT PROGRAM OUT SCRIPT...: run Frida scripts in a phone program over a standing server (vphone frida --port PORT) until one says "done" or 45 s pass."""
import sys,time,json,glob,os,frida
port,prog,out,scripts=sys.argv[1],sys.argv[2],sys.argv[3],sys.argv[4:]
b=glob.glob(os.path.join(os.path.dirname(frida.__file__),'..','frida_tools','bridges','objc.js'))[0]
src=open(b).read()+"\nglobalThis.ObjC = bridge;\n"+"\n".join(open(s).read() for s in scripts)
src=src.replace("console.log(","send(")
t0=time.time(); dev=frida.get_device_manager().add_remote_device('127.0.0.1:'+port); s=dev.attach(int(prog) if prog.isdigit() else prog); print('attached',round(time.time()-t0,1)); f=open(out,'w'); end=[0]
def msg(m,d):
    x=m.get('payload') if m['type']=='send' else json.dumps(m); f.write(str(x)+'\n'); f.flush()
    if m['type']=='error' or 'GPUREC failed' in str(x) or '"done' in str(x): print(str(x)[:600]); end[0]=1
c=s.create_script(src); c.on('message',msg); c.load(); print('loaded',round(time.time()-t0,1))
while not end[0] and time.time()-t0<45: time.sleep(.2)
time.sleep(.5); s.detach()
