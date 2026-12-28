# sniff.py SECONDS: prints the packets of the running boot's private network (run by sniff.sh inside it)
import socket,sys,time,struct
s=socket.socket(socket.AF_PACKET,socket.SOCK_RAW,socket.htons(3)); t0=time.time(); s.settimeout(1); ip=lambda b:'.'.join(map(str,b)); skip=set(sys.argv[2:])
while time.time()-t0<float(sys.argv[1]):
    try: p,a=s.recvfrom(4096)
    except TimeoutError: continue
    if a[0]=='lo': continue
    w='%6.2f %s %s>%s '%(time.time()-t0,'out' if a[2]==4 else 'in%d'%a[2],p[6:12].hex(),p[:6].hex())
    if p[12:14]==b'\x08\x06': print(w+'ARP op %d %s %s -> %s %s'%(p[21],p[22:28].hex(':'),ip(p[28:32]),p[32:38].hex(':'),ip(p[38:42])),flush=True)
    elif p[12:14]==b'\x08\x00':
        h=14+(p[14]&15)*4; sp,dp=struct.unpack('>HH',p[h:h+4]) if p[23] in(6,17) else (0,0); x=''
        if p[23]==17 and {sp,dp}=={67,68}:
            d=p[h+8:]; o=d[240:]; x=' DHCP xid %s yiaddr %s ciaddr %s'%(d[4:8].hex(),ip(d[16:20]),ip(d[12:16]))
            while o and o[0]!=255:
                if o[0]==0: o=o[1:]; continue
                if o[0] in(53,50,54,3,6,51,1): x+=' opt%d=%s'%(o[0],o[2:2+o[1]].hex())
                o=o[2+o[1]:]
        print(w+'%s %s:%d -> %s:%d len %d%s'%({6:'TCP',17:'UDP',1:'ICMP'}.get(p[23],p[23]),ip(p[26:30]),sp,ip(p[30:34]),dp,len(p),x),flush=True)
