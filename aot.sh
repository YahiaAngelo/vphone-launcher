#!/bin/bash
# aot.sh [DIR]: one image of translated system code for the iOS version in the folder IOSRUN_SYSTEM (root). DIR: what a boot with IOSRUN_TRAIN=DIR noted; the code
# most programs use comes first. Without it: from the list there is.
cd "$(dirname "$(realpath "$0")")" || exit 1; S=${IOSRUN_SYSTEM:-$PWD/root}; A=$S/aot; mkdir -p "$A"; [ -z "$1" ] || python3 -I - "$1" "$A"/list <<'P'
import sys,os,array,collections
c=collections.Counter(); n=0
for f in os.listdir(sys.argv[1]):
    if f.endswith('.new'): continue
    a=array.array('Q',open(os.path.join(sys.argv[1],f),'rb').read()); c.update(set(a)); n+=1
l=sorted(c,key=lambda d:(-min(c[d],20)//4,d&0xffffffffffff)); open(sys.argv[2],'wb').write(array.array('Q',l).tobytes())
print(n,'programs,',len(l),'blocks,',sum(1 for d in l if c[d]>1),'in more than one, %.1f million kept by programs'%(sum(c.values())/1e6))
P
[ ! -s "$A"/list ] || rm -f "$A"/system.a64 "$A"/made-by
IOSRUN_SYSTEM="$S" IOSRUN_AOT_BUILD="$A"/list build/iosrun /bin/df 2>&1 | grep -a ' blocks\|rror'
[ -e "$A"/system.a64 ] && sha256sum < build/iosrun | cut -c1-64 > "$A"/made-by
[ -e "$A"/system.a64 ] && find "$A" -maxdepth 1 -name 'system.a64.*' ! -newer "$A"/system.a64 -delete    # tables that phones made from an earlier image
ls -la "$A" | cut -c25-
