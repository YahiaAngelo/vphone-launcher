#!/usr/bin/env python3
"""send.py PART PARTS TARGET=FOLDER[!SKIP,SKIP]...: writes folders to the standard output for tools/windows/unpack.cpp, which makes them on Windows: owners, rights, links and times
stay. Run in WSL on a mounted image or a folder there (development only: `ios setup` uses apple.cpp). Files are divided among PARTS senders at once; PART "end" sends what has to come last."""
import os, stat, struct, sys, zlib
out = sys.stdout.buffer; part = sys.argv[1]; parts = int(sys.argv[2]); bad = 0; seen = {}
def rec(kind, st, path, link=b'', size=0): path = os.fsencode(path); out.write(struct.pack('<cIIIqqII', kind, st.st_mode & 0o7777, st.st_uid, st.st_gid, st.st_mtime_ns, size, len(path), len(link)) + path + link)
def data(p, st):
    for turn in range(5):                                                         # the reader of Apple's file system fails now and then when many read at once
        try:
            with open(p, 'rb') as f: b = f.read() if st.st_size < 64 << 20 else None
            if b is None or len(b) == st.st_size: return b
        except OSError as e: err = e
    raise OSError('cannot be read')
def tree(a, t, skip, rel=''):
    global bad
    here = os.lstat(a)
    if part != 'end' and part == '0': rec(b'd', here, t)
    for e in sorted(os.scandir(a), key=lambda e: e.name):
        r = rel + e.name; st = e.stat(follow_symlinks=False); to = t + '/' + e.name
        if r in skip: continue
        if e.is_symlink():
            if part == '0': rec(b'l', st, to, os.fsencode(os.readlink(e.path)))
        elif stat.S_ISDIR(st.st_mode): tree(e.path, to, skip, r + '/')
        elif stat.S_ISREG(st.st_mode):
            one = st.st_nlink > 1 and (st.st_dev, st.st_ino)
            if one and one in seen:
                if part == 'end': rec(b'h', st, to, os.fsencode(seen[one]))
                continue
            if one: seen[one] = to
            if part == 'end' or zlib.crc32(to.encode()) % parts != int(part): continue
            try: b = data(e.path, st)
            except OSError as x: bad += 1; print('failed:', e.path, x, file=sys.stderr); continue
            rec(b'f', st, to, size=st.st_size)
            if b is not None: out.write(b)
            else:
                with open(e.path, 'rb') as f:
                    n = 0
                    while x := f.read(1 << 20): out.write(x); n += len(x)
                    if n != st.st_size: sys.exit(f'{e.path}: {n} bytes instead of {st.st_size}')
    if part == 'end': rec(b'D', here, t)                                          # its rights and time, when all is in it
for x in sys.argv[3:]: t, a = x.split('=', 1); a, _, s = a.partition('!'); tree(a, t, set(s.split(',')))
rec(b'.', os.lstat('/'), 'end'); out.flush(); sys.exit(bad > 0)
