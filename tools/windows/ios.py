# What the `ios` command does otherwise on Windows: read by it last, in place of the functions of the same names there.
import ctypes as C, ctypes.wintypes as W
R = R.replace('\\', '/'); DATA = DATA.replace('\\', '/'); HOME = DATA + '/devices'; CACHE = R + '/build' if DATA == R else DATA + '/cache'
BIN = os.environ.get('IOSRUN_BIN') or R + '/build/win'; VIEW = BIN + '/view.exe'; APP = R + '/build/app/vphone.exe'; HIDDEN = 0x08000000; LOW = 0x4000                      # no console window; after the PC's other programs
os.environ['PATH'] = os.pathsep.join([R + '/third/win/llvm/bin', R + '/third/win/qt/bin', os.environ['PATH']])
for o in (sys.stdout, sys.stderr): o.reconfigure(encoding='utf8', errors='replace')
_open = open
def open(f, mode='r', *a, **k): return _open(f, mode, *a, **k) if 'b' in mode or 'encoding' in k else _open(f, mode, *a, encoding='utf8', **k)
_system = system
def system(x): return _system(x).replace('\\', '/')

# ---- processes: Windows has no /proc, so a program's command line and variables are read out of it
K = C.WinDLL('kernel32', use_last_error=True); N = C.WinDLL('ntdll'); A = C.WinDLL('psapi')
K.OpenProcess.restype = W.HANDLE; K.OpenProcess.argtypes = [W.DWORD, W.BOOL, W.DWORD]; K.CloseHandle.argtypes = [W.HANDLE]; K.TerminateProcess.argtypes = [W.HANDLE, W.UINT]
K.QueryFullProcessImageNameW.argtypes = [W.HANDLE, W.DWORD, W.LPWSTR, C.POINTER(W.DWORD)]; K.ReadProcessMemory.argtypes = [W.HANDLE, C.c_void_p, C.c_void_p, C.c_size_t, C.c_void_p]
N.NtQueryInformationProcess.argtypes = [W.HANDLE, C.c_int, C.c_void_p, W.ULONG, C.c_void_p]; K.WaitForSingleObject.argtypes = [W.HANDLE, W.DWORD]
class Counters(C.Structure): _fields_ = [('cb', W.DWORD), ('faults', W.DWORD)] + [(n, C.c_size_t) for n in ('peak', 'set', 'a', 'b', 'c', 'd', 'commit', 'peakcommit', 'reserved', 'own')] + [('shared', C.c_uint64)]
A.GetProcessMemoryInfo.argtypes = [W.HANDLE, C.POINTER(Counters), W.DWORD]
def look(p, all=True):
    """(command line, variables, bytes of its own in RAM, bytes it shares) of a running engine, else None."""
    h = K.OpenProcess(0x101410 if all else 0x101000, False, p)                    # to wait for, ask, read
    if not h: return None
    try:
        b = C.create_unicode_buffer(4096); n = W.DWORD(4096)
        if not K.QueryFullProcessImageNameW(h, 0, b, C.byref(n)) or os.path.basename(b.value).lower() != 'iosrun.exe' or not K.WaitForSingleObject(h, 0): return None
        if not all: return '', {}, 0, 0
        i = (C.c_uint64 * 6)()
        if N.NtQueryInformationProcess(h, 0, i, 48, None): return None
        def read(at, n): x = C.create_string_buffer(n); return x.raw if K.ReadProcessMemory(h, at, x, n, None) else b'\0' * n
        word = lambda at: int.from_bytes(read(at, 8), 'little'); q = word(i[1] + 0x20); size = word(q + 0x3f0); n = int.from_bytes(read(q + 0x70, 2), 'little')
        line = read(word(q + 0x78), n).decode('utf-16le', 'replace') if n else ''; env = read(word(q + 0x80), size).decode('utf-16le', 'replace') if 0 < size < 1 << 20 else ''
        m = Counters(cb=C.sizeof(Counters)); A.GetProcessMemoryInfo(h, C.byref(m), m.cb); return line, dict(x.split('=', 1) for x in env.split('\0') if '=' in x[1:]), m.own, m.shared
    finally: K.CloseHandle(h)
def unix(p): p = os.path.realpath(p).replace('\\', '/'); return '/' + p[0].lower() + p[2:]                                       # as the engine writes a path
def engines(d):                                                                 # the programs of the phone in folder d
    a = (W.DWORD * 16384)(); n = W.DWORD(); A.EnumProcesses(a, C.sizeof(a), C.byref(n)); d = unix(d); r = {}
    for p in a[:n.value // 4]:
        x = p and look(p, False) and look(p)
        if x and x[1].get('IOSRUN_DEVICE', '').lower() == d.lower(): r[p] = x
    return r
def words(line): return [a or b for a, b in re.findall(r'"([^"]*)"|(\S+)', line)]
def environ(p): return (look(p) or ('', {}))[1]
def matching(pattern, d): return [p for p, x in engines(d).items() if re.search(pattern, 'iosrun ' + ' '.join(words(x[0])[1:]))]
def boot(d):                                                                    # the first process of all: its number ends the region's name
    try: p = int(open(d + '/boot').readline().strip().rsplit('-', 1)[1])
    except (OSError, IndexError, ValueError): return []
    return [p] if look(p, False) else []
def machine():
    def reg(k, n):
        try:
            with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, k) as h: return str(winreg.QueryValueEx(h, n)[0]).strip()
        except OSError: return ''
    import winreg; v = sys.getwindowsversion(); name = reg(r'SOFTWARE\Microsoft\Windows NT\CurrentVersion', 'DisplayVersion'); m = (C.c_uint64 * 8)(64); K.GlobalMemoryStatusEx(m); g = r'SYSTEM\CurrentControlSet\Control\Class\{4d36e968-e325-11ce-bfc1-08002be10318}\%04d'
    return [('System', f"Windows {'11' if v.build >= 22000 else '10'} {name}, build {v.build}"), ('Processor', reg(r'HARDWARE\DESCRIPTION\System\CentralProcessor\0', 'ProcessorNameString')),
            ('Memory', f'{m[1] / 2**30:.0f} GB, {m[2] / 2**30:.0f} GB free, {m[4] / 2**30:.0f} GB may still be promised')] + [('Graphics', reg(g % i, 'DriverDesc') + ', driver ' + reg(g % i, 'DriverVersion')) for i in range(6) if reg(g % i, 'DriverDesc')]
def memory(p): d = environ(p).get('IOSRUN_DEVICE'); x = list(engines(d[1] + ':' + d[2:]).values()) if d else []; return sum(y[2] for y in x) + max((y[3] for y in x), default=0)   # the shared region counts once
def running():
    r = {}
    for p, x in engines(D).items():
        w = words(x[0])
        if len(w) > 1: r.setdefault(re.sub('^/private', '', w[1]), p)
    return r
def inside(p): return int(environ(p).get('IOSRUN_PID', 0))
def end(p):
    h = K.OpenProcess(1, False, p)
    if not h: raise ProcessLookupError(p)
    K.TerminateProcess(h, 0x51600009); K.CloseHandle(h)                          # as the engine ends one by signal 9 (src/windows/posix/spawn.cpp)
# ---- the phone's sockets are the engine's own on Windows: view goes between
class Pipe:
    def __init__(s, path, t): s.p = subprocess.Popen([VIEW, 'relay', path], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, creationflags=HIDDEN); s.t = threading.Timer(t, s.p.kill); s.t.daemon = True; s.t.start()
    def sendall(s, b):
        try: s.p.stdin.write(b); s.p.stdin.flush()
        except OSError as e: s.end(); raise ConnectionError(e)
    def end(s):
        s.t.cancel(); s.p.kill()
        try: s.p.stdin.close()
        except OSError: pass                                                    # what was left to write has no reader any more: Python would say so in the middle of our own lines
    def makefile(s, *a, **k): return s.p.stdout
    def close(s): pass                                                          # the answer is still being read
class Phone(http.client.HTTPConnection):
    def __init__(s, t=15): super().__init__('localhost', timeout=t)
    def connect(s): s.sock = Pipe(D + '/vsock.1339', s.timeout)
    def getresponse(s):
        try: r = super().getresponse(); b = r.read()
        finally: s.sock and s.sock.end()
        r.read = lambda: b; return r
def spawn(cmd, low=0, **k):                                                            # goes on when this command and its console have ended
    for free in (0x01000000, 0):                                                # out of the caller's job, where that is allowed
        try: return subprocess.Popen(cmd, stdin=subprocess.DEVNULL, creationflags=HIDDEN | 0x200 | free | low, **k)
        except PermissionError: pass
    die('Windows does not let the program start')
QUIET = dict.fromkeys(('DISABLE_VULKAN_OBS_CAPTURE', 'DISABLE_VULKAN_OW_OBS_CAPTURE_V2', 'DISABLE_VULKAN_OW_OVERLAY_LAYER_V2', 'DISABLE_RTSS_LAYER', 'DISABLE_VK_LAYER_VALVE_steam_overlay_1'), '1')      # game recorders and overlays, which Windows loads into every program that uses Vulkan. A phone draws without a window
def engine():
    for f in (D + '/boot', D + '/data/var/run/syslog'):
        try: os.unlink(f)
        except FileNotFoundError: pass
    _open(LOG, 'wb').close(); m = (C.c_uint64 * 8)(64); K.GlobalMemoryStatusEx(m); d = unix(D)
    e = {**os.environ, **QUIET, 'IOSRUN_DEVICE': d, 'IOSRUN_SYSTEM': unix(S), 'IOSRUN_LOG': d + '/run.log', 'IOSRUN_GENTLE': '1', 'IOSRUN_MEMORY': os.environ.get('MEM') or str((m[1] >> 30) * 3 // 4)}
    with _open(D + '/start.log', 'wb') as f: spawn([BIN + '/iosrun.exe', '/sbin/launchd'], cwd=R, env=e, stdout=f, stderr=subprocess.STDOUT, low=LOW)      # until it has started (gentle in src/windows/posix/spawn.cpp)
def look_app(*a): spawn([APP, *a], env={**{k: v for k, v in os.environ.items() if not k.startswith('IOSRUN_')}, 'VPHONE_HOME': R}, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
def show(): look_app('--phone', os.path.basename(D))
def apps_window(): look_app()
def screen(): return os.path.exists(APP) or print('the app is not built (tools/windows/build.sh app): the phone starts without a window', file=sys.stderr)
# ---- the system's code, translated once for all programs (src/aot.cpp; aot.sh does the same on Linux)
def image(notes=None):
    """Makes systems/X/aot/system.a64. notes: a folder with what a phone started with IOSRUN_TRAIN=folder has noted; without it: from the list there is."""
    import array, collections
    d = S + '/aot'; os.makedirs(d, exist_ok=True)
    if notes:
        n = collections.Counter()
        for x in os.listdir(notes):
            if not x.endswith('.new'): b = array.array('Q', _open(f'{notes}/{x}', 'rb').read()); n.update(set(b))
        l = sorted(n, key=lambda k: (-min(n[k], 20) // 4, k & 0xffffffffffff)); _open(d + '/list', 'wb').write(array.array('Q', l).tobytes())
    for x in glob.glob(d + '/system.a64*') + glob.glob(d + '/made-by'):
        try: os.unlink(x)
        except OSError: pass                                                    # a phone still has it
    e = {**{k: v for k, v in os.environ.items() if k not in ('IOSRUN_DEVICE', 'IOSRUN_TRAIN')}, 'IOSRUN_SYSTEM': unix(S), 'IOSRUN_AOT_BUILD': unix(d + '/list')}
    r = subprocess.run([BIN + '/iosrun.exe', '/bin/df'], cwd=R, env=e, stdin=subprocess.DEVNULL, capture_output=True, text=True, errors='replace', creationflags=HIDDEN | LOW); said = [x for x in (r.stdout + r.stderr).splitlines() if ' blocks' in x or 'rror' in x]     # (not df's own "512-blocks")
    if not os.path.exists(d + '/system.a64'): print('\n'.join(said) or f'ended with {r.returncode:x}', file=sys.stderr); return False
    open(d + '/made-by', 'w').write(hashlib.sha256(_open(BIN + '/iosrun.exe', 'rb').read()).hexdigest()); print('\n'.join(said)); return True
def current():
    f = S + '/aot/made-by'
    if not os.path.exists(S + '/aot/list') or os.path.exists(S + '/aot/system.a64') and os.path.exists(f) and open(f).read().strip() == hashlib.sha256(_open(BIN + '/iosrun.exe', 'rb').read()).hexdigest(): return
    if any(y['on'] and system(y) == S for y in devices()): return               # another phone uses the one there is
    print('Getting iOS ready for this version of the program', flush=True); image() or print('ios: that failed: the phone will be slow', file=sys.stderr)
def clock():
    """The phone keeps this computer's time zone. Links on its disk are of the kind that only view makes."""
    b = C.create_unicode_buffer(128); e = C.c_int(0)
    try: C.CDLL('icu.dll').ucal_getDefaultTimeZone(b, 128, C.byref(e))
    except (OSError, AttributeError): return
    t = D + '/data/var/db/timezone'; at = lambda p: subprocess.run([VIEW, 'links', p], capture_output=True, text=True, creationflags=HIDDEN).stdout.strip(); newer = at(t + '/tz_latest')
    own = D + '/data' + newer + '/zoneinfo/' if newer else S + '/sys/usr/share/zoneinfo.default/'; to = '/var/db/timezone/zoneinfo/' + b.value
    if e.value > 0 or not b.value or not os.path.exists(own + b.value) or at(t + '/localtime') == to: return
    if subprocess.run([VIEW, 'link', to, t + '/localtime'], creationflags=HIDDEN).returncode: print('ios: the time zone stays as it was', file=sys.stderr)
def autolock(seconds):
    n = f'autolock-{time.time_ns()}'; t = f'{D}/data/var/{n}'; shutil.copyfile(R + '/tools/autolock/autolock', t)
    try: return not subprocess.run([VIEW, 'in', 'SpringBoard', '/var/' + n, str(seconds)], cwd=R, capture_output=True, creationflags=HIDDEN, env={**os.environ, 'IOSRUN_DEVICE': unix(D), 'IOSRUN_SYSTEM': unix(S), 'IOSRUN_LOG': unix(D) + '/run.log'}).returncode
    finally: os.unlink(t)
# ---- a phone's disk as a whole: view knows the owners, rights and links that lie beside its files, and never follows a link
def disk(*a):
    x = subprocess.run([VIEW, *a], capture_output=True, text=True, errors='replace', creationflags=HIDDEN)
    if x.returncode: raise OSError((x.stderr or x.stdout).strip()[-300:] or 'it ended with %d' % x.returncode)
def clone(a, b):                                                                # tells how far it is, for the app
    p = subprocess.Popen([VIEW, 'copy', a, b, 'say'], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', creationflags=HIDDEN); bad = []; tty = sys.stdout.isatty()
    for l in p.stdout:
        if not l.strip().endswith(' %'): bad.append(l)
        elif COURSE: COURSE.at(int(l.split()[0]))
        else: print(f'\r  Copying its files: {l.strip()} ' if tty else '  Copying its files: ' + l.strip(), end='' if tty else '\n', flush=True)
    if tty and not COURSE: print('\r' + ' ' * 40 + '\r', end='')
    if p.wait(): raise OSError(''.join(bad).strip()[-300:] or 'it ended with %d' % p.returncode)
def wipe(d): disk('erase', d)
def erase(d):
    d = os.path.realpath(d).replace('\\', '/')
    if os.path.dirname(d).lower() != os.path.realpath(HOME).replace('\\', '/').lower(): die('not a phone: ' + d)
    g = f'{HOME}/.gone-{os.getpid()}'
    try: os.rename(d, g); wipe(g)                                       # out of sight first: it takes some seconds
    except OSError as e: die(f'it could not be deleted whole: {e}')
def translate(notes): image(notes)
def calm(least, most):                                                          # as in ios, from the processor time of each program of the phone
    def used():
        r = {}; t = (C.c_uint64 * 4)()
        for p in engines(D):
            h = K.OpenProcess(0x1000, False, p)
            if h: r[p] = sum(t[2:]) / 1e7 if K.GetProcessTimes(W.HANDLE(h), C.byref(t), C.byref(t, 8), C.byref(t, 16), C.byref(t, 24)) else 0; K.CloseHandle(h)
        return r
    t = time.monotonic(); quiet = 0; u = used()
    while time.monotonic() - t < most:
        time.sleep(2); v = used(); quiet = quiet + 1 if sum(x - u.get(p, 0) for p, x in v.items()) < .7 else 0; u = v
        if time.monotonic() - t > least and quiet >= 5: return
# ---- a project folder: there is no xtool for Windows, so Swift for Windows builds it (tools/windows/project.py)
sys.path.insert(0, R + '/tools/windows'); import project
try: SWIFT = os.path.dirname(project.swift()[0]).replace('\\', '/'); os.environ['PATH'] += os.pathsep + SWIFT      # dsymutil
except project.Failed: SWIFT = None
def build(p, release):
    try: return project.build(p.replace('\\', '/'), release, DATA + '/sdk', R + '/build/macros/OpenAppleMacrosServer.exe')
    except project.Failed as x: die(str(x))
# ---- the debugger: Swift's where that is installed, else LLVM's own lldb, which knows no Swift. It speaks to a port of this computer only, view passes it on to the phone's socket
def sdk(what):
    b = DATA + '/sdk/ios.artifactbundle'; k = b + '/iPhoneOS.sdk'; own = os.path.realpath(what).replace('\\', '/') + '/.build/arm64-apple-ios/debug'
    if not SWIFT or not os.path.isdir(k): return []
    made = glob.glob(what + '/xtool/*.app/Info.plist') or glob.glob(what + '/Info.plist'); all = glob.glob(DATA + '/sdk/modules/*/'); v = plistlib.load(open(made[0], 'rb')).get('MinimumOSVersion') if made else os.path.basename(max(all, key=os.path.getmtime)[:-1]) if all else ''
    done = f'{DATA}/sdk/lldb/{v}'                                                    # what the app's build made of Apple's interfaces, by plain names: lldb ends at a check of its own when it compiles Swift's
    for x in sorted(glob.glob(f'{DATA}/sdk/modules/{v}/*.swiftmodule'), key=os.path.getmtime):
        o = f'{done}/{os.path.basename(x).rsplit("-", 1)[0]}.swiftmodule/arm64-apple-ios.swiftmodule'
        if not os.path.exists(o) or os.path.getmtime(o) != os.path.getmtime(x): os.makedirs(os.path.dirname(o), exist_ok=True); shutil.copy2(x, o)
    return ['settings set target.experimental.swift-allow-explicit-modules false', f'settings set symbols.clang-modules-cache-path "{DATA}/sdk/modules/{v}"', f'settings set target.sdk-path "{k}"', 'settings set target.swift-module-search-paths ' + ' '.join(f'"{x}"' for x in (done, k + '/usr/lib/swift', b + '/swift/iphoneos', own) if os.path.isdir(x)), f'settings set target.swift-framework-search-paths "{k}/System/Library/Frameworks"']
def lldb():
    if SWIFT and os.path.exists(SWIFT + '/lldb.exe'): return SWIFT + '/lldb.exe', project.swift()[1]
    p = R + '/third/win/llvm/bin/lldb.exe'
    return (p, dict(os.environ)) if os.path.exists(p) else die('the debugger comes with Swift for Windows, which is not installed (docs/WINDOWS.md, Project folders)')
def join(p):
    if subprocess.run([VIEW, 'join', str(p), environ(p).get('IOSRUN_PROCS', '0')], creationflags=HIDDEN).returncode and not look(p, False): raise ProcessLookupError(p)
def converse(name, sock, local, dsym, what, more):
    import socket
    l = socket.create_server(('127.0.0.1', 0)); exe, env = lldb(); c = [exe, '-Q']
    def carry():
        s, _ = l.accept(); l.close(); s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1); p = subprocess.Popen([VIEW, 'relay', sock], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, bufsize=0, creationflags=HIDDEN | 0x200)      # Ctrl-C is for lldb
        def back():
            while b := p.stdout.read(65536): s.sendall(b)
            s.shutdown(socket.SHUT_RDWR)
        threading.Thread(target=back, daemon=True).start()
        try:
            while b := s.recv(65536): p.stdin.write(b)
        except OSError: pass
        p.kill()
    threading.Thread(target=carry, daemon=True).start()                          # the pieces it reads: 512 bytes each otherwise, and some 18000 of them until it is there. Larger than a page of iOS and `p` fails
    for x in ('settings set target.process.memory-cache-line-size 16384', 'settings set target.preload-symbols false', 'settings set symbols.enable-external-lookup false', *sdk(what), f'target create "{local}"' if local else '', f'target symbols add "{dsym}"' if dsym else '', f'process connect --plugin gdb-remote connect://127.0.0.1:{l.getsockname()[1]}'): c += ['-o', x] if x else []
    signal.signal(signal.SIGINT, signal.SIG_IGN); return subprocess.run(c + more, env=env).returncode
def window(args):
    subprocess.Popen(['cmd', '/c', subprocess.list2cmdline([sys.executable, '-X', 'utf8', R + '/ios', '-d', os.path.basename(D), *args]) + ' || pause'], creationflags=0x10, cwd=R); print('the debugger opens in a window of its own')
