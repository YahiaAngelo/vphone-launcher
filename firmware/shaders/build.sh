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
    symbols: [ _malloc, _free, _memcpy, dyld_stub_binder ]
...
T
clang -target arm64-apple-ios26.0 -Os -fvisibility=hidden -fno-stack-protector -Wall -c plugin.c -o "$T"/plugin.o
ld64.lld -dylib -arch arm64 -platform_version ios 26.0 26.0 -install_name /System/Library/Extensions/AppleParavirtGPUMetalIOGPUFamily.bundle/$N -undefined dynamic_lookup -fixup_chains -adhoc_codesign "$T"/plugin.o "$T"/libSystem.tbd -o "$OUT"
# lld cannot link for arm64e, the chip family of the programs that load this. No pointer here is a signed one, so the code is the same: say arm64e, and hash the first page again.
python3 -I - "$OUT" <<'P'
import hashlib, struct, sys
b = bytearray(open(sys.argv[1], 'rb').read()); struct.pack_into('<I', b, 8, 0x80000002); p = 32
for _ in range(struct.unpack_from('<I', b, 16)[0]):
    c, n = struct.unpack_from('<II', b, p)
    if c == 0x1d: at = struct.unpack_from('<I', b, p + 8)[0]
    p += n
cd = at + struct.unpack_from('>I', b, at + 16)[0]; first = cd + struct.unpack_from('>I', b, cd + 16)[0]; page = 1 << b[cd + 39]
b[first:first + 32] = hashlib.sha256(b[:page]).digest(); open(sys.argv[1], 'wb').write(b)
P
