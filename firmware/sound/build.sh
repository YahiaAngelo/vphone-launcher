#!/bin/bash
# build.sh OUT: builds the phone's sound driver, with clang and lld, as the shader compiler is (../shaders/build.sh). No Apple file is needed.
set -e; OUT=$(realpath -m "$1"); cd "$(dirname "$0")"; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
cat > "$T"/libSystem.tbd <<'T'
--- !tapi-tbd
tbd-version: 4
targets: [ arm64-ios ]
install-name: '/usr/lib/libSystem.B.dylib'
exports:
  - targets: [ arm64-ios ]
    symbols: [ _mach_absolute_time, _mach_timebase_info, _memcmp, _memcpy, _memset, dyld_stub_binder ]
...
T
cat > "$T"/CoreFoundation.tbd <<'T'
--- !tapi-tbd
tbd-version: 4
targets: [ arm64-ios ]
install-name: '/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation'
exports:
  - targets: [ arm64-ios ]
    symbols: [ _CFStringCreateWithCString, _CFUUIDGetUUIDBytes ]
...
T
clang -target arm64-apple-ios26.0 -isysroot / -Wno-incompatible-sysroot -Os -fvisibility=hidden -fno-stack-protector -Wall -Wno-multichar -c driver.c -o "$T"/driver.o
ld64.lld -bundle -arch arm64 -platform_version ios 26.0 26.0 -fixup_chains -adhoc_codesign "$T"/driver.o "$T"/libSystem.tbd "$T"/CoreFoundation.tbd -o "$OUT"
P=python3; $P -c "" 2> /dev/null || P=python; $P -I ../arm64e.py "$OUT"
