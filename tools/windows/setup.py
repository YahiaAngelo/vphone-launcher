# What firmware/setup.py does otherwise on Windows: read by it last, in place of the functions of the same names there. The images are not mounted: apple.exe reads them, unpack.exe makes the files.
import ctypes as C, struct, threading
R = R.replace('\\', '/'); F = R + '/firmware'; SYS = SYS.replace('\\', '/'); KEEP = SYS + '/.download'; BIN = os.environ.get('IOSRUN_BIN') or R + '/build/win'; HIDDEN = 0x08000000
PROGRAMS = 'build/win/iosrun.exe', 'build/win/view.exe', 'build/win/apple.exe', 'build/win/unpack.exe'
def view(*a):
    x = subprocess.run([BIN + '/view.exe', *a], capture_output=True, text=True, errors='replace', creationflags=HIDDEN)
    if x.returncode: die((x.stderr or x.stdout).strip()[-300:] or 'view failed')
def forget(d):
    if os.path.lexists(d): view('erase', d)
def own_case(d):                                                               # an empty folder that keeps upper and lower case apart, as all that will be made in it
    k = C.WinDLL('kernel32'); k.CreateFileW.restype = C.c_void_p; h = C.c_void_p(k.CreateFileW(C.c_wchar_p(d), 0x100100, 7, None, 3, 0x02000000, None)); io = (C.c_uint64 * 2)()
    if h.value in (None, C.c_void_p(-1).value): return False
    ok = C.WinDLL('ntdll').NtSetInformationFile(h, io, C.byref(C.c_ulong(1)), 4, 71) >= 0; k.CloseHandle(h); return ok
def shares():
    t = tempfile.mkdtemp(dir=SYS)
    try:
        if not own_case(t): raise OSError
        for n in 'aA': open(f'{t}/{n}', 'w').close()
        if len(os.listdir(t)) != 2: raise OSError
        rights(t, {'a': (0o640, 501, 501)}); return False
    except (OSError, SystemExit): die(f"the disk with {SYS} cannot hold an iPhone's files: it has to be an NTFS one that can keep upper and lower case apart (Windows 10 or newer)")
    finally: shutil.rmtree(t, ignore_errors=True)
def record(kind, path, mode=0, uid=0, gid=0, when=0): p = path.encode(); return struct.pack('<cIIIqqII', kind, mode, uid, gid, when, 0, len(p), 0) + p
def rights(root, what):
    """{path below root: (rights, owner, group)} for files and folders that are there."""
    b = b''.join(record(b'D', p, *x, os.stat(f'{root}/{p}').st_mtime_ns) for p, x in what.items()) + record(b'.', 'end')
    x = subprocess.run([BIN + '/unpack.exe', root], input=b, capture_output=True, creationflags=HIDDEN)
    if x.returncode: die(x.stderr.decode(errors='replace').strip()[-300:])
def unpack(to, images, parts):
    """images: [(image, key, [what, ...])] into the folder TO, by several programs at once; what: see apple.cpp."""
    def one(i, part):
        img, k, what = i; a = subprocess.Popen([BIN + '/apple.exe', img, k, str(part), str(parts), *what], stdout=subprocess.PIPE, stderr=subprocess.PIPE, creationflags=HIDDEN)
        u = subprocess.Popen([BIN + '/unpack.exe', to], stdin=a.stdout, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, creationflags=HIDDEN); a.stdout.close(); said = []
        t = threading.Thread(target=lambda: said.append(a.stderr.read())); t.start(); o = u.communicate()[0]; t.join()
        if a.wait() or u.returncode: bad.append((said[0] + o).decode(errors='replace').strip()[-600:])
    bad = []; free = shutil.disk_usage(to).free; last = time.time()
    for i in images:
        for turn in (range(parts), [f'end{p}' for p in range(parts)]):                                     # rights and times of folders when all is in them
            t = [threading.Thread(target=one, args=(i, p)) for p in turn]; [x.start() for x in t]
            while any(x.is_alive() for x in t):
                time.sleep(.2)
                if time.time() - last > (1 if sys.stdout.isatty() else 5): last = time.time(); print(f'{chr(13) if sys.stdout.isatty() else ""}  about {max(0, free - shutil.disk_usage(to).free) / 1e9:.1f} GB', end='' if sys.stdout.isatty() else '\n', flush=True)
            if bad: die('the system could not be copied whole: ' + bad[0])
    if sys.stdout.isatty(): print()
def unlock(name, where, folder): return (where, key(BIN + '/apple.exe', name, where, f'{folder}/{name}.pem') if '.aea' in where or '@' in where else '-')
def folder(where, path, to):
    with tempfile.TemporaryDirectory() as t: os.makedirs(to); unpack(os.path.dirname(to), [(*unlock('macOS', where, t), [os.path.basename(to) + '=' + path])], 1)
def place(out, where, like):
    os.makedirs(out); cache = 'System/Library/Caches/com.apple.dyld'
    if not own_case(out): die(f'{out}: Windows cannot keep upper and lower case apart there')
    with tempfile.TemporaryDirectory() as t:                                     # what is left out: see firmware/system.py
        a = [unlock(n, where[r], t) for n, r in (('system', 'OS'), ('library', 'Cryptex1,SystemOS'), ('apps', 'Cryptex1,AppOS'))]
        unpack(out, [(*a[1], ['sys/System/Cryptexes/OS=!' + cache, f'dsc={cache}!*.atlas,*.symbols']), (*a[2], ['sys/System/Cryptexes/App=']), (*a[0], ['sys=!usr/standalone/update/ramdisk,private/var,System/Cryptexes', 'fresh=private/var'])], min(8, os.cpu_count() or 4))
    for p in ('sys/private/var', 'sys/System/Cryptexes/OS/' + cache, 'sys/' + cache): os.makedirs(out + '/' + p, exist_ok=True)
def finish(s, h, d, devices):                                                  # as firmware/finish.sh; the translated code is made at the first start
    own = {}; copy = lambda a, p, mode: (shutil.copyfile(a, f'{s}/{p}'), own.__setitem__(p, (mode, 0, 0)))
    for n in os.listdir(h):
        if n == 'vphoned': copy(f'{h}/{n}', 'sys/usr/bin/vphoned', 0o755)
        elif n != 'vphoned.plist': copy(f'{h}/{n}', 'sys/usr/lib/' + n, 0o644)
    to = 'sys/System/Library/Extensions/' + os.path.basename(d); forget(f'{s}/{to}')
    for p, _, names in os.walk(d):
        q = (to + p[len(d):]).replace('\\', '/'); os.makedirs(f'{s}/{q}'); own[q] = (0o755, 0, 0)
        for n in names: n.endswith('.bak') or copy(f'{p}/{n}', f'{q}/{n}', 0o644 if n.endswith('.plist') else 0o755)
    if devices != s + '/devices.txt': shutil.copyfile(devices, s + '/devices.txt')
    f = s + '/sys/System/Library/FeatureFlags/Domain/CoreLocation.plist'; b = open(f, 'rb').read(); x = plistlib.loads(b)     # (why: finish.sh)
    if x.get('CLAutoCohort', {}).get('Enabled', True) is not False and 'CLAutoCohort' in x: x['CLAutoCohort']['Enabled'] = False; open(f, 'wb').write(plistlib.dumps(x, fmt=plistlib.FMT_BINARY if b[:6] == b'bplist' else plistlib.FMT_XML))
    rights(s, own); py('firmware/activation.py', s + '/sys'); py('tools/services.py', s + '/sys', s + '/launchd.plist', h + '/vphoned.plist'); py('tools/trust.py', s + '/sys', s + '/trust.bin', s + '/fresh/staged_system_apps')
def newdisk(system, out):                                                      # as tools/newdata.py, whose own parts write here too; owners and rights are set at the end
    sys.path.insert(0, R + '/tools'); import newdata
    os.mkdir(out)
    if not own_case(out): die(f'{out}: Windows cannot keep upper and lower case apart there')
    own = {'': [0o755, 0, 0]}; at = lambda p: p[len(out):].strip('/').replace('\\', '/'); entry = lambda p: own.setdefault(at(p), [0o755 if os.path.isdir(p) else 0o644, 0, 0])
    os.chmod = lambda p, mode: entry(p).__setitem__(0, mode); os.setxattr = lambda p, n, v: entry(p).__setitem__(slice(1, 3), [int(x) for x in v.split()])
    os.makedirs(out + '/private/var'); os.mkdir(out + '/tmp'); os.chmod(out + '/tmp', 0o1777); open(out + '/console.log', 'w').close(); view('copy', system + '/fresh', out + '/var', 'open'); os.makedirs(out + '/var/mobile', exist_ok=True)
    os.chmod(out + '/var/mobile', 0o755); os.setxattr(out + '/var/mobile', 'user.ios', b'501 501'); newdata.user(out + '/var/keybags'); newdata.settings(out + '/var')
    for p in ('/private', '/private/var', '/console.log', '/var/keybags/backup', '/var/keybags/persona.kb', '/var/keybags/usersession.kb'): entry(out + p)
    own['var/keybags/backup'][0] = 0o700
    own['.'] = own.pop(''); rights(out, own)
