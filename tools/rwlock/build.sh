#!/bin/sh
# build.sh FILE.c OUT: a small program for the phone, without Apple's SDK
set -e; T=$(mktemp -d); clang -target arm64-apple-ios18.0 -O1 -ffreestanding -fno-stack-protector -c "$1" -o $T/a.o
printf -- "--- !tapi-tbd\ntbd-version: 4\ntargets: [ arm64-ios, arm64e-ios ]\ninstall-name: '/usr/lib/libSystem.B.dylib'\nexports:\n  - targets: [ arm64-ios, arm64e-ios ]\n    symbols: [ $(llvm-nm -u $T/a.o | awk '{print $NF}' | paste -sd, | sed 's/,/, /g'), dyld_stub_binder ]\n...\n" > $T/s.tbd
ld64.lld -arch arm64 -platform_version ios 18.0 18.0 -e _main -o "$2" $T/a.o $T/s.tbd; rm -r $T
