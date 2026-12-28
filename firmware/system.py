#!/usr/bin/env python3
"""system.py OUT SYSTEM OS APP [LIKE]: the system of one iOS version, copied from its mounted images: the system itself and its two "cryptexes" (OS: the shared library
cache; APP: Safari's). OUT/sys is the disk as a phone sees it, OUT/dsc the library cache, OUT/fresh what a new phone's own disk starts with (tools/newdata.py).

Apple's files stay as they are. Files with several names stay one file; owners other than root are kept as the attribute user.ios. LIKE: a system folder made earlier;
files that are the same there are shared with it on disk (btrfs), which saves space and time."""
import fcntl, os, stat, sys, threading, time
from concurrent.futures import ThreadPoolExecutor
FICLONE = 0x40049409; CACHE = 'System/Library/Caches/com.apple.dyld'
# not used here: the update ramdisk, and the cache's tables for Apple's own tools
SKIP = {'usr/standalone/update/ramdisk'}; UNUSED = ('.atlas', '.symbols')
class Copy:
    def __init__(s, pool): s.pool, s.jobs, s.links, s.mu, s.bytes, s.files, s.shared, s.bad, s.folders, s.last = pool, [], {}, threading.Lock(), 0, 0, 0, [], [], 0
    def meta(s, t, st):
        if (st.st_uid, st.st_gid) != (0, 0): os.setxattr(t, 'user.ios', b'%d %d' % (st.st_uid, st.st_gid))
        os.chmod(t, st.st_mode & 0o7777); os.utime(t, ns=(st.st_mtime_ns, st.st_mtime_ns))
    def same(s, a, b, st, quick):
        try: o = os.lstat(b)
        except OSError: return False
        if not stat.S_ISREG(o.st_mode) or o.st_size != st.st_size: return False
        if quick and o.st_mtime_ns == st.st_mtime_ns: return True
        with open(a, 'rb') as f, open(b, 'rb') as g:
            while x := f.read(1 << 20):
                if x != g.read(1 << 20): return False
        return True
    def file(s, a, t, like, st, quick):
        try:
            done = False
            if st.st_size and like and s.same(a, like, st, quick):
                with open(like, 'rb') as f, open(t, 'wb') as g:
                    try: fcntl.ioctl(g, FICLONE, f.fileno()); done = True
                    except OSError: pass
            if not done:
                with open(a, 'rb') as f, open(t, 'wb') as g:
                    n = 0
                    while x := f.read(1 << 20): g.write(x); n += len(x)
                if n != st.st_size: raise OSError('%d bytes instead of %d' % (n, st.st_size))
            s.meta(t, st)
            with s.mu:
                s.bytes += st.st_size; s.files += 1; s.shared += done
                if time.time() - s.last > 1: s.last = time.time(); print('\r  %.1f GB' % (s.bytes / 1e9), end='', flush=True) if sys.stdout.isatty() else print('  copied %d MB' % (s.bytes >> 20), flush=True)
        except OSError as e: s.bad.append((a, t, like, st, quick, e))
    def tree(s, a, t, like, skip=(), rel='', quick=True, names=lambda n: True):
        os.makedirs(t, exist_ok=True); s.folders.append((t, os.lstat(a)))
        for e in sorted(os.scandir(a), key=lambda e: e.name):
            r, st, to = rel + e.name, e.stat(follow_symlinks=False), t + '/' + e.name
            if r in skip or not names(e.name): continue
            if e.is_symlink(): os.symlink(os.readlink(e.path), to)
            elif e.is_dir(follow_symlinks=False): s.tree(e.path, to, like and like + '/' + e.name, skip, r + '/', quick, names)
            elif stat.S_ISREG(st.st_mode):
                one = st.st_nlink > 1 and (st.st_dev, st.st_ino)
                if one and one in s.links: s.jobs.append((s.links[one], to)); continue
                if one: s.links[one] = to
                s.pool.submit(s.file, e.path, to, like and like + '/' + e.name, st, quick)
def main(out, system, osx, app, like=None):
    t0 = time.time(); os.makedirs(out); L = lambda p: like and like + '/' + p
    with ThreadPoolExecutor(min(16, os.cpu_count() or 4)) as pool:
        c = Copy(pool); c.tree(system, out + '/sys', L('sys'), SKIP | {'private/var', 'System/Cryptexes'})
        for n, m in (('OS', osx), ('App', app)): c.tree(m, out + '/sys/System/Cryptexes/' + n, L('sys/System/Cryptexes/' + n), {CACHE})
        # the cryptexes also lie over the system, as links would: the cache is looked for in both places
        c.tree(osx + '/' + CACHE, out + '/dsc', L('dsc'), quick=False, names=lambda n: not n.endswith(UNUSED)); c.tree(system + '/private/var', out + '/fresh', None)
    # the reader of Apple's file system fails now and then when many read at once: such files again, one at a time
    for turn in range(3):
        again, c.bad = c.bad, []; [c.file(*x[:5]) for x in again]
    for a, b in c.jobs: os.link(a, b)
    for p in ('sys/private/var', 'sys/System/Cryptexes/OS/' + CACHE, 'sys/' + CACHE): os.makedirs(out + '/' + p, exist_ok=True)
    for t, st in reversed(c.folders): c.meta(t, st)
    print('\r  %d files, %d MB, %d shared, %d more names, %d s' % (c.files, c.bytes >> 20, c.shared, len(c.jobs), time.time() - t0)); [print('failed: %s: %s' % (b[0], b[5])) for b in c.bad[:20]]; return bool(c.bad)
if __name__ == '__main__': sys.exit(main(*sys.argv[1:]))
