#!/bin/bash
# tools/build.sh NAME: builds tools/NAME/NAME.c for the phone (no SDK), to build/NAME/NAME
R=$(cd "$(dirname "$(realpath "$0")")/.." && pwd); cd "$R/tools/$1" || exit 1; B=$R/build/$1; mkdir -p "$B"
PY=python3; python3 -c "" 2> /dev/null || PY=python            # on Windows python3 may be only a link to the Store
$PY -I - $1 $B <<'P'
import re,sys
s=open(sys.argv[1]+'.c').read(); B=sys.argv[2]+'/'
def tbd(f,inst,syms): open(B+f,'w').write("--- !tapi-tbd\ntbd-version: 4\ntargets: [ arm64-ios ]\ninstall-name: '%s'\nexports:\n  - targets: [ arm64-ios ]\n    symbols: [ %s ]\n...\n"%(inst,', '.join('_'+x for x in sorted(syms)) or '_none'))
F='/System/Library/Frameworks/%s.framework/%s'; n=set(re.findall(r'\b([A-Za-z_]\w+)\s*[\[(;,)]',s))
fb={x for x in n if x.startswith('IOMobileFramebuffer')}; su={x for x in n if re.match('IOSurface[A-Z]',x)}; io={x for x in n if re.match('IO[A-Z]',x)}-fb-su; cf={x for x in n if re.match('k?CF[A-Z]',x)}
tbd('IOKit.tbd',F%('IOKit','Versions/A/IOKit'),io); tbd('CF.tbd',F%('CoreFoundation','CoreFoundation'),cf); tbd('Surface.tbd',F%('IOSurface','IOSurface'),su); tbd('MFB.tbd','/System/Library/PrivateFrameworks/IOMobileFramebuffer.framework/IOMobileFramebuffer',fb)
n-={'S','sel','cls','send','make','get','must','ret'}; tbd('Sys.tbd','/usr/lib/libSystem.B.dylib',{x for x in n if x not in fb|su|io|cf and x!='main'}|{'dyld_stub_binder','bzero','memset','memcpy'})
P
clang --target=arm64-apple-ios16.0 -ffreestanding -fno-builtin -fno-stack-protector -Wno-multichar -Wno-implicit-const-int-float-conversion -O1 -c -o $B/o.o $1.c || exit 1
ld64.lld -arch arm64 -platform_version ios 16.0 26.0 -adhoc_codesign -o $B/$1 $B/o.o $B/*.tbd || exit 1
[ ! -e ent.plist ] || rcodesign sign -e ent.plist $B/$1 > $B/sign.out 2>&1 || { tail -3 $B/sign.out; exit 1; }                # the rights it needs, in its signature
ls -la $B/$1
