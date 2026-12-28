#!/usr/bin/env python3
"""The iPhone SDK for Windows, out of Xcode, or out of the one that xtool made on Linux.

  python tools/windows/sdk.py add Xcode_27.2.xip          on Windows: puts it in place for `ios run PROJECT`. The file is from developer.apple.com/download/all
  python3 tools/windows/sdk.py pack iphone-sdk.tar.gz     on Linux with xtool, in place of that: one file with what building an app needs
  python tools/windows/sdk.py add iphone-sdk.tar.gz       on Windows

They hold Apple's headers and libraries: for your own computers only, never for this repository or a package."""
import collections, concurrent.futures, json, lzma, os, posixpath, re, shutil, struct, sys, tarfile, zlib
R = os.path.dirname(os.path.dirname(os.path.dirname(os.path.realpath(__file__))))
def data(): return os.path.realpath(os.environ.get('VPHONE_LAUNCHER_DATA') or (R if os.path.exists(R + '/.git') else (os.environ.get('XDG_DATA_HOME') or os.environ.get('LOCALAPPDATA') or os.path.expanduser('~/.local/share')) + '/vphone-launcher'))
def place(): return data().replace('\\', '/') + '/sdk'
def long(p): return '\\\\?\\' + os.path.abspath(p) if os.name == 'nt' else p         # paths over 260 letters
OTHER = {'macosx', 'iphonesimulator', 'appletvos', 'appletvsimulator', 'watchos', 'watchsimulator', 'xros', 'xrsimulator', 'maccatalyst', 'prebuilt-modules', 'host', 'pm', 'migrator', 'man'}

def pack(out, bundle='~/.swiftpm/swift-sdks/darwin.artifactbundle'):
    b = os.path.realpath(os.path.expanduser(bundle))
    if not os.path.exists(b + '/swift-sdk.json'): sys.exit(f'no iPhone SDK in {b}: xtool setup makes it')
    t = json.load(open(b + '/swift-sdk.json'))['targetTriples']['arm64-apple-ios']; n = 0
    with tarfile.open(out + '.part', 'w:gz', compresslevel=6) as z:
        def add(a, name, above=()):
            """Links become what they lead to: Windows makes none without a special right."""
            nonlocal n
            r = os.path.realpath(a)
            if os.path.isdir(a):
                if r in above: return
                for x in sorted(os.listdir(a)):
                    if x not in OTHER: add(a + '/' + x, name + '/' + x, above + (r,))
            elif os.path.isfile(a):
                i = tarfile.TarInfo(name); i.size = os.path.getsize(r); i.mode = 0o644; n += 1
                with open(r, 'rb') as f: z.addfile(i, f)
                if n % 2000 == 0: print(f'\r{n} files', end='', flush=True)
        add(f"{b}/{t['sdkRootPath']}", 'iPhoneOS.sdk'); add(f"{b}/{t['swiftResourcesPath']}", 'swift')
    os.replace(out + '.part', out); print(f'\r{n} files, {os.path.getsize(out) / 1e6:.0f} MB: {out}')

def content(f):
    """The files of a .xip in their order, unpacked: a xar archive with a `Content` of xz pieces, which are unpacked side by side."""
    m, n, _, toc, _, _ = struct.unpack('>4sHHQQI', f.read(28)); f.seek(n); t = zlib.decompress(f.read(toc)).decode()
    c = next(x for x in re.findall(r'<file id.*?</file>', t, re.S) if '<name>Content</name>' in x); p = n + toc + int(re.search(r'<offset>(\d+)', c)[1]); end = p + int(re.search(r'<length>(\d+)', c)[1])
    f.seek(p)
    if f.read(4) != b'pbzx': sys.exit('this .xip is packed in a way that is not known here')
    f.read(8); p += 12; todo = collections.deque()
    def piece(b): return lzma.decompress(b) if b[:6] == b'\xfd7zXZ\0' else b
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as e:
        while p < end or todo:
            while p < end and len(todo) < 2 * os.cpu_count():
                size, n = struct.unpack('>QQ', f.read(16)); b = f.read(n); p += 16 + n
                if len(b) != n: sys.exit('the .xip is not complete')
                todo.append((size, e.submit(piece, b)))
            size, r = todo.popleft(); b = r.result()
            if len(b) != size: sys.exit('the .xip is damaged')
            yield b

DEV = 'Xcode.app/Contents/Developer/'; LIB = DEV + 'Toolchains/XcodeDefault.xctoolchain/usr/lib/'
WANTED = ((DEV + 'Platforms/iPhoneOS.platform/Developer/SDKs/iPhoneOS.sdk/', 'iPhoneOS.sdk/'), (LIB + 'swift/', 'swift/'), (LIB + 'clang/', 'clang/'), (LIB + 'swift-5.5/iphoneos/', 'compat/'), (LIB + 'swift-6.2/iphoneos/', 'compat/'))      # compat: what older versions of iOS lack
def new_name(p):
    for a, b in WANTED:
        if p.startswith(a): return None if OTHER & set(p[len(a):].split('/')) else b + p[len(a):]

def from_xip(f, b):
    pieces = content(f); buf = memoryview(b''); done = 0
    def take(n, want=True):
        nonlocal buf, done
        r = []
        while n:
            if not buf:
                buf = memoryview(next(pieces)); done += 1
                if done % 20 == 0: print(f'\r{done * 16 / 1000:.1f} GB read, {len(files)} files taken', end='', flush=True)
            k = min(n, len(buf)); want and r.append(buf[:k]); buf = buf[k:]; n -= k
        return b''.join(r) if want else None
    files = set(); links = {}; same = {}; dirs = set(); jobs = collections.deque()
    def write(o, d):
        with open(o, 'wb') as w: w.write(d)
    with concurrent.futures.ThreadPoolExecutor(16) as e:
        while True:                                                                # cpio, the old kind: all numbers in octal
            h = take(76)
            if h[:6] != b'070707': sys.exit('the .xip holds something that is not known here')
            dev, ino, mode, _, _, nlink, _ = (int(h[6 + 6 * i:12 + 6 * i], 8) for i in range(7)); n, size = int(h[59:65], 8), int(h[65:76], 8)
            name = posixpath.normpath(take(n)[:-1].decode()); q = '/'.join(['Xcode.app', *name.split('/')[1:]])
            if name == 'TRAILER!!!': break
            o = new_name(q); kind = mode & 0o170000; twin = nlink > 1 and kind == 0o100000
            d = take(size, bool(o) or twin)
            if twin:                                                               # one file under several names: the first brings what is in it, the others "NULLcanary" and zeros
                same.setdefault((dev, ino), d)
                if o: links[o] = (dev, ino)
                continue
            if not o or any(x in ('', '.', '..') or '\\' in x or ':' in x for x in o.split('/')): continue
            if kind == 0o120000: links[o] = posixpath.normpath(posixpath.join(posixpath.dirname(q), d.decode()))
            elif kind == 0o100000:
                p = long(b + '/' + o); u = os.path.dirname(p)
                if u not in dirs: os.makedirs(u, exist_ok=True); dirs.add(u)
                files.add(o); jobs.append(e.submit(write, p, d))
                while len(jobs) > 2000: jobs.popleft().result()
        for j in jobs: j.result()
    for o, t in list(links.items()):
        if isinstance(t, tuple):
            p = long(b + '/' + o); os.makedirs(os.path.dirname(p), exist_ok=True); write(p, same[t]); files.add(o); del links[o]
    # Windows makes no links without a special right: each becomes what it leads to. One may lead to another
    links = {o: new_name(t + '/').rstrip('/') if new_name(t + '/') else None for o, t in links.items()}
    while True:
        left = {}
        for o, t in links.items():
            if not t or (o + '/').startswith(t + '/'): continue
            a, z = long(b + '/' + t), long(b + '/' + o)
            if any((l + '/').startswith(t + '/') or (t + '/').startswith(l + '/') for l in links if l != o) or not os.path.exists(a): left[o] = t; continue
            os.makedirs(os.path.dirname(z), exist_ok=True); shutil.copytree(a, z, dirs_exist_ok=True) if os.path.isdir(a) else shutil.copyfile(a, z)
        if len(left) == len(links): break
        links = left
    shutil.rmtree(long(b + '/clang'), ignore_errors=True); print(f'\r{len(files)} files taken' + ' ' * 30)
    if links: print(f'{len(links)} links lead nowhere, such as {next(iter(links))}')

def add(f):
    p = place(); new = p + '.new'; b = new + '/ios.artifactbundle'
    if os.path.exists(new): shutil.rmtree(long(new))
    os.makedirs(b)
    with open(f, 'rb') as x:
        if x.read(4) == b'xar!': x.seek(0); from_xip(x, b)
    if not os.path.exists(b + '/iPhoneOS.sdk'): from_tar(f, b)
    if not os.path.exists(b + '/iPhoneOS.sdk/SDKSettings.json') or not os.path.exists(b + '/swift/iphoneos'): sys.exit(f'{f} holds no iPhone SDK')
    if os.path.exists(p): shutil.rmtree(long(p))
    os.rename(new, p); print('Ready: ios run PROJECT builds with it')

def from_tar(f, b):
    with tarfile.open(f) as z:
        for i in z:                                                               # files only, and only below the two folders
            q = i.name.split('/')
            if not i.isfile() or q[0] not in ('iPhoneOS.sdk', 'swift') or any(x in ('', '.', '..') or '\\' in x or ':' in x for x in q): sys.exit(f'{f} is not a file of `sdk.py pack`: {i.name}')
            o = long(b + '/' + i.name); os.makedirs(os.path.dirname(o), exist_ok=True)
            with open(o, 'wb') as w: shutil.copyfileobj(z.extractfile(i), w)

if __name__ == '__main__':
    if len(sys.argv) < 3 or sys.argv[1] not in ('pack', 'add'): sys.exit(__doc__)
    {'pack': pack, 'add': add}[sys.argv[1]](*sys.argv[2:])
