#!/usr/bin/env python3
"""devicetree.py URL|FILE.ipsw: what Apple's firmware says about an iPhone model, out of the .ipsw on Apple's server or on this computer.

`ios setup` takes from it what iOS asks its hardware about the model: name, screen, corners, buttons, Dynamic Island. So none of it has to come with this program."""
import re, struct, sys
import remote
# ---- LZFSE, as described by its open source reference (BSD): blocks of literals and matches, both entropy coded, read from their end
NB = (2, 3, 2, 5, 2, 3, 2, 8, 2, 3, 2, 5, 2, 3, 2, 14) * 2; FV = (0, 2, 1, 4, 0, 3, 1, -1, 0, 2, 1, 5, 0, 3, 1, -1, 0, 2, 1, 6, 0, 3, 1, -1, 0, 2, 1, 7, 0, 3, 1, -1)
LX = [0] * 16 + [2, 3, 5, 8]; MX = [0] * 16 + [3, 5, 8, 11]; DX = [i // 4 for i in range(64)]
def bases(x):
    o = [0]
    for b in x[:-1]: o.append(o[-1] + (1 << b))
    return o
class Bits:
    def __init__(s, b, n): s.v = int.from_bytes(b, 'little'); s.p = 8 * len(b) + n
    def pull(s, n): s.p -= n; return s.v >> s.p & ((1 << n) - 1)
def states(n, freq):
    t = []
    for sym, f in enumerate(freq):
        if not f: continue
        k = n.bit_length() - f.bit_length(); j0 = (2 * n >> k) - f
        t += [(k, ((f + j) << k) - n, sym) if j < j0 else (k - 1, (j - j0) << (k - 1), sym) for j in range(f)]
    if len(t) > n: raise ValueError('lzfse: bad table')
    return t
def unlzfse(b):
    out = bytearray(); p = 0
    while True:
        magic = b[p:p + 4]
        if magic == b'bvx$': return bytes(out)
        if magic == b'bvx-': n = struct.unpack_from('<I', b, p + 4)[0]; out += b[p + 8:p + 8 + n]; p += 8 + n; continue
        if magic != b'bvx2': raise ValueError(f'lzfse: block {magic!r}')
        raw, a, c, d = struct.unpack_from('<IQQQ', b, p + 4); g = lambda v, at, n: v >> at & ((1 << n) - 1); size = g(d, 0, 32)
        nlit, litbytes, nmatch, litbits = g(a, 0, 20), g(a, 20, 20), g(a, 40, 20), g(a, 60, 3) - 7; ls = [g(c, 10 * i, 10) for i in range(4)]; lmdbytes, lmdbits = g(c, 40, 20), g(c, 60, 3) - 7
        S = [g(d, 32, 10), g(d, 42, 10), g(d, 52, 10)]; v = int.from_bytes(b[p + 32:p + size], 'little'); fr = []
        for _ in range(360 if size > 32 else 0):
            n = NB[v & 31]; fr.append(8 + (v >> 4 & 15) if n == 8 else 24 + (v >> 4 & 1023) if n == 14 else FV[v & 31]); v >>= n
        fr = fr or [0] * 360; p += size; r = Bits(b[p:p + litbytes], litbits); p += litbytes; t = states(1024, fr[104:]); lit = bytearray()
        for i in range(nlit): k, dl, sym = t[ls[i & 3]]; ls[i & 3] = dl + r.pull(k); lit.append(sym)
        r = Bits(b[p:p + lmdbytes], lmdbits); p += lmdbytes; T = [(states(64, fr[:20]), LX, bases(LX)), (states(64, fr[20:40]), MX, bases(MX)), (states(256, fr[40:104]), DX, bases(DX))]; at = dist = 0; end = len(out) + raw
        for _ in range(nmatch):
            x = []
            for i, (t, extra, base) in enumerate(T): k, dl, sym = t[S[i]]; S[i] = dl + r.pull(k); x.append(base[sym] + r.pull(extra[sym]))
            out += lit[at:at + x[0]]; at += x[0]; dist = x[2] or dist
            if x[1] and not 0 < dist <= len(out): raise ValueError('lzfse: bad distance')
            for _ in range(x[1]): out.append(out[-dist])
        out += lit[at:at + end - len(out)]
        if len(out) != end: raise ValueError('lzfse: wrong length')
# ---- the tree
def payload(b):                                                               # an Image4 payload: a DER sequence of a mark, a type, a version and the data
    def der(p):
        t, n = b[p], b[p + 1]; p += 2
        if n & 128: k = n & 127; n = int.from_bytes(b[p:p + k], 'big'); p += k
        return t, p, n
    _, p, n = der(0); end = p + n
    while p < end:
        t, a, n = der(p); p = a + n
        if t == 4: d = b[a:p]; return unlzfse(d) if d[:3] == b'bvx' else d
    raise ValueError('no data in the device tree file')
def tree(b):
    def node(p):
        np, nc = struct.unpack_from('<II', b, p); p += 8; d = {}; c = []
        for _ in range(np): k = b[p:p + 32].split(b'\0')[0].decode(); n = struct.unpack_from('<I', b, p + 32)[0] & 0x7fffffff; p += 36; d[k] = b[p:p + n]; p += (n + 3) & ~3
        for _ in range(nc): x, p = node(p); c.append(x)
        return (d, c), p
    return node(0)[0]
def find(t, name): return t if t[0].get('name', b'').rstrip(b'\0') == name.encode() else next((r for c in t[1] if (r := find(c, name))), None)
def read(where, board=''):
    z = where if isinstance(where, remote.Zip) else remote.Zip(where); n = [x for x in z.files if re.search(r'all_flash/DeviceTree\.' + (re.escape(board) + 'ap' if board else r'\w+') + r'\.im4p$', x, re.I)]
    if len(n) != 1: raise SystemExit(f'which device tree? {n}')
    return tree(payload(z.read(n[0])))
if __name__ == '__main__':
    if len(sys.argv) != 2: sys.exit(__doc__)
    def show(t, d=0):
        print('  ' * d + (t[0].get('name') or b'?').rstrip(b'\0').decode('latin1'))
        for k, v in t[0].items(): print('  ' * d + f'  {k} = {v[:64].hex()}')
        for c in t[1]: show(c, d + 1)
    show(read(sys.argv[1]))
