#!/bin/sh
# symbol for an offset in dyld
llvm-nm -n ~/ios-native/root/dyld | awk -v a=$1 'function h(s,i,v){v=0;s=tolower(s);for(i=1;i<=length(s);i++)v=v*16+index("0123456789abcdef",substr(s,i,1))-1;return v} BEGIN{t=h(a)} h($1)<=t{l=$0} END{print l}' | c++filt -_
