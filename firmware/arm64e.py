"""arm64e.py FILE: lld cannot link for arm64e, the chip family of the system's own programs, which load this. No pointer in it is a signed one, so the code is the same: say arm64e, and hash the first page again."""
import hashlib, struct, sys
b = bytearray(open(sys.argv[1], 'rb').read()); struct.pack_into('<I', b, 8, 0x80000002); p = 32
for _ in range(struct.unpack_from('<I', b, 16)[0]):
    c, n = struct.unpack_from('<II', b, p)
    if c == 0x1d: at = struct.unpack_from('<I', b, p + 8)[0]
    p += n
cd = at + struct.unpack_from('>I', b, at + 16)[0]; first = cd + struct.unpack_from('>I', b, cd + 16)[0]; page = 1 << b[cd + 39]
b[first:first + 32] = hashlib.sha256(b[:page]).digest(); open(sys.argv[1], 'wb').write(b)
