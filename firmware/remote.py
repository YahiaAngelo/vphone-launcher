#!/usr/bin/env python3
"""remote.py: files out of an archive (.ipsw, a zip) that lies on Apple's server or on this computer, without the rest of it.

    remote.py list URL|FILE
    remote.py get URL|FILE NAME OUT      a file that is there in part goes on where it stopped"""
import http.client, os, struct, sys, time, urllib.parse, zlib
AGENT = {'User-Agent': 'Mozilla/5.0 (X11; Linux x86_64)'}; TRIES = 8
class Source:
    """Bytes of a URL or a file, by position."""
    def __init__(s, where):
        s.where = where; s.url = urllib.parse.urlsplit(where) if where.startswith(('http://', 'https://')) else None; s.c = None
        if s.url: r = s.ask(0, 0); s.size = int(r.getheader('Content-Range').rsplit('/', 1)[1]); r.read()
        else: s.f = open(where, 'rb'); s.size = os.fstat(s.f.fileno()).st_size
    def ask(s, a, b):                                                          # both ends included
        for i in range(TRIES):
            try:
                if not s.c: s.c = (http.client.HTTPSConnection if s.url.scheme == 'https' else http.client.HTTPConnection)(s.url.netloc, timeout=30)
                s.c.request('GET', s.url.path + ('?' + s.url.query if s.url.query else ''), headers={**AGENT, 'Range': f'bytes={a}-{b}'}); r = s.c.getresponse()
                if r.status == 206: return r
                if r.status in (301, 302, 303, 307, 308): r.read(); s.c.close(); s.c = None; s.url = urllib.parse.urlsplit(urllib.parse.urljoin(s.url.geturl(), r.getheader('Location'))); continue
                if r.status < 500: raise SystemExit(f'the server answers {r.status} {r.reason} for {s.where}')
            except (OSError, http.client.HTTPException) as e:
                if i == TRIES - 1: raise SystemExit(f'no connection to {s.url.netloc}: {e}')
            s.c and s.c.close(); s.c = None; time.sleep(min(30, 2 ** i))
        raise SystemExit(f'{s.url.netloc} does not answer')
    def read(s, a, n):
        n = max(0, min(n, s.size - a)); return b'' if not n else b''.join(s.pieces(a, n))
    def pieces(s, a, n):                                                       # goes on after a broken connection
        end = a + n; bad = 0
        while a < end:
            if not s.url: s.f.seek(a); x = s.f.read(min(1 << 20, end - a)); a += len(x); yield x; continue
            r = s.ask(a, end - 1); start = a
            try:
                while x := r.read(1 << 20): a += len(x); yield x
            except (OSError, http.client.HTTPException): pass
            if a < end:
                s.c and s.c.close(); s.c = None; bad = 0 if a > start else bad + 1
                if bad > TRIES: raise SystemExit('the download stops again and again')
class Zip:
    """Its files: {name: (position of the local header, size in the archive, real size, method, crc)}."""
    def __init__(s, where):
        s.src = Source(where); t = s.src.read(max(0, s.src.size - 70000), 70000); i = t.rfind(b'PK\5\6')
        if i < 0: raise SystemExit(f'{where} is not an archive')
        n, size, at = struct.unpack_from('<HII', t, i + 10); j = t.rfind(b'PK\6\7', 0, i)
        if j >= 0: z = s.src.read(struct.unpack_from('<Q', t, j + 8)[0], 56); n, size, at = struct.unpack_from('<QQQ', z, 32)
        d = s.src.read(at, size); s.files = {}; p = 0
        for _ in range(n):
            m, crc, cs, us, nl, xl, cl = struct.unpack_from('<H4xIIIHHH', d, p + 10); lo = struct.unpack_from('<I', d, p + 42)[0]; name = d[p + 46:p + 46 + nl].decode(); x = d[p + 46 + nl:p + 46 + nl + xl]; q = 0
            while q + 4 <= len(x):
                k, l = struct.unpack_from('<HH', x, q)
                if k == 1:
                    v = list(struct.unpack_from('<%dQ' % (l // 8), x, q + 4))
                    if us == 0xffffffff: us = v.pop(0)
                    if cs == 0xffffffff: cs = v.pop(0)
                    if lo == 0xffffffff: lo = v.pop(0)
                q += 4 + l
            s.files[name] = (lo, cs, us, m, crc); p += 46 + nl + xl + cl
    def start(s, name): lo = s.files[name][0]; h = s.src.read(lo, 30); return lo + 30 + sum(struct.unpack_from('<HH', h, 26))
    def head(s, name, n): return s.src.read(s.start(name), n)                    # of a file that lies there as it is
    def read(s, name):
        _, cs, us, m, _ = s.files[name]; d = s.src.read(s.start(name), cs); return d if m == 0 else zlib.decompress(d, -15)
    def save(s, name, out, told=lambda done, size: None):
        """Into the file OUT; a part of it, OUT.part, goes on where it stopped. The checksum is checked."""
        _, cs, us, m, crc = s.files[name]; part = out + '.part'
        if os.path.exists(out) and os.path.getsize(out) == us: return
        if m != 0: open(part, 'wb').write(s.read(name)); os.replace(part, out); return
        have = os.path.getsize(part) if os.path.exists(part) else 0; c = 0
        if have > us: have = 0
        with open(part, 'r+b' if have else 'wb') as f:
            left = have
            while left: x = f.read(min(1 << 22, left)); c = zlib.crc32(x, c); left -= len(x)
            f.truncate(have); at = s.start(name)
            for x in s.src.pieces(at + have, us - have): f.write(x); c = zlib.crc32(x, c); have += len(x); told(have, us)
        if c != crc: os.unlink(part); raise SystemExit(f'{name} arrived damaged; start again')
        os.replace(part, out)
if __name__ == '__main__':
    a = sys.argv[1:]
    if a[:1] == ['list'] and len(a) == 2:
        for n, f in Zip(a[1]).files.items(): print(f'{f[2]:12} {n}')
    elif a[:1] == ['get'] and len(a) == 4:
        last = [0]
        def told(d, n):
            if time.time() - last[0] > 1: last[0] = time.time(); print(f'\r{d / 1e9:.2f} of {n / 1e9:.2f} GB', end='', flush=True)
        Zip(a[1]).save(a[2], a[3], told); print()
    else: sys.exit(__doc__)
