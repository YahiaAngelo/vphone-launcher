"""Reads an Xcode project (.xcodeproj) and makes of its app, with its extensions and frameworks, a Swift package with an xtool.yml, which is what is built here. The package goes to xtool/xcode
in the project's folder; its sources are hard links to the project's own files. Nothing in the project itself changes. What cannot be taken along is said."""
import fnmatch, glob, json, os, plistlib, re, shutil

class Failed(Exception): pass
SOURCE = {'.swift', '.m', '.mm', '.c', '.cc', '.cpp', '.cxx', '.s', '.S'}; HEADER = {'.h', '.hh', '.hpp', '.pch', '.inc', '.modulemap'}
WHOLE = ('.xcassets', '.lproj', '.bundle', '.icon', '.xcdatamodeld', '.framework', '.xcframework', '.docc', '.playground', '.scnassets', '.xcstickers', '.mlpackage', '.storekit')
NOT = {'.entitlements', '.md', '.xcconfig', '.docc', '.playground', '.xctestplan', '.xcprivacy_', '.gyb', '.yml', '.yaml', '.sh', '.py', '.rb', '.storekit'}
MAC = {'.storyboard': 'storyboards', '.xib': 'XIB files', '.xcdatamodeld': 'Core Data models', '.xcdatamodel': 'Core Data models', '.metal': 'Metal shaders', '.mlmodel': 'machine learning models', '.mlpackage': 'machine learning models', '.intentdefinition': 'intent definitions', '.rcproject': 'Reality Composer projects', '.xcmappingmodel': 'Core Data mappings'}

def pbx(s):
    """The old text form of a property list"""
    t = re.compile(r'(?:\s+|//[^\n]*|/\*.*?\*/)*("(?:[^"\\]|\\.)*"|<[0-9a-fA-F\s]*>|[{}()=;,]|[^\s{}()=;,"]+)', re.S); i = 0
    def next():
        nonlocal i
        m = t.match(s, i)
        if not m: raise Failed('the project file is damaged')
        i = m.end(); return m[1]
    def text(x): return re.sub(r'\\(U[0-9a-fA-F]{4}|[0-7]{3}|.)', lambda m: {'n': '\n', 't': '\t', 'r': '\r'}.get(m[1], chr(int(m[1][1:], 16)) if m[1][0] == 'U' and len(m[1]) > 1 else chr(int(m[1], 8)) if len(m[1]) == 3 else m[1]), x[1:-1], flags=re.S) if x[0] == '"' else x
    def value(x):
        if x == '{':
            d = {}
            while (k := next()) != '}': next(); d[text(k)] = value(next()); next()
            return d
        if x == '(':
            l = []
            while (y := next()) != ')':
                if y != ',': l.append(value(y))
            return l
        return text(x)
    return value(next())
def c99(s): s = re.sub(r'[^A-Za-z0-9_]', '_', s); return '_' + s if s[:1].isdigit() else s
def flags(v): return v if isinstance(v, list) else [x[0] or x[1] or x[2] for x in re.findall(r'"((?:[^"\\]|\\.)*)"|\'([^\']*)\'|((?:[^\s"\'\\]|\\.)+)', v or '')]
def yes(v): return v == 'YES'
def quote(s): return json.dumps(s, ensure_ascii=False)

def xcconfig(path, say, deep=0):
    if not os.path.exists(path):
        q = next((path + e for e in ('.template', '.example', '.sample') if os.path.exists(path + e)), None) or next((path[:-9] + e for e in ('.template.xcconfig', '.example.xcconfig', '-template.xcconfig', '.sample.xcconfig') if os.path.exists(path[:-9] + e)), None)
        say(f'{os.path.basename(path)} is missing' + (f', so {os.path.basename(q)} is taken' if q else ''))
        if not q: return {}
        path = q
    r = {}
    for l in open(path, encoding='utf-8-sig', errors='replace'):
        m = re.match(r'\s*#include(\??)\s*"([^"]+)"', l)
        if m:
            f = os.path.join(os.path.dirname(path), m[2]); f += '' if f.endswith('.xcconfig') else '.xcconfig'
            if deep < 9 and (os.path.exists(f) or not m[1]): r.update(xcconfig(f, say, deep + 1))
            continue
        m = re.match(r'\s*([\w]+(?:\[[^\]]*\])*)\s*=\s*(.*?)\s*;?\s*$', re.sub(r'(^|\s)//.*', '', l))
        if m: r[m[1]] = m[2]
    return r

class Project:
    def __init__(self, path, release, say):
        self.path = path = os.path.realpath(path).replace('\\', '/').rstrip('/'); self.say = say; self.config = 'Release' if release else 'Debug'; self.dir = os.path.dirname(path)
        try: j = pbx(open(path + '/project.pbxproj', encoding='utf-8-sig').read())
        except FileNotFoundError: raise Failed(f'{os.path.basename(path)} holds no project')
        self.o = j['objects']; self.root = self.o[j['rootObject']]; self.dir = os.path.normpath(os.path.join(self.dir, self.root.get('projectDirPath') or '.')).replace('\\', '/'); self.up = {}
        for k, x in self.o.items():
            if x.get('isa') in ('PBXGroup', 'PBXVariantGroup', 'XCVersionGroup'):
                for c in x.get('children') or []: self.up[c] = k
        self.targets = [(k, self.o[k]) for k in self.root['targets'] if self.o.get(k, {}).get('isa') == 'PBXNativeTarget']; self.levels = {}; self.local = None
    def where(self, k):
        x = self.o[k]; t = x.get('sourceTree', '<group>'); p = x.get('path') or ''
        if t == '<group>': return os.path.normpath(os.path.join(self.where(self.up[k]) if k in self.up else self.dir, p)).replace('\\', '/')
        if t in ('SOURCE_ROOT', 'SRCROOT'): return os.path.normpath(os.path.join(self.dir, p)).replace('\\', '/')
        return p if t == '<absolute>' else None
    # ---- settings
    def level(self, t):
        if t in self.levels: return self.levels[t]
        r = []
        for x in (self.root, self.o[t]):
            l = [self.o[k] for k in self.o[x['buildConfigurationList']]['buildConfigurations']]; c = next((c for c in l if c['name'] == self.config), None) or next((c for c in l if self.config in c['name']), None) or l[0]
            f = c.get('baseConfigurationReference'); f = self.where(f) if f in self.o else None
            if c.get('baseConfigurationReferenceAnchor') in self.o: f = os.path.join(self.where(c['baseConfigurationReferenceAnchor']), c['baseConfigurationReferenceRelativePath'])
            r += [xcconfig(f, self.say) if f else {}, c.get('buildSettings') or {}]
        self.levels[t] = r; return r
    def get(self, t, key, below=None, deep=0):
        """A setting's value for this target, or ''"""
        l = self.level(t)
        for i in range((len(l) if below is None else below) - 1, -1, -1):
            v = None
            for k, x in l[i].items():
                n, *c = re.split(r'\[', k.replace(']', ''))
                if n != key or not all(fnmatch.fnmatch({'sdk': 'iphoneos27.2', 'arch': 'arm64', 'config': self.config}.get(a, ''), b) for a, _, b in (y.partition('=') for y in c)): continue
                if c or v is None: v = x
            if v is None: continue
            f = lambda s: self.fill(t, s, i, key, deep + 1)
            return [y for x in v for y in (flags(f(x)) if '$(inherited)' in x or x == '$inherited' else [f(x)])] if isinstance(v, list) else f(v)
        n = self.o[t]['name']; q = lambda k: self.get(t, k, deep=deep + 1)
        if key == 'PRODUCT_NAME': return n
        if key == 'PRODUCT_MODULE_NAME': return c99(q('PRODUCT_NAME') if deep < 9 else n)
        if key in ('EXECUTABLE_NAME', 'FULL_PRODUCT_NAME'): return q('PRODUCT_NAME') if deep < 9 else n
        return {'TARGET_NAME': n, 'TARGETNAME': n, 'PROJECT_NAME': os.path.basename(self.path)[:-10], 'SRCROOT': self.dir, 'PROJECT_DIR': self.dir, 'SOURCE_ROOT': self.dir, 'CONFIGURATION': self.config, 'PLATFORM_NAME': 'iphoneos', 'DEVELOPMENT_LANGUAGE': self.root.get('developmentRegion') or 'en', 'PRODUCT_BUNDLE_PACKAGE_TYPE': 'APPL', 'SWIFT_VERSION': '5.0'}.get(key, '')
    def fill(self, t, s, below=None, key=None, deep=0):
        def one(m):
            n = m[1] or m[2]; n, *mod = n.split(':'); v = self.get(t, key, below, deep) if n == 'inherited' else self.get(t, n, deep=deep) if deep < 20 else ''; v = ' '.join(map(quote, v)) if isinstance(v, list) else v
            for x in mod:
                if x == 'rfc1034identifier': v = re.sub(r'[^A-Za-z0-9.-]', '-', v)
                elif x == 'c99extidentifier': v = c99(v)
                elif x == 'lower': v = v.lower()
                elif x == 'upper': v = v.upper()
                elif x[:8] == 'default=': v = v or x[8:]
            return v
        for _ in range(4):
            n = re.sub(r'\$\(([^()$]+)\)|\$\{([^{}$]+)\}', one, s)
            if n == s: break
            s = n
        return s
    # ---- files
    def mine(self, x): f = x.get('platformFilters') or ([x['platformFilter']] if x.get('platformFilter') else []); return not f or 'ios' in f
    def walk(self, d):
        for a, sub, fs in os.walk(d):
            a = a.replace('\\', '/')
            for n in [n for n in sub if n.endswith(WHOLE)]: sub.remove(n); yield f'{a}/{n}'
            sub[:] = [n for n in sub if n[0] != '.' and not n.endswith(('.xcodeproj', '.xcworkspace')) and not os.path.exists(f'{a}/{n}/Package.swift')]
            yield from (f'{a}/{n}' for n in fs if n[0] != '.')
    def files(self, t):
        """(files to compile, resources, linked files, products of packages, names of scripts)"""
        x = self.o[t]; src = []; res = []; link = []; prod = list(x.get('packageProductDependencies') or []); scripts = []
        def ref(k):
            f = self.o.get(k)
            if not f: return []
            if f['isa'] == 'PBXVariantGroup': return [y for c in f.get('children') or [] for y in ref(c)]
            w = self.where(k); return [w] if w else []
        for p in (self.o[k] for k in x['buildPhases'] if k in self.o):
            b = [self.o[k] for k in p.get('files') or [] if k in self.o]; b = [f for f in b if self.mine(f)]
            if p['isa'] == 'PBXSourcesBuildPhase': src += [y for f in b for y in ref(f.get('fileRef'))]
            elif p['isa'] == 'PBXResourcesBuildPhase': res += [y for f in b for y in ref(f.get('fileRef'))]
            elif p['isa'] == 'PBXFrameworksBuildPhase': link += [f['fileRef'] for f in b if f.get('fileRef') in self.o]; prod += [f['productRef'] for f in b if f.get('productRef') in self.o]
            elif p['isa'] == 'PBXCopyFilesBuildPhase' and str(p.get('dstSubfolderSpec')) == '7': res += [y for f in b for y in ref(f.get('fileRef'))]
            elif p['isa'] == 'PBXShellScriptBuildPhase': scripts.append(p.get('name') or 'without a name')
        own = x.get('fileSystemSynchronizedGroups') or []
        for k, g in self.o.items():
            if g['isa'] != 'PBXFileSystemSynchronizedRootGroup': continue
            d = self.where(k); names = set(); skip = set()
            for e in (self.o[e] for e in g.get('exceptions') or [] if e in self.o):
                if e.get('target') != t: continue
                names |= set(e.get('membershipExceptions') or []); skip |= {n for n, f in (e.get('platformFiltersByRelativePath') or {}).items() if 'ios' not in f}
            l = [f for f in self.walk(d)] if d and (k in own or names) else []; inside = lambda f, s: any(f == f'{d}/{n}' or f.startswith(f'{d}/{n}/') for n in s)
            l = [f for f in l if inside(f, names) != (k in own) and not inside(f, skip)]
            src += [f for f in l if os.path.splitext(f)[1] in SOURCE | HEADER]; res += [f for f in l if os.path.splitext(f)[1] not in SOURCE | HEADER]
        info = self.get(t, 'INFOPLIST_FILE'); info = os.path.normpath(os.path.join(self.dir, info)).replace('\\', '/') if info else None
        res = [f for f in res if f != info and os.path.splitext(f)[1] not in NOT]; src += [f for f in res if os.path.splitext(f)[1] == '.metal']; res = [f for f in res if os.path.splitext(f)[1] != '.metal']
        return list(dict.fromkeys(src)), list(dict.fromkeys(res)), list(dict.fromkeys(link)), list(dict.fromkeys(prod)), scripts, info
    def packages(self):
        """{product: folder} of the packages that lie in the project"""
        if self.local is None:
            self.local = {}; d = [os.path.normpath(os.path.join(self.dir, x.get('relativePath') or x.get('path') or '')) for x in self.o.values() if x['isa'] == 'XCLocalSwiftPackageReference']
            d += [self.where(k) for k, x in self.o.items() if x['isa'] in ('PBXFileReference', 'PBXFileSystemSynchronizedRootGroup') and x.get('lastKnownFileType', 'folder') in ('wrapper', 'folder', 'text')]
            for k, x in self.o.items():
                if x['isa'] == 'PBXFileSystemSynchronizedRootGroup' and self.where(k): d += [a for a, s, f in os.walk(self.where(k)) if 'Package.swift' in f and '/.build' not in a.replace('\\', '/')]
            for p in dict.fromkeys(x.replace('\\', '/') for x in d if x):
                if os.path.exists(p + '/Package.swift'):
                    s = open(p + '/Package.swift', encoding='utf8', errors='replace').read()
                    for n in re.findall(r'\.(?:library|executable|plugin)\s*\(\s*name:\s*"([^"]+)"', s) or [os.path.basename(p)]: self.local.setdefault(n, p)
                    self.local.setdefault(os.path.basename(p), p)
        return self.local

BOOL = {'YES': True, 'NO': False}
def info(p, t, path, app):
    """Info.plist as Xcode makes it"""
    i = plistlib.load(open(path, 'rb')) if path and os.path.exists(path) else {}; q = lambda k: p.get(t, k)
    def fill(x): return p.fill(t, x) if isinstance(x, str) else [fill(y) for y in x] if isinstance(x, list) else {k: fill(v) for k, v in x.items()} if isinstance(x, dict) else x
    i = fill(i); keys = {k.split('[')[0] for l in p.level(t) for k in l if k.startswith('INFOPLIST_KEY_')} if yes(q('GENERATE_INFOPLIST_FILE')) or not path else set()
    for k in sorted(keys):
        v = q(k); k = k[14:]; v = ' '.join(v) if isinstance(v, list) else v
        if v == '': continue
        k = re.sub(r'_iPhone$', '', re.sub(r'_iPad$', '~ipad', k))
        if k == 'UIApplicationSceneManifest_Generation': i.setdefault('UIApplicationSceneManifest', {'UIApplicationSupportsMultipleScenes': True, 'UISceneConfigurations': {}}) if yes(v) else None
        elif k == 'UILaunchScreen_Generation': i.setdefault('UILaunchScreen', {'UILaunchScreen': {}}) if yes(v) else None
        elif k.startswith(('UISupportedInterfaceOrientations', 'UIBackgroundModes', 'UIRequiredDeviceCapabilities')): i[k] = v.split()
        else: i[k] = BOOL.get(v, v)
    for k, v in (('CFBundleShortVersionString', q('MARKETING_VERSION')), ('CFBundleVersion', q('CURRENT_PROJECT_VERSION')), ('CFBundleDisplayName', q('PRODUCT_NAME')), ('CFBundleName', q('PRODUCT_NAME')), ('CFBundleDevelopmentRegion', q('DEVELOPMENT_LANGUAGE'))):
        if v and not i.get(k): i[k] = v
    for k in ('CFBundleExecutable', 'CFBundleIdentifier', 'CFBundlePackageType', 'MinimumOSVersion', 'LSMinimumSystemVersion', 'UILaunchStoryboardName', 'UILaunchStoryboardName~ipad'): i.pop(k, None)
    if app: i.setdefault('UILaunchScreen', {})
    f = [int(x) for x in q('TARGETED_DEVICE_FAMILY').replace(' ', '').split(',') if x in ('1', '2')]
    if f: i['UIDeviceFamily'] = f
    for k, n in (('CFBundleIconName', 'ASSETCATALOG_COMPILER_APPICON_NAME'), ('NSAccentColorName', 'ASSETCATALOG_COMPILER_GLOBAL_ACCENT_COLOR_NAME'), ('NSWidgetBackgroundColorName', 'ASSETCATALOG_COMPILER_WIDGET_BACKGROUND_COLOR_NAME')):
        if q(n): i.setdefault(k, q(n))
    return {k: v for k, v in i.items() if v != ''}

SYSTEM = {'red', 'orange', 'yellow', 'green', 'mint', 'teal', 'cyan', 'blue', 'indigo', 'purple', 'pink', 'brown', 'gray', 'black', 'white', 'clear', 'primary', 'secondary', 'label', 'link', 'tint', 'background', 'foreground', 'separator', 'magenta', 'darkGray', 'lightGray'}
WORDS = set('associatedtype class deinit enum extension fileprivate func import init inout internal let open operator private protocol public rethrows static struct subscript typealias var break case continue default defer do else fallthrough for guard if in repeat return switch where while as catch false is nil super self Self throw throws true try'.split())
def symbols(cats, new):
    """The names Xcode makes for pictures and colours, such as Color.accent and Image(.logo)"""
    col = {}; img = {}
    def name(n, end):
        w = [x for x in re.split(r'[^A-Za-z0-9]+', n) if x]
        if not w: return None
        s = ''.join(x if i == 0 else x[:1].upper() + x[1:] for i, x in enumerate(w)); s = s[:-5] if s.endswith(end) and len(s) > 5 else s; m = re.match(r'[A-Z]+(?=[A-Z][a-z])|[A-Z]+', s); s = m[0].lower() + s[m.end():] if m else s
        s = '_' + s if s[0].isdigit() else s; return f'`{s}`' if s in WORDS else s
    def walk(d, space, path):
        j = {}
        try: j = json.load(open(d + '/Contents.json', encoding='utf-8-sig'))
        except (OSError, ValueError): pass
        if (j.get('properties') or {}).get('provides-namespace') and not d.endswith('.xcassets'): space += os.path.basename(d) + '/'; path = path + (name(os.path.basename(d), '\0') or '_',)
        for n in sorted(os.listdir(d)):
            s, e = os.path.splitext(n)
            if not os.path.isdir(f'{d}/{n}'): continue
            if e == '.colorset': (col.setdefault(path, {}).setdefault(name(s, 'Color'), space + s) if name(s, 'Color') else None)
            elif e in ('.imageset', '.symbolset'): (img.setdefault(path, {}).setdefault(name(s, 'Image'), space + s) if name(s, 'Image') else None)
            elif not e: walk(f'{d}/{n}', space, path)
    for c in cats: walk(c, '', ())
    if not col and not img: return None
    o = ['import Foundation', 'import SwiftUI', 'import UIKit']; old = not new
    if old: o += ['nonisolated struct ColorResource: Hashable, Sendable { let name: String }', 'nonisolated struct ImageResource: Hashable, Sendable { let name: String }', 'nonisolated extension Color { init(_ r: ColorResource) { self.init(r.name) } }', 'nonisolated extension Image { init(_ r: ImageResource) { self.init(r.name) } }', 'nonisolated extension UIColor { convenience init(resource r: ColorResource) { self.init(named: r.name)! } }', 'nonisolated extension UIImage { convenience init(resource r: ImageResource) { self.init(named: r.name)! } }']
    def make(kind, d, users):
        def body(at, style, pad):
            r = []
            for k, n in sorted(d.get(at, {}).items()):
                if style is None: r.append(f'{pad}static let {k} = {kind}(name: {quote(n)}{"" if old else ", bundle: .main"})')
                elif k not in SYSTEM: r.append(f'{pad}static var {k}: {style} {{ .init({"resource: " if style[:2] == "UI" else ""}{kind}{"".join("." + x for x in at)}.{k}) }}')
            for s in sorted({p[len(at)] for p in d if len(p) > len(at) and p[:len(at)] == at}): r += [f'{pad}enum {s} {{'] + body(at + (s,), style, pad + '    ') + [pad + '}']
            return r
        if d: o.extend([f'nonisolated extension {kind} {{'] + body((), None, '    ') + ['}'])
        for ext, style in users:
            if d: o.extend([f'{ext} {{'] + body((), style, '    ') + ['}'])
    make('ColorResource', col, [('nonisolated extension Color', 'Color'), ('nonisolated extension UIColor', 'UIColor')]); make('ImageResource', img, [('nonisolated extension UIImage', 'UIImage')])
    flat = [f'    static var {k}: Color {{ .init(ColorResource.{k}) }}' for k in sorted(col.get((), {})) if k not in SYSTEM]
    if flat: o += ['nonisolated extension ShapeStyle where Self == Color {', *flat, '}']
    return '\n'.join(o) + '\n'

def sync(want, to):
    """Makes the folder hold these files and no others: {path: a file, or bytes}"""
    have = set()
    for a, s, fs in os.walk(to):
        a = a.replace('\\', '/')
        if a == to: s[:] = [x for x in s if x not in ('.build', 'xtool')]; fs = [f for f in fs if f != 'Package.resolved']
        have |= {f'{a}/{f}'[len(to) + 1:] for f in fs}
    for f in have - set(want):
        try: os.unlink(f'{to}/{f}')
        except PermissionError: os.chmod(f'{to}/{f}', 0o666); os.unlink(f'{to}/{f}')
    for f, v in want.items():
        p = f'{to}/{f}'
        if isinstance(v, bytes):
            if not os.path.exists(p) or open(p, 'rb').read() != v: os.makedirs(os.path.dirname(p), exist_ok=True); open(p, 'wb').write(v)
            continue
        if os.path.exists(p):
            if os.path.samefile(p, v) or os.stat(p).st_mtime_ns == os.stat(v).st_mtime_ns and os.path.getsize(p) == os.path.getsize(v): continue
            os.unlink(p)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        try: os.link(v, p)
        except OSError: shutil.copy2(v, p)

def find(path):
    """The project that a folder, a workspace or a project means, or None"""
    path = os.path.realpath(path).replace('\\', '/').rstrip('/')
    if path.endswith('.xcodeproj'): return path
    if path.endswith('.xcworkspace'):
        s = open(path + '/contents.xcworkspacedata', encoding='utf8').read(); l = [os.path.join(os.path.dirname(path), x) for x in re.findall(r'location\s*=\s*"(?:group|container):([^"]+\.xcodeproj)"', s)]
        if any(os.path.basename(x) == 'Pods.xcodeproj' for x in l): raise Failed('the project gets libraries with CocoaPods, which is not supported: only Swift packages are')
    else:
        l = []
        for deep in ('', '/*', '/*/*'):                                              # beside the README, or in a folder of its own
            l = l or [x.replace('\\', '/') for x in glob.glob(glob.escape(path) + deep + '/*.xcodeproj') if '/xtool/' not in x.replace('\\', '/')]
        if l and os.path.exists(os.path.dirname(l[0]) + '/Podfile'): raise Failed('the project gets libraries with CocoaPods, which is not supported: only Swift packages are')
    l = [x for x in l if os.path.exists(x + '/project.pbxproj')]; apps = [x for x in l if 'com.apple.product-type.application"' in open(x + '/project.pbxproj', encoding='utf8', errors='replace').read()]
    return (apps or l or [None])[0]

def convert(project, release=False, target=None, say=print):
    """Makes the package and gives its folder"""
    said = set(); tell = say
    def say(x):
        if x not in said: said.add(x); tell(x)
    p = Project(project, release, say); kind = lambda x: x.get('productType', '').removeprefix('com.apple.product-type.'); left = {}
    def on(t): s = p.get(t, 'SDKROOT'), p.get(t, 'SUPPORTED_PLATFORMS'); s = ' '.join(' '.join(x) if isinstance(x, list) else x for x in s); return 'iphone' in s or 'auto' in s and 'macosx' not in s or not s.strip()
    apps = [(k, x) for k, x in p.targets if kind(x) in ('application', 'application.on-demand-install-capable') and on(k)]
    if target:
        apps = [(k, x) for k, x in apps if x['name'] == target]
        if not apps: raise Failed(f'the project has no app "{target}" for iOS')
    if not apps: raise Failed('the project has no app for iOS')
    base = os.path.basename(p.path)[:-10]; app = next((k for k, x in apps if x['name'] == base), apps[0][0])
    if len(apps) > 1: say(f'The project has {len(apps)} apps; this is {p.o[app]["name"]}. Another: --target ' + ' or '.join(x['name'] for k, x in apps if k != app))
    product = {x.get('productReference'): k for k, x in p.targets}
    def uses(t):
        x = p.o[t]; r = [d['target'] for d in (p.o[k] for k in x.get('dependencies') or [] if k in p.o) if d.get('target') in p.o and p.mine(d)]
        for ph in (p.o[k] for k in x['buildPhases'] if k in p.o):
            if ph['isa'] in ('PBXFrameworksBuildPhase', 'PBXCopyFilesBuildPhase'): r += [product[f['fileRef']] for f in (p.o[k] for k in ph.get('files') or [] if k in p.o) if f.get('fileRef') in product and p.mine(f)]
        return list(dict.fromkeys(k for k in r if p.o[k]['isa'] == 'PBXNativeTarget' and k != t))
    ext = []; libs = []; todo = [app]; seen = {app}
    while todo:
        t = todo.pop(0)
        for k in uses(t):
            if k in seen: continue
            q = kind(p.o[k])
            if q in ('app-extension', 'extensionkit-extension', 'app-extension.intents-service', 'app-extension.messages') and t == app:
                if q == 'extensionkit-extension': left['ExtensionKit extensions'] = left.get('ExtensionKit extensions', 0) + 1; continue
                if on(k): ext.append(k)
                else: continue
            elif q in ('framework', 'library.static', 'framework.static', 'library.dynamic', 'bundle'): libs.append(k)
            elif 'watch' in q: left['watch apps'] = left.get('watch apps', 0) + 1; continue
            else: continue
            seen.add(k); todo.append(k)
    every = [app, *ext, *libs]; mod = {}; want = {}; targets = []; deps = {}; plists = {}; resources = {}; min = p.get(app, 'IPHONEOS_DEPLOYMENT_TARGET') or '17.0'; new = int(min.split('.')[0]) >= 17; low = min
    for t in every:
        m = p.get(t, 'PRODUCT_MODULE_NAME') or c99(p.o[t]['name'])
        mod[t] = m if m not in mod.values() else m + '_' + c99(p.o[t]['name'])
    data = {t: p.files(t) for t in every}
    def miss(k, n=1): left[k] = left.get(k, 0) + n
    def dependency(k, t):
        x = p.o[k]; n = x['productName']; r = p.o.get(x.get('package'))
        if n.startswith('plugin:'): return miss('build plugins')
        # A project keeps leftovers of packages it no longer has, and does not always say which package it is: one that it does have, of the product's name or else of the leftover's
        have = [p.o[y] for y in p.root.get('packageReferences', []) if y in p.o] or [y for y in p.o.values() if y['isa'] == 'XCRemoteSwiftPackageReference']; name = lambda y: os.path.basename(y.get('repositoryURL', y.get('relativePath', '')).rstrip('/')).removesuffix('.git').lower()
        if r not in have and n not in p.packages(): r = next((y for y in have if name(y) == n.lower()), None) or next((y for y in have if r and name(y) == name(r)), r)
        if r and r['isa'] == 'XCRemoteSwiftPackageReference':
            u = r['repositoryURL']; q = r.get('requirement') or {}; i = os.path.basename(u.rstrip('/')).removesuffix('.git'); v = {'upToNextMajorVersion': f'from: "{q.get("minimumVersion")}"', 'upToNextMinorVersion': f'.upToNextMinor(from: "{q.get("minimumVersion")}")', 'exactVersion': f'exact: "{q.get("version")}"', 'versionRange': f'"{q.get("minimumVersion")}"..<"{q.get("maximumVersion")}"', 'branch': f'branch: "{q.get("branch")}"', 'revision': f'revision: "{q.get("revision")}"'}[q.get('kind', 'branch')]
            deps[i.lower()] = f'.package(url: {quote(u)}, {v})'
        else:
            d = os.path.normpath(os.path.join(p.dir, r['relativePath'])).replace('\\', '/') if r and r.get('relativePath') else p.packages().get(n)
            if not d: raise Failed(f'no package has the product {n}, which {p.o[t]["name"]} uses')
            i = os.path.basename(d); deps[i.lower()] = f'.package(path: {quote(d)})'
        return f'.product(name: {quote(n)}, package: {quote(i)})'
    def tree(f, to):
        if os.path.isdir(f):
            for a, _, fs in os.walk(f):
                for n in fs: want[to + a.replace('\\', '/')[len(f):] + '/' + n] = f'{a}/{n}'
        else: want[to] = f
    for t in every:
        src, res, link, prod, scripts, plist = data[t]; m = mod[t]; at = f'Sources/{m}'; needs = [x for x in (dependency(k, t) for k in {p.o[k]['productName']: k for k in prod}.values()) if x]; q = lambda k: p.get(t, k); names = [mod[k] for k in uses(t) if k in libs]
        for s in scripts: left.setdefault('scripts', []).append(s)
        rel = lambda f: os.path.relpath(f, p.dir).replace('\\', '/').replace('../', '_/')
        gone = [f for f in src if not os.path.exists(f)]
        for f in gone: say(f'{rel(f)} is missing')
        src = [f for f in src if f not in gone]
        for f in src + res:
            if os.path.splitext(f)[1] in MAC and not re.search(r'launch.?screen', os.path.basename(f), re.I): miss(MAC[os.path.splitext(f)[1]])
        swift = [f for f in src if f.endswith('.swift')]; c = [f for f in src if os.path.splitext(f)[1] in SOURCE - {'.swift'}]; heads = [f for f in p.walk(p.dir) if f.endswith(tuple(HEADER)) and '/xtool/' not in f[len(p.dir):]] if c or q('SWIFT_OBJC_BRIDGING_HEADER') else []
        swift_c = [f'"-I{d}"' for d in dict.fromkeys(os.path.dirname(f) for f in heads)]; link_ = []
        for k in link:
            f = p.o[k]; n = os.path.basename(f.get('path') or f.get('name') or ''); w = p.where(k)
            if k in product: continue
            if n.endswith('.framework') and f.get('sourceTree') in ('SDKROOT', 'DEVELOPER_DIR'): link_.append(f'.linkedFramework({quote(n[:-10])})') if n[:-10] not in ('QuickLookUI', 'AppKit', 'Cocoa') else None
            elif n.endswith(('.tbd', '.dylib')) and n.startswith('lib') and f.get('sourceTree') in ('SDKROOT', 'DEVELOPER_DIR'): link_.append(f'.linkedLibrary({quote(n.rsplit(".", 1)[0][3:])})')
            elif n.endswith('.xcframework') and w and os.path.isdir(w):
                tree(w, 'Binary/' + n); b = f'.binaryTarget(name: {quote(n[:-12])}, path: {quote("Binary/" + n)})'; names.append(n[:-12])
                if b not in targets: targets.append(b)
            elif w and os.path.exists(w): miss('ready-made libraries (' + n + ')')
        lang = q('SWIFT_VERSION').split('.')[0] or '5'; s = [f'.swiftLanguageMode(.v{lang if lang in ("5", "6") else "5"})']
        for d in dict.fromkeys(flags(q('SWIFT_ACTIVE_COMPILATION_CONDITIONS')) + ([] if release else ['DEBUG'])): s.append(f'.define({quote(d)})')
        if q('SWIFT_DEFAULT_ACTOR_ISOLATION') == 'MainActor': s.append('.defaultIsolation(MainActor.self)')
        up = {'DisableOutwardActorInference': lang != '6', 'GlobalActorIsolatedTypesUsability': lang != '6', 'InferSendableFromCaptures': lang != '6', 'InferIsolatedConformances': True, 'NonisolatedNonsendingByDefault': True} if yes(q('SWIFT_APPROACHABLE_CONCURRENCY')) else {}; up = [k for k, v in up.items() if v]
        up += [{'ExistentialAny': 'ExistentialAny'}.get(n, n) for n in (''.join(w.capitalize() for w in k[23:].split('_')) for l in p.level(t) for k in l if k.startswith('SWIFT_UPCOMING_FEATURE_') and yes(q(k))) if n not in ('6_0', '60')]
        for f in dict.fromkeys(up): s.append(f'.enableUpcomingFeature({quote(f)})')
        o = flags(q('OTHER_SWIFT_FLAGS')); bad = {'-warnings-as-errors', '-warn-concurrency'}; o = [x for x in o if x and x not in bad]
        if o: s.append(f'.unsafeFlags([{", ".join(map(quote, o))}])')
        b = q('SWIFT_OBJC_BRIDGING_HEADER')
        if b and swift: s.append('.unsafeFlags([' + ', '.join(['"-import-objc-header"', quote(os.path.normpath(os.path.join(p.dir, b)).replace('\\', '/')), *(x for y in swift_c for x in ('"-Xcc"', y))]) + '])')
        cats = [f for f in res if f.endswith('.xcassets')]; gen = symbols([f for u in [t] for f in cats], int((q('IPHONEOS_DEPLOYMENT_TARGET') or min).split('.')[0]) >= 17 and new) if swift and q('ASSETCATALOG_COMPILER_GENERATE_ASSET_SYMBOLS') != 'NO' else None
        for f in swift: want[f'{at}/{rel(f)}'] = f
        if gen: want[f'{at}/GeneratedAssetSymbols.swift'] = gen.encode()
        if c:
            if swift and any(re.search(rb'#\s*(?:import|include)\s*[<"][^>"]*-Swift\.h[>"]', open(f, 'rb').read()) for f in c + [h for h in heads if h not in c]): raise Failed(f'{p.o[t]["name"]} mixes Swift and Objective-C both ways (it imports …-Swift.h), which is not supported yet')
            cm = m + '_ObjC' if swift else m; ca = f'Sources/{cm}'
            for f in c: want[f'{ca}/{rel(f)}'] = f
            pub = [h for h in heads if t in libs and os.path.commonpath([h, os.path.dirname(c[0])]) != os.path.normpath(p.dir)]; want[f'{ca}/include/{cm}_.h'] = b''
            for h in pub: want[f'{ca}/include/{m}/{os.path.basename(h)}'] = h
            x = [*swift_c]; pre = q('GCC_PREFIX_HEADER')
            if pre: x += ['"-include"', quote(os.path.normpath(os.path.join(p.dir, pre)).replace('\\', '/'))]
            for d in flags(q('GCC_PREPROCESSOR_DEFINITIONS')): x.append(quote('-D' + d))
            if q('CLANG_ENABLE_OBJC_ARC') == 'NO': x.append('"-fno-objc-arc"')
            targets.append(f'.target(name: {quote(cm)}, dependencies: [{", ".join([*needs, *map(quote, names)])}], path: {quote(ca)}, publicHeadersPath: "include", cSettings: [.unsafeFlags([{", ".join(x)}])], cxxSettings: [.unsafeFlags([{", ".join(x)}])], linkerSettings: [{", ".join(link_)}])')
            if swift: names.append(cm)
        if swift or not c:
            if not swift:
                if t in libs and not src: want[f'{at}/empty.swift'] = b''
                elif t not in libs: raise Failed(f'{p.o[t]["name"]} has no source files')
            targets.append(f'.target(name: {quote(m)}, dependencies: [{", ".join([*needs, *map(quote, names)])}], path: {quote(at)}, swiftSettings: [{", ".join(s)}], linkerSettings: [{", ".join(link_)}])')
        r = resources.setdefault(t if t in ext else app, {})                                        # what frameworks bring goes into the app
        for f in res:
            e = os.path.splitext(f)[1]; n = os.path.basename(f)
            if e in MAC or not os.path.exists(f) or e in ('.framework', '.xcframework'): continue
            to = f'Resources/{mod[t if t in ext else app]}/'; d = os.path.basename(os.path.dirname(f))
            if d.endswith('.lproj'): n = f'{d}/{n}'
            if e == '.xcassets':
                while n in r and r[n] != f: n = '_' + n
            tree(f, to + n); r[n.split('/')[0]] = f
        if t not in libs: plists[t] = info(p, t, plist, t == app); want[f'{m}-Info.plist'] = plistlib.dumps(plists[t])
        if t in ext and plists[t].get('EXAppExtensionAttributes'): miss('ExtensionKit extensions')
        v = q('IPHONEOS_DEPLOYMENT_TARGET')
        if v and t in ext and tuple(map(int, v.split('.'))) > tuple(map(int, low.split('.'))): low = v
    if plists[app].get('UIMainStoryboardFile'): raise Failed('the app begins with a storyboard, which only a Mac can compile')
    bid = p.get(app, 'PRODUCT_BUNDLE_IDENTIFIER') or 'com.example.' + mod[app]; bid = re.sub(r'[^A-Za-z0-9.-]', '-', bid).strip('.')
    y = [f'version: 1', f'bundleID: {bid}', f'product: {mod[app]}', f'infoPath: {mod[app]}-Info.plist']
    def rs(t, pad=''): l = [f'{pad}  - {quote(f"Resources/{mod[t]}/{n}")}' for n in sorted(resources.get(t, {}))]; return [pad + 'resources:'] + l if l else []
    y += rs(app)
    if ext:
        y.append('extensions:')
        for t in ext: b = p.get(t, 'PRODUCT_BUNDLE_IDENTIFIER') or f'{bid}.{mod[t]}'; y += [f'  - product: {mod[t]}', f'    bundleID: {re.sub(r"[^A-Za-z0-9.-]", "-", b)}', f'    infoPath: {mod[t]}-Info.plist', *rs(t, '    ')]
    want['xtool.yml'] = ('\n'.join(y) + '\n').encode(); nl = ',\n    '
    want['Package.swift'] = f'''// swift-tools-version: 6.2
// Made by vPhone Launcher from {os.path.basename(p.path)}: changes here are lost
import PackageDescription
let package = Package(name: {quote(mod[app] + "-Xcode")}, defaultLocalization: {quote(p.root.get("developmentRegion") or "en")}, platforms: [.iOS({quote(low)})],
  products: [{", ".join(f".library(name: {quote(mod[t])}, targets: [{quote(mod[t])}])" for t in [app, *ext])}],
  dependencies: [
    {nl.join(v for _, v in sorted(deps.items()))}
  ],
  targets: [
    {nl.join(targets)}
  ])
'''.encode()
    to = p.dir + '/xtool/xcode'; os.makedirs(to, exist_ok=True)
    if not os.path.exists(p.dir + '/xtool/.gitignore'): open(p.dir + '/xtool/.gitignore', 'w').write('*\n')
    sync(want, to)
    for l in (p.path + '/project.xcworkspace/xcshareddata/swiftpm/Package.resolved', *(f'{p.dir}/{x}/xcshareddata/swiftpm/Package.resolved' for x in os.listdir(p.dir) if x.endswith('.xcworkspace'))):
        if os.path.exists(l): shutil.copyfile(l, to + '/Package.resolved'); break
    say(f'{p.o[app]["name"]} from {os.path.basename(p.path)}' + (f', with {len(ext)} extension{"s" * (len(ext) > 1)}' if ext else ''))
    if left: say('Left out: ' + ', '.join(f'{len(v)} build script{"s" * (len(v) > 1)} ({", ".join(v)})' if k == 'scripts' else f'{v} {k}' for k, v in left.items()))
    return to

if __name__ == '__main__':
    import sys
    try: print(convert(find(sys.argv[1]) or sys.exit('no project there'), '--release' in sys.argv))
    except Failed as x: sys.exit(str(x))
