#!/bin/bash
# swipe.sh X0 Y0 X1 Y1 [EDGE]: a finger's drag in fractions of the screen (EDGE: 1 top, 2 bottom, 4 right, 8 left); same start and end: a tap
cd ~/ios-native; python3 -I - "$@" <<'P'
import http.client,socket,json,sys,time,os
a=[float(x) for x in sys.argv[1:5]]; e=int(sys.argv[5]) if len(sys.argv)>5 else 0
class C(http.client.HTTPConnection):
    def connect(s): s.sock=socket.socket(socket.AF_UNIX); s.sock.settimeout(8); s.sock.connect(os.path.expanduser('~/ios-native/devices/duo/vsock.1339'))
c=C('localhost')
def go(p,x,y):
    c.request('POST','/v1/rpc',json.dumps({'method':'input.touch','params':{'phase':p,'x':x,'y':y,'normalized':True,'edge':e}}),{'Content-Type':'application/json'}); r=c.getresponse().read()
    if b'error' in r: print(r.decode()[:300])
t=time.time(); go('down',a[0],a[1]); n=1 if a[:2]==a[2:] else 20
for i in range(1,n+1):
    time.sleep(.012); 
    if n>1: go('move',a[0]+(a[2]-a[0])*i/n,a[1]+(a[3]-a[1])*i/n)
time.sleep(.05); go('up',a[2],a[3]); print('%.0f ms'%((time.time()-t)*1000))
P
