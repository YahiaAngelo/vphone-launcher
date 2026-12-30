#!/bin/bash
# build.sh OUT: builds the shader compiler for the virtual GPU, with clang and lld. No Apple file is needed.
set -e; OUT=$(realpath -m "$1"); cd "$(dirname "$0")"; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; N=libAppleParavirtCompilerPluginIOGPUFamily.dylib
cat > "$T"/libSystem.tbd <<'T'
--- !tapi-tbd
tbd-version: 4
targets: [ arm64-ios ]
install-name: '/usr/lib/libSystem.B.dylib'
exports:
  - targets: [ arm64-ios ]
    symbols: [ _malloc, _free, _memcpy, _memcmp, dyld_stub_binder ]
...
T
clang -target arm64-apple-ios26.0 -Os -fvisibility=hidden -fno-stack-protector -Wall -c plugin.c -o "$T"/plugin.o
ld64.lld -dylib -arch arm64 -platform_version ios 26.0 26.0 -install_name /System/Library/Extensions/AppleParavirtGPUMetalIOGPUFamily.bundle/$N -undefined dynamic_lookup -fixup_chains -adhoc_codesign "$T"/plugin.o "$T"/libSystem.tbd -o "$OUT"
P=python3; $P -c "" 2> /dev/null || P=python; $P -I ../arm64e.py "$OUT"
