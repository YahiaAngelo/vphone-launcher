#!/usr/bin/env python3
"""setup.py [MODEL | FILE.ipsw] [IOS]: makes the system of an iOS version, systems/VERSION-BUILD, from Apple's own download for that iPhone, and the disk of a new phone in it.

Without a file, the three images it needs are downloaded (11 of the file's 12 GB; it goes on where it stopped). Nothing needs root. Of macOS's download only the GPU driver is read, some
30 MB. No file of Apple's comes with this program."""
import hashlib, json, lzma, os, plistlib, shutil, subprocess, sys, tempfile, time, urllib.request
R = os.path.dirname(os.path.dirname(os.path.realpath(__file__))); F = R + '/firmware'; SYS = os.environ.get('VPHONE_LAUNCHER_DATA', R) + '/systems'; KEEP = SYS + '/.download'; sys.path.insert(0, F)
import model, remote, status
if os.name != 'nt': import fcntl
PROGRAMS = 'build/iosrun', 'build/aeafs', 'build/apfsfuse'
def die(s): sys.exit('ios: ' + s)
def say(s): print(s, flush=True); s[0].isupper() and status.tell(s)
def os_of(model): return 'iPadOS' if model.startswith('iPad') else 'iOS'
def run(*a, **k):
    if subprocess.run([str(x) for x in a], cwd=R, **k).returncode: die(f'{os.path.basename(str(a[0]))} failed')
def py(f, *a): run(sys.executable, '-I', R + '/' + f, *a)
def bar(what):
    t = [0, time.time(), None]
    def told(d, n):
        if t[2] is None: t[2] = d
        if time.time() - t[0] < 1 and d < n: return
        v = (d - t[2]) / max(.1, time.time() - t[1]); left = (n - d) / v if v else 0; t[0] = time.time(); status.tell(f'{what}, {left / 60:.0f} min left', d / n)
        print(f'\r  {what}: {d / 1e9:.1f} of {n / 1e9:.1f} GB, {v / 1e6:.1f} MB/s, {left / 60:.0f} min left   ' if sys.stdout.isatty() else f'  {what}: {d * 100 // n} %, {left / 60:.0f} min left\n', end='', flush=True)
        if d >= n and sys.stdout.isatty(): print()
    return told
def key(aeafs, name, where, out):
    """The key of an encrypted image, which Apple gives to everybody, as the file OUT."""
    u = subprocess.run([aeafs, '-k', where], capture_output=True, text=True)
    if u.returncode: die(u.stderr.strip())
    try: open(out, 'wb').write(urllib.request.urlopen(urllib.request.Request(u.stdout.strip(), headers=remote.AGENT), timeout=30).read())
    except OSError as e: die(f'Apple does not give the key for {name}: {e}')
    return out
class Mounts:
    """Apple's images as folders, for as long as this runs."""
    def __enter__(s): s.t = tempfile.mkdtemp(prefix='ios-setup-'); s.on = []; return s
    def fuse(s, m, *a):
        os.makedirs(m); x = subprocess.run([str(y) for y in a], capture_output=True, text=True)
        if x.returncode: die(f'an image cannot be opened: {x.stderr.strip()[-300:]}')
        s.on.append(m)
    def image(s, name, where):                                                 # an encrypted one, or a plain one in a file; returns the folder with its files
        d = f'{s.t}/{name}'
        if ',' in where and os.path.isfile(where): os.symlink(where, d + '.src' + '.aea' * ('.aea' in where)); where = d + '.src' + '.aea' * ('.aea' in where)   # fuse takes a comma for the end of a name
        if '.aea' in where or '@' in where:                                    # (only encrypted ones are opened inside an archive)
            s.fuse(d + '.img', R + '/build/aeafs', where, d + '.img', key(R + '/build/aeafs', name, where, d + '.pem')); where = d + '.img/image'
        s.fuse(d, R + '/build/apfsfuse', where, d); return d + '/root'
    def __exit__(s, *_):
        for m in reversed(s.on):
            for i in range(20):
                if not subprocess.run(['fusermount3', '-u', m], capture_output=True).returncode: break
                time.sleep(.25)
        if not any(os.path.ismount(m) for m in s.on): shutil.rmtree(s.t, ignore_errors=True)
# what each system does in its own way (Windows: tools/windows/setup.py)
def shares():
    """Whether files can share their blocks on the disk (btrfs, XFS); ends if it cannot hold an iPhone's files."""
    try:
        with tempfile.TemporaryDirectory(dir=SYS) as t:
            open(t + '/a', 'wb').write(bytes(4096)); os.setxattr(t + '/a', 'user.ios', b'0 0'); os.symlink('a', t + '/b'); open(t + '/A', 'w').close(); os.chmod(t + '/a', 0o640); os.mkfifo(t + '/c')
            if os.path.getsize(t + '/a') != 4096 or os.stat(t + '/a').st_mode & 0o777 != 0o640: raise OSError
            try:
                with open(t + '/a', 'rb') as f, open(t + '/d', 'wb') as g: fcntl.ioctl(g, 0x40049409, f.fileno()); return True
            except OSError: return False
    except OSError: die(f"the disk with {SYS} cannot hold an iPhone's files: it has to be a Linux one (ext4, btrfs, XFS)")
def folder(where, path, to):                                                   # one out of the image of a system
    with Mounts() as m: shutil.copytree(m.image('macOS', where) + '/' + path, to)
def place(out, where, like):                                                   # the system of the three images
    with Mounts() as mt: a = [mt.image(n, where[r]) for n, r in (('system', 'OS'), ('library', 'Cryptex1,SystemOS'), ('apps', 'Cryptex1,AppOS'))]; py('firmware/system.py', out, *a, *like[:1])
def finish(*a): run(F + '/finish.sh', *a)
def newdisk(system, out): py('tools/newdata.py', system, out)
def forget(d): shutil.rmtree(d, ignore_errors=True)
def images(z, board=None):
    """{role: name in the archive} of what a phone of an ordinary customer gets, and the archive's version. One archive may be for several models, each with images of its own."""
    m = plistlib.loads(z.read('BuildManifest.plist')); l = [b for b in m['BuildIdentities'] if not board or b['Info'].get('DeviceClass', '').lower() == board.lower()] or die(f'the file has nothing for {board}'); b = next((b for b in l if 'Customer Erase' in b['Info'].get('Variant', '')), l[0])
    try: return {k: b['Manifest'][k]['Info']['Path'] for k in ('OS', 'Cryptex1,SystemOS', 'Cryptex1,AppOS')}, m
    except KeyError as e: die(f'the file has no {e}: is it for an iPhone or iPad with iOS 18 or newer?')
def driver(url, macos):
    """Apple's GPU driver for virtual machines, from macOS: once for the versions of iOS that take the same one."""
    d = SYS + {'27.3.1': '/driver', '26.6.2': '/driver-26'}.get(macos, '/driver-' + macos); out = d + '/AppleParavirtGPUMetalIOGPUFamily.bundle'
    if os.path.exists(out): return out
    say("Reading the GPU driver out of Apple's macOS download"); z = remote.Zip(url); n = images(z)[0]['OS']; tmp = d + '.part'; forget(tmp); os.makedirs(tmp)
    folder(f'{url}@{z.start(n)}', 'System/Library/Extensions/' + os.path.basename(out), tmp + '/mac')
    py('firmware/gpudriver.py', tmp + '/mac', F + '/shaders/' + 'libAppleParavirtCompilerPluginIOGPUFamily.dylib', tmp + '/' + os.path.basename(out)); forget(tmp + '/mac'); os.rename(tmp, d); return out
def helpers(url):
    """The programs that vphone-cli puts on a phone: its control service, and what stands for sensors and camera. From its own release, checked against helpers.sha256."""
    out = SYS + '/helpers'; want = dict(reversed(l.split()) for l in open(F + '/helpers.sha256')); good = lambda b, n: hashlib.sha256(b).hexdigest() == want[n]
    if all(os.path.exists(f'{out}/{n}') and good(open(f'{out}/{n}', 'rb').read(), n) for n in want): return out
    say("Reading the phone's helper programs from vphone-cli's release"); z = remote.Zip(url); os.makedirs(out, exist_ok=True)
    for n in want:
        b = next((z.read(k) for k in z.files if k.endswith('/guest-resources/' + n)), None)
        if b is None or not good(b, n): die(f'{n} in vphone-cli\'s release is not the file that was tested')
        open(f'{out}/{n}', 'wb').write(b)
    return out
def choose(v, what, ios):
    """One of the systems that are offered: by its id, or by a model and perhaps a version of iOS; without that the one that was tested, else one that was tested on another model, else the newest."""
    low = lambda s: s.lower().removeprefix('iphone ').strip(); l = [x for x in v['systems'] if what in (None, x['id'], x['machine'], x['build'], x['ios']) or low(what) == low(x['model'])] or die(f'{what} is neither a model that is offered (ios systems --all) nor a file')
    l = [x for x in l if ios in (None, x['ios'], x['build'])] or die(f"{os_of(l[0]['model'])} {ios} is not offered for {l[0]['model']}, but " + ', '.join(x['ios'] for x in l)); good = {x['build'] for x in v['systems'] if x.get('tested')}; return next((x for x in l if x.get('tested')), None) or next((x for x in l if x['build'] in good), l[0])
def of_file(v, z, model, ios=None):
    """What Apple's file is for: an entry of the list, or one like it for a version that the list does not have."""
    m = plistlib.loads(z.read('BuildManifest.plist')); i, b = m['ProductVersion'], m['ProductBuildVersion']; l = [x for x in model_list() if x['machine'] in m['SupportedProductTypes']] or die('this file is not for a model that is offered: ' + ', '.join(m['SupportedProductTypes']))
    x = next((x for x in l if model and model.lower() in (x['name'].lower(), x['machine'].lower())), None)
    if model and not x: die(f"this file is for {' and '.join(x['name'] for x in l)}, not for {model}")
    if not x and len(l) > 1: die('this file is for several models, say which: ' + ', '.join(f'"{x["name"]}"' for x in l))
    x = x or l[0]; return next((k for k in v['systems'] if k['build'] == b and k['machine'] == x['machine']), {'ios': i, 'build': b, 'model': x['name'], 'machine': x['machine'], 'id': f"{i}-{b}-{x['machine']}"})
def model_list(): return model.models()
def driver_for(v, ios):                                                        # of the macOS that came with it, or the nearest older one
    n = lambda s: [int(x) for x in s.split('.')[:2]]; l = sorted(v['drivers'], key=n); k = next((x for x in reversed(l) if n(x) <= n(ios)), None)
    if not k or int(k.split('.')[0]) != n(ios)[0]: die(f'iOS {ios} cannot run here: there is no graphics driver for it. iOS 26 and newer can')
    return v['drivers'][k]
def main(what=None, ios=None, name=None):
    v = json.load(open(F + '/versions.json')); os.makedirs(SYS, exist_ok=True); file = what and os.path.exists(what)
    for p in PROGRAMS:
        if not os.path.exists(f'{R}/{p}'): die(f'{p} is missing: build the program first')
    share = shares()
    if not file and what and what.lower().endswith('.ipsw'): die(f'there is no file {what}')
    if file: z = remote.Zip(os.path.realpath(what)); k = of_file(v, z, name)
    else: k = choose(v, what, ios); z = remote.Zip(k['url'])
    machine = k['machine']; board = next(x['board'] for x in model.models() if x['machine'] == machine); part, m = images(z, board); ios, build = m['ProductVersion'], m['ProductBuildVersion']
    if build != k['build'] or machine not in m['SupportedProductTypes']: die(f'Apple\'s file is version {ios} ({build}), not what the list says')
    status.tell(model=k['model'], ios=ios); osn = os_of(k['model']); name = k['id']; out = f'{SYS}/{name}'; tmp = out + '.part'
    if os.path.exists(out + '/new') or os.path.exists(out + '/new.part'): return say(f"{osn} {ios} for {k['model']} is here already")
    like = [d for d in (out, tmp) if os.path.exists(d + '/sys')] + sorted(d for d in (f'{SYS}/{x}' for x in os.listdir(SYS)) if os.path.exists(d + '/dsc') and d not in (out, tmp))
    free = shutil.disk_usage(SYS).free; keep = f'{KEEP}/{build}-{machine}'; got = lambda n: next((os.path.getsize(p) for p in (f'{keep}/{os.path.basename(n)}', f'{keep}/{os.path.basename(n)}.part') if os.path.exists(p)), 0)
    same = share and any(f'-{build}' in d for d in like); need = (9e9 if same else 24e9 if share else 32e9) + (0 if file else sum(z.files[n][2] - got(n) for n in part.values()))
    if free < need + 2e9: die(f'this needs {(need + 2e9) / 1e9:.0f} GB of free disk space, and there are {free / 1e9:.0f}')
    d = driver_for(v, ios); drv = driver(d['url'], d['macos']); hlp = helpers(v['helpers']); os.makedirs(keep, exist_ok=True); where = {}      # what may fail comes before the long download
    if not k.get('tested'): say(f"Nobody has tried {osn} {ios} for {k['model']} here yet: it may not start")
    for i, (role, n) in enumerate(part.items()):
        if file and z.files[n][3] == 0 and n.endswith('.aea'): where[role] = f'{os.path.realpath(what)}@{z.start(n)}'; continue
        where[role] = f'{keep}/{os.path.basename(n)}'; z.save(n, where[role], bar(f'Downloading {osn} {ios}, part {i + 1} of 3'))
    say(f"Copying {osn} {ios} for {k['model']}"); old = SYS + '/.old'
    if os.path.exists(tmp): forget(old); os.rename(tmp, old); like = [old if d == tmp else d for d in like]
    place(tmp, where, like)
    say(f"Adding what an {k['model'].split()[0]} needs to run here"); os.makedirs(tmp + '/aot'); b = lzma.open(f'{F}/{name}.blocks.xz').read() if os.path.exists(f'{F}/{name}.blocks.xz') else b''; n = len(b) // 8; l = bytearray(len(b))      # which code to translate in advance: addresses, stored byte by byte
    for i in range(8): l[i::8] = b[i * n:(i + 1) * n]
    open(tmp + '/aot/list', 'wb').write(l); m = model.write(z, machine, tmp + '/devices.txt'); finish(tmp, hlp, drv, tmp + '/devices.txt'); forget(old)
    os.makedirs(tmp + '/new.part'); newdisk(tmp, tmp + '/new.part/data')
    open(tmp + '/new.part/device.json', 'w').write(json.dumps({'name': k['model'].split()[0], 'model': k['model'], 'machine': machine, 'ios': ios, 'build': build, 'system': name, 'width': m['width'], 'height': m['height'], 'corner': m['corner'], 'island': m['island']}, indent=1))
    if os.path.exists(out): die(f'{out} exists already; the new one is {tmp}')
    os.rename(tmp, out); shutil.rmtree(keep, ignore_errors=True); say(name)
if os.name == 'nt': exec(compile(open(R + '/tools/windows/setup.py', encoding='utf8').read(), 'tools/windows/setup.py', 'exec'))
if __name__ == '__main__': main(*[x or None for x in sys.argv[1:4]])
