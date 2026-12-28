"""Builds a project folder (a Swift package with an xtool.yml) into an .app on Windows, where there is no xtool: as xtool does it, by Swift for Windows,
with the iPhone SDK that tools/windows/sdk.py put in place."""
import glob, json, os, plistlib, re, shutil, subprocess, sys, winreg
class Failed(Exception): pass

def yml(text):
    """What xtool.yml can hold: names with a value, lists of values, and `extensions`, a list of such names."""
    def value(s):
        s = s.strip()
        if s[:1] in '"\'' and s[:1]: return s[1:s.index(s[0], 1)]
        s = re.sub(r'(^|\s)#.*', '', s).strip()
        if s[:1] == '[' and s[-1:] == ']': return [value(x) for x in s[1:-1].split(',') if x.strip()]
        return {'true': True, 'false': False, 'null': None, '~': None, '': None}.get(s, s)
    ls = [(len(l) - len(l.lstrip()), l.strip()) for l in text.lstrip('\ufeff').splitlines() if l.strip() and not l.strip().startswith(('#', '---'))]
    def block(i, depth):
        if ls[i][1][:2] == '- ' or ls[i][1] == '-':
            r = []
            while i < len(ls) and ls[i][0] == depth and ls[i][1][:1] == '-':
                s = ls[i][1][1:]; at = depth + 1 + len(s) - len(s.lstrip()); s = s.strip()
                if re.match(r'\w+:(\s|$)', s): ls[i] = (at, s); v, i = block(i, at)
                else: v = value(s); i += 1
                r.append(v)
            return r, i
        r = {}
        while i < len(ls) and ls[i][0] == depth and ls[i][1][:1] != '-':
            m = re.match(r'''["']?(\w+)["']?:(?:\s+(.*)|$)''', ls[i][1])
            if not m: raise Failed(f'xtool.yml: cannot read "{ls[i][1]}"')
            v = value(m[2] or ''); i += 1
            if v is None and i < len(ls) and (ls[i][0] > depth or ls[i][0] == depth and ls[i][1][:1] == '-'): v, i = block(i, ls[i][0])
            r[m[1]] = v
        return r, i
    if not ls: return {}
    r, i = block(0, ls[0][0])
    if i < len(ls): raise Failed(f'xtool.yml: cannot read "{ls[i][1]}"')
    return r

def swift():
    """Swift's own programs and the variables they need: the installer sets those for programs that start later."""
    e = dict(os.environ)
    for root, k in ((winreg.HKEY_CURRENT_USER, 'Environment'), (winreg.HKEY_LOCAL_MACHINE, r'SYSTEM\CurrentControlSet\Control\Session Manager\Environment')):
        try:
            with winreg.OpenKey(root, k) as h:
                for i in range(winreg.QueryInfoKey(h)[1]):
                    n, v, _ = winreg.EnumValue(h, i)
                    if n.upper() == 'PATH': e['PATH'] += os.pathsep + os.path.expandvars(v)
                    elif n.upper() == 'SDKROOT': e['SDKROOT'] = os.path.expandvars(v)
        except OSError: pass
    p = shutil.which('swift', path=e['PATH'])
    if not p: raise Failed('a project folder is built by Swift, which is not installed: docs/APPS.md, "On Windows"')
    # Swift for Windows comes in two kinds. "+Asserts", which is what installs by itself, ends at checks of its own that Xcode's compiler does not have (the package Defaults, for one),
    # so the other is taken where it is there. IOSRUN_SWIFT: the folder of another tool chain.
    here = os.path.dirname(p); mine = os.environ.get('IOSRUN_SWIFT'); other = mine + '/usr/bin' if mine else here.replace('+Asserts', '+NoAsserts')
    if other != here and os.path.exists(other + '/swift.exe'): e['PATH'] = os.path.normpath(other) + os.pathsep + e['PATH']; p = os.path.normpath(other + '/swift.exe')
    return p, e

def linker():
    """LLVM's own: the one that comes with Swift for Windows refuses to link for iOS. It is one program that goes by its name."""
    d = os.path.dirname(os.path.dirname(os.path.dirname(os.path.realpath(__file__)))).replace('\\', '/') + '/third/win/llvm/bin'
    if not os.path.exists(d + '/ld64.lld.exe') and os.path.exists(d + '/ld.lld.exe'): shutil.copy2(d + '/ld.lld.exe', d + '/ld64.lld.exe')
    if not os.path.exists(d + '/ld64.lld.exe'): raise Failed('the linker is missing: tools/windows/build.sh gets it')
    return d + '/ld64.lld.exe'

def bundle(place, tools, clang):
    """The SDK as Swift wants it described. Made again when the tools have moved."""
    b = place + '/ios.artifactbundle'
    if not os.path.isdir(b + '/iPhoneOS.sdk'): raise Failed('the iPhone SDK is missing: docs/APPS.md, "On Windows", says how to get it')
    ld = linker(); d = {'info.json': {'schemaVersion': '1.0', 'artifacts': {'ios': {'type': 'swiftSDK', 'version': '0.0.1', 'variants': [{'path': '.', 'supportedTriples': ['x86_64-unknown-windows-msvc']}]}}},
         'toolset.json': {'schemaVersion': '1.0', 'rootPath': tools, 'linker': {'path': ld}, 'librarian': {'path': 'llvm-ar.exe'}, 'swiftCompiler': {'extraCLIOptions': ['-Xfrontend', '-enable-cross-import-overlays', '-Xfrontend', '-disable-ast-verifier', '-use-ld=lld', '-ld-path=' + ld, '-Xclang-linker', '-isysroot', '-Xclang-linker', b + '/iPhoneOS.sdk']}},
         'swift-sdk.json': {'schemaVersion': '4.0', 'targetTriples': {'arm64-apple-ios': {'sdkRootPath': 'iPhoneOS.sdk', 'swiftResourcesPath': 'swift', 'toolsetPaths': ['toolset.json']}}}}
    for n, x in d.items():
        s = json.dumps(x, indent=1)
        if not os.path.exists(f'{b}/{n}') or open(f'{b}/{n}').read() != s: open(f'{b}/{n}', 'w').write(s)
    o = b + '/swift/clang/include'; mark = b + '/clang.txt'                      # the compiler's own headers must be those of this compiler
    if not os.path.exists(mark) or open(mark).read() != clang: shutil.rmtree(o, ignore_errors=True); shutil.copytree(clang, o); open(mark, 'w').write(clang)
    return b

def names(env, place):
    """Packages may hold files whose names Windows cannot have (Swift's documentation has `!=(_:_:).json`), and git then refuses the whole package. It leaves out these files instead, and with
    them every name that could mean another file here, which is what git's own check (core.protectNTFS) is there for."""
    t = place + '/git/info'; os.makedirs(t, exist_ok=True)
    with open(t + '/sparse-checkout', 'w', newline='\n') as f: f.write('/*\n!*[:<>"|*?\\\\]*\n!*~[0-9]*\n!.git[ .]*\n')
    for k, v in (('core.protectNTFS', 'false'), ('core.sparseCheckout', 'true'), ('core.sparseCheckoutCone', 'false'), ('core.longpaths', 'true'), ('init.templateDir', place + '/git')):
        n = int(env.get('GIT_CONFIG_COUNT') or 0); env.update({f'GIT_CONFIG_KEY_{n}': k, f'GIT_CONFIG_VALUE_{n}': v, 'GIT_CONFIG_COUNT': str(n + 1)})

def gone(path):
    """Removes a folder. What comes from packages may be read-only, and Windows does not delete such files."""
    for d, _, fs in os.walk(path):
        for x in fs:
            try: os.chmod(f'{d}/{x}', 0o666)
            except OSError: pass
    if os.path.isdir(path): shutil.rmtree(path)

def jobs():
    """How many steps at once: each may start several compilers of some 0.4 GB, and a phone wants to go on beside them."""
    import ctypes as C
    m = (C.c_uint64 * 8)(); C.cast(m, C.POINTER(C.c_uint32))[0] = 64; C.windll.kernel32.GlobalMemoryStatusEx(m); free = min(m[2], m[4]) >> 30      # memory, and what may still be promised
    return max(2, min(os.cpu_count() or 2, free // 4))

def together(cmd, **k):
    """Runs it; it and all it starts end with this program, however that ends."""
    import ctypes as C
    K = C.WinDLL('kernel32'); K.CreateJobObjectW.restype = C.c_void_p; K.SetInformationJobObject.argtypes = [C.c_void_p, C.c_int, C.c_void_p, C.c_uint32]; K.AssignProcessToJobObject.argtypes = [C.c_void_p, C.c_void_p]; K.CloseHandle.argtypes = [C.c_void_p]
    job = K.CreateJobObjectW(None, None); limits = (C.c_uint64 * 18)(); limits[2] = 0x2000; K.SetInformationJobObject(job, 9, limits, C.sizeof(limits))      # kill on close
    p = subprocess.Popen(cmd, **k); K.AssignProcessToJobObject(job, int(p._handle))
    try: return p.wait()
    finally: K.CloseHandle(job)

def alone(p):
    """One build of a project at a time: the next waits for it"""
    import msvcrt, time
    os.makedirs(p + '/xtool', exist_ok=True); f = open(p + '/xtool/.busy', 'a+b'); said = False
    while 1:
        f.seek(0)
        try: msvcrt.locking(f.fileno(), msvcrt.LK_NBLCK, 1); return f
        except OSError:
            if not said: print('This project is being built already: waiting for that', flush=True); said = True
            time.sleep(.5)

def clear(cache):
    """A build that was ended leaves locks, for which the next one would wait for minutes. They go if no other build of ours is at work: each holds `busy` as long as it lives."""
    import msvcrt
    os.makedirs(cache, exist_ok=True); f = open(cache + '/busy', 'a+b'); f.seek(0)
    try: msvcrt.locking(f.fileno(), msvcrt.LK_NBLCK, 1)
    except OSError: return f
    for x in glob.glob(cache + '/**/*.lock*', recursive=True):
        try: os.unlink(x)
        except OSError: pass
    return f

def build(p, release, place, macros=None):
    exe, env = swift(); bin = os.path.dirname(exe).replace('\\', '/'); clang = sorted(glob.glob(os.path.dirname(bin) + '/lib/clang/*/include'))
    if not clang: raise Failed(f'no clang headers beside {exe}')
    y = yml(open(p + '/xtool.yml', encoding='utf8').read())
    if str(y.get('version')) != '1': raise Failed(f'xtool.yml: version {y.get("version")} is not known')
    if not y.get('bundleID') and not y.get('orgID'): raise Failed('xtool.yml: it needs a bundleID or an orgID')
    if y.get('iconPath') and not y['iconPath'].lower().endswith('.png'): raise Failed('xtool.yml: iconPath must be a .png')
    cc = os.path.dirname(os.path.dirname(os.path.dirname(os.path.realpath(__file__)))) + '\\build\\win\\cc.exe'       # tools/windows/cc.c
    if os.path.exists(cc): env['IOSRUN_CLANG'] = bin.replace('/', '\\') + '\\clang.exe'; env['CC'] = cc
    mine = alone(p); names(env, place); bundle(place, bin, clang[-1].replace('\\', '/'))

    def ask(path, *a):                                                             # Swift may say other things first
        r = subprocess.run([exe, 'package', '--package-path', path, '-q', *a], cwd=p, env=env, stdout=subprocess.PIPE, encoding='utf8', errors='replace')
        if r.returncode: raise Failed('Swift cannot read the package')
        return json.loads(r.stdout[r.stdout.index('{'):])
    packages = {}; todo = [ask(p, 'show-dependencies', '--format', 'json')]; first = todo[0]['identity']
    while todo:
        d = todo.pop()
        if d['identity'] not in packages: packages[d['identity']] = ask(d['path'], 'describe', '--type', 'json'); todo += d['dependencies']
    root = packages[first]; of = {x['name']: (k, x) for k in packages.values() for x in k.get('products') or []}
    ios = next((x['version'] for x in root.get('platforms') or [] if x['name'] == 'ios'), '13.0')

    def product(name, ext, plist, bid, org, icon, extra):
        libs = [x for x in root.get('products') or [] if x['type'].get('library') == ['automatic']]
        lib = next((x for x in libs if x['name'] == name), None) if name else libs[0] if len(libs) == 1 else None
        if not lib: raise Failed(f'the package has no library product "{name}"' if name else f'xtool.yml must name the product: the package has {len(libs)} libraries' if libs else 'the package has no library product')
        res = []; seen = set(); ts = [(root, x) for x in lib['targets']]
        while ts:
            k, n = ts.pop(); t = next((x for x in k['targets'] if x['name'] == n), None)
            if not t: raise Failed(f'target {n} is missing in {k["name"]}')
            if n in seen or t.get('type') == 'macro': continue
            seen.add(n)
            if t.get('module_type') == 'BinaryTarget': res.append(('framework', n))
            if t.get('resources'): res.append(('bundle', f'{k["name"]}_{n}'))
            ts += [(k, x) for x in t.get('target_dependencies') or []]
            for x in t.get('product_dependencies') or []:
                if x not in of: raise Failed(f'no package has the product {x}')
                k2, q = of[x]
                if q['type'].get('library') == ['dynamic']: res.append(('library', x))
                ts += [(k2, z) for z in q['targets']]
        n = lib['name']; bid = bid or f'{org}.{n}'
        i = {'CFBundleInfoDictionaryVersion': '6.0', 'CFBundleDevelopmentRegion': 'en', 'CFBundleVersion': '1', 'CFBundleShortVersionString': '1.0.0', 'MinimumOSVersion': ios, 'CFBundleIdentifier': bid, 'CFBundleName': n, 'CFBundleExecutable': n, 'CFBundleDisplayName': n, 'CFBundlePackageType': 'XPC!' if ext else 'APPL'}
        if ext: i['NSExtension'] = {}
        else:
            u = 'UIInterfaceOrientation'; i.update({'UIDeviceFamily': [1, 2], 'UISupportedInterfaceOrientations': [u + 'Portrait'], 'UISupportedInterfaceOrientations~ipad': [u + x for x in ('Portrait', 'PortraitUpsideDown', 'LandscapeLeft', 'LandscapeRight')], 'UILaunchScreen': {}})
        if plist: i.update(plistlib.load(open(f'{p}/{plist}', 'rb')))
        if not ext: i.update({'UIRequiredDeviceCapabilities': ['arm64'], 'LSRequiresIPhoneOS': True, 'CFBundleSupportedPlatforms': ['iPhoneOS']})
        if icon: i['CFBundleIconFile'] = os.path.splitext(os.path.basename(icon))[0]
        return {'name': n, 'target': n + ('-Extension' if ext else '-App'), 'ext': ext, 'info': i, 'res': list(dict.fromkeys(res)), 'root': (extra or []) + ([icon] if icon else [])}
    app = product(y.get('product'), False, y.get('infoPath'), y.get('bundleID'), y.get('orgID'), y.get('iconPath'), y.get('resources'))
    every = [app] + [product(x.get('product'), True, x.get('infoPath'), x.get('bundleID'), app['info']['CFBundleIdentifier'], None, x.get('resources')) for x in y.get('extensions') or []]

    # A package around the project turns its library into a program
    def flags(x): return '[' + ('.linkedFramework("Foundation"), ' if x['ext'] else '') + '.unsafeFlags([' + ', '.join(f'"-Xlinker", "{f}"' for f in ((['-e', '_NSExtensionMain', '-rpath', '@executable_path/../../Frameworks'] if x['ext'] else []) + ['-rpath', '@executable_path/Frameworks'])) + '])]'
    t = p + '/xtool/.xtool-tmp'; gone(t); up = '../..'
    for x in every: os.makedirs(f'{t}/Sources/{x["target"]}'); open(f'{t}/Sources/{x["target"]}/stub.c', 'w').close()
    open(t + '/Package.swift', 'w', encoding='utf8').write('// swift-tools-version: 6.0\nimport PackageDescription\nlet package = Package(name: "%s-Builder", platforms: [.iOS("%s")], dependencies: [.package(name: "RootPackage", path: "%s")], targets: [\n%s\n])\n' % (
        app['name'], ios, up, ',\n'.join(f'.executableTarget(name: "{x["target"]}", dependencies: [.product(name: "{x["name"]}", package: "RootPackage")], linkerSettings: {flags(x)})' for x in every)))
    if os.path.exists(p + '/Package.resolved'): shutil.copy2(p + '/Package.resolved', t)      # the versions of the packages it uses, which were settled above
    kind = 'release' if release else 'debug'; cache = f'{place}/modules/{ios}'; more = ['-Xswiftc', '-module-cache-path', '-Xswiftc', cache, '-Xcc', '-fmodules-cache-path=' + cache]      # Apple's frameworks, compiled once for all projects that begin at the same iOS
    if macros and os.path.exists(macros): more += ['-Xswiftc', '-load-plugin-executable', '-Xswiftc', macros + '#FoundationMacros,FoundationModelsMacros,PreviewsMacros,SwiftDataMacros,SwiftUIMacros']
    others = clear(cache)
    if together([exe, 'build', '--configuration', kind, '--build-system', 'native', '--package-path', t, '--swift-sdks-path', place, '--swift-sdk', 'ios', '--triple', 'arm64-apple-ios', '--scratch-path', p + '/.build', '--disable-automatic-resolution', '--jobs', str(jobs()), *more], cwd=p, env=env): raise Failed('it did not build')
    others.close()

    b = f'{p}/.build/arm64-apple-ios/{kind}'; new = t + '/new.app'
    for x in every:
        o = new + (f'/PlugIns/{x["name"]}.appex' if x['ext'] else ''); os.makedirs(o, exist_ok=True); shutil.copy2(f'{b}/{x["target"]}', f'{o}/{x["name"]}')
        for k, n in x['res']:
            if k == 'bundle': shutil.copytree(f'{b}/{n}.bundle', f'{o}/{n}.bundle', copy_function=shutil.copyfile)      # without a read-only mark
            elif k == 'library': os.makedirs(o + '/Frameworks', exist_ok=True); shutil.copy2(f'{b}/lib{n}.dylib', o + '/Frameworks/')
            elif os.path.exists(f'{b}/{n}.framework/{n}') and open(f'{b}/{n}.framework/{n}', 'rb').read(8) not in (b'!<arch>\n', b'!<thin>\n'): shutil.copytree(f'{b}/{n}.framework', f'{o}/Frameworks/{n}.framework')      # one that is linked in is not needed there
        for n in x['root']: to = f'{o}/{os.path.basename(n.rstrip("/"))}'; shutil.copytree(f'{p}/{n}', to, copy_function=shutil.copyfile) if os.path.isdir(f'{p}/{n}') else shutil.copyfile(f'{p}/{n}', to)
        with open(o + '/Info.plist', 'wb') as f: plistlib.dump(x['info'], f)
    for x in every:                                                               # what Swift needs of itself that iOS has not, as in Xcode
        o = new + (f'/PlugIns/{x["name"]}.appex' if x['ext'] else '')
        for q in [f'{o}/{x["name"]}', *glob.glob(new + '/Frameworks/*.dylib')]:
            for n in set(re.findall(rb'@rpath/(libswift\w+\.dylib)\0', open(q, 'rb').read())):
                n = n.decode(); lib = f'{place}/ios.artifactbundle/compat/{n}'
                if os.path.exists(f'{new}/Frameworks/{n}'): continue
                if not os.path.exists(lib): print(f'the app needs {n}, which this iPhone SDK does not hold: get the SDK from Xcode\'s .xip', file=sys.stderr); continue
                os.makedirs(new + '/Frameworks', exist_ok=True); shutil.copy2(lib, new + '/Frameworks/')
    end = f'{p}/xtool/{app["name"]}.app'; gone(end); os.rename(new, end); mine.close(); return end

def macros(src, out):
    """Statically linked, as the compiler starts it without Swift's folders in PATH."""
    exe, env = swift(); os.makedirs(out, exist_ok=True); a = [exe, 'build', '-c', 'release', '--package-path', src, '--scratch-path', out + '/b', '--product', 'OpenAppleMacrosServer', '--static-swift-stdlib']
    if subprocess.run(a, env=env).returncode: raise Failed('the macros did not build')
    b = subprocess.run([*a, '--show-bin-path'], env=env, capture_output=True, encoding='utf8').stdout.strip().splitlines()[-1]; shutil.copy2(b + '/OpenAppleMacrosServer.exe', out); return out + '/OpenAppleMacrosServer.exe'

if __name__ == '__main__':
    import sdk
    try: print(macros(*sys.argv[2:4]) if sys.argv[1] == 'macros' else build(os.path.realpath(sys.argv[1]).replace('\\', '/'), '--release' in sys.argv, sdk.place()))
    except Failed as x: sys.exit(str(x))
