#!/usr/bin/env python3
"""gpudriver.py MACBUNDLE PLUGIN OUT: Apple's Metal driver for virtual GPUs, for iOS. Stock iOS has none, and Apple gives out no key for the firmware that has the iOS build. macOS ships
the same driver for virtual Macs: this takes its Apple silicon part, says "iOS" where it said "macOS", and names the system libraries as iOS does. One answer changes: on iOS,
depth pictures may lie in memory that the processor sees too, and the camera service relies on it.
PLUGIN is our shader compiler for it (shaders/)."""
import os, plistlib, re, struct, sys
IOS, MACOS, OLDEST = 2, 1, 0x1a0000
def convert(b):
    if b[:4] == b'\xca\xfe\xba\xbe':
        s = [struct.unpack_from('>IIIII', b, 8 + 20 * i) for i in range(struct.unpack_from('>I', b, 4)[0])]
        _, _, at, size, _ = next(x for x in s if x[0] == 0x100000c and x[1] & 0xffffff == 2 and not x[1] & 0xffffff & 8); b = b[at:at + size]   # arm64e as every chip has it
    b = bytearray(b); p = 32; seen = 0
    for _ in range(struct.unpack_from('<I', b, 16)[0]):
        c, n = struct.unpack_from('<II', b, p)
        if c == 0x32 and struct.unpack_from('<I', b, p + 8)[0] == MACOS: struct.pack_into('<III', b, p + 8, IOS, OLDEST, OLDEST); seen += 1
        if c in (0xc, 0x80000018, 0x8000001f):
            o = struct.unpack_from('<I', b, p + 8)[0]; name = bytes(b[p + o:p + n]).split(b'\0')[0]; new = re.sub(rb'(/(\w+)\.framework)/Versions/\w+/\2$', rb'\1/\2', name); b[p + o:p + n] = new.ljust(n - o, b'\0')
        p += n
    if seen != 1: sys.exit('gpudriver.py: this is not the driver for macOS')
    return bytes(b)
def answer(b, name, value):
    """The method NAME, which takes nothing, returns VALUE."""
    b = bytearray(b); u32 = lambda p: struct.unpack_from('<I', b, p)[0]; q = 32; lists = None; done = 0
    for _ in range(u32(16)):
        if u32(q) == 0x19:
            for o in range(q + 72, q + 72 + 80 * u32(q + 64), 80):
                if b[o:o + 16].rstrip(b'\0') == b'__objc_methlist': size, at = struct.unpack_from('<QI', b, o + 40); lists = at, at + size
        q += u32(q + 4)
    p, end = lists
    while p + 8 <= end:                                                        # each list: 12 bytes an entry, a count, entries of {name, types, code}, all relative
        if u32(p) & 0xffff != 12: p += 4; continue
        for o in range(p + 8, p + 8 + 12 * u32(p + 4), 12):
            n, _, code = struct.unpack_from('<iii', b, o); n = u32(o + n); code += o + 8
            if b[n:b.index(b'\0', n)] == name.encode() and code >= 4096 and u32(code): struct.pack_into('<II', b, code, 0x52800000 | value << 5, 0xd65f03c0); done += 1   # mov w0, #value; ret
        p += 8 + 12 * u32(p + 4); p = (p + 7) & ~7
    if done != 1: sys.exit(f'gpudriver.py: {name} is not where it was')
    return bytes(b)
def missing(b):
    """Two calls of the driver for macOS 26 that IOGPU has on macOS only: resources of the driver's own hold their device weakly there. Here they keep it, and it lives as long as the
    program anyway: releaseStrongDevice does nothing, and weakDevice asks for the device."""
    b = bytearray(b); u32 = lambda p: struct.unpack_from('<I', b, p)[0]; q = 32; at = None
    for _ in range(u32(16)):
        if u32(q) == 0x19:
            for o in range(q + 72, q + 72 + 80 * u32(q + 64), 80):
                if b[o:o + 16].rstrip(b'\0') == b'__objc_stubs': size, at = struct.unpack_from('<QI', b, o + 40)
        q += u32(q + 4)
    for p in range(at, at + size, 32) if at else ():                           # adrp x1, PAGE; ldr x1, [x1, #OFFSET]; ...: the place that holds the name
        i, l = u32(p), u32(p + 4); r = (p & ~0xfff) + (((i >> 5 & 0x7ffff) << 2 | i >> 29 & 3) << 12) + (l >> 10 & 0xfff) * 8; n = u32(r); name = bytes(b[n:b.index(b'\0', n)])
        if name == b'releaseStrongDevice': struct.pack_into('<I', b, p, 0xd65f03c0)                                                                     # ret
        if name == b'weakDevice': b[n:n + len(name)] = b'device'.ljust(len(name), b'\0')
    return bytes(b)
def main(src, plugin, out):
    c = src + '/Contents'; i = plistlib.load(open(c + '/Info.plist', 'rb')); name = i['CFBundleExecutable']; os.makedirs(out, exist_ok=True)
    for k in [k for k in i if k.startswith(('LS', 'DT'))]: del i[k]
    i |= {'CFBundleSupportedPlatforms': ['iPhoneOS'], 'DTPlatformName': 'iphoneos', 'MinimumOSVersion': '26.0', 'UIDeviceFamily': [1, 2], 'UIRequiredDeviceCapabilities': ['arm64e']}
    plistlib.dump(i, open(out + '/Info.plist', 'wb')); open(f'{out}/{name}', 'wb').write(missing(answer(convert(open(f'{c}/MacOS/{name}', 'rb').read()), 'supportsNonPrivateDepthStencilTextures', 1))); os.chmod(f'{out}/{name}', 0o755)
    f = out + '/libAppleParavirtCompilerPluginIOGPUFamily.dylib'; open(f, 'wb').write(open(plugin, 'rb').read()); os.chmod(f, 0o755)
if __name__ == '__main__': main(*sys.argv[1:4])
