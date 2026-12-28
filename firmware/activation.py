#!/usr/bin/env python3
# activation.py SYSTEM/sys: this phone has no hardware that Apple could activate, so -[DeviceType should_hactivate] of mobileactivationd answers yes
# (what the vphone firmware does too). Found by its name; run again, it changes nothing.
import struct, sys
path = sys.argv[1] + '/usr/libexec/mobileactivationd'; b = bytearray(open(path, 'rb').read()); slices = [0]
if b[:4] == b'\xca\xfe\xba\xbe': slices = [struct.unpack_from('>I', b, 8 + 20 * i + 8)[0] for i in range(struct.unpack_from('>I', b, 4)[0])]
done = 0
for o in slices:
    p, segs, sym = o + 32, [], None
    for _ in range(struct.unpack_from('<I', b, o + 16)[0]):
        cmd, size = struct.unpack_from('<II', b, p)
        if cmd == 0x19: segs.append(struct.unpack_from('<QQQQ', b, p + 24))
        if cmd == 2: sym = struct.unpack_from('<IIII', b, p + 8)
        p += size
    for i in range(sym[1] if sym else 0):
        x, t, _, _, v = struct.unpack_from('<IBBHQ', b, o + sym[0] + 16 * i); s = o + sym[2] + x
        if t & 0xe0 or not b.startswith(b'-[DeviceType should_hactivate]\0', s): continue
        at = next(o + f + v - va for va, _, f, n in segs if va <= v < va + n); w, ret = struct.unpack_from('<II', b, at)
        if ret != 0xd65f03c0 or (w != 0x52800020 and w & 0xffc003ff != 0x39400000): sys.exit('activation.py: the method looks different in this iOS')
        struct.pack_into('<I', b, at, 0x52800020); done += 1
if not done: sys.exit('activation.py: no such method in ' + path)
open(path, 'r+b').write(b); print('activation: %d slice(s)' % done)
