"""Makes a compiled asset catalog (Assets.car) of .xcassets folders, which otherwise only Apple's actool on a Mac does: colours, symbols, data sets, pictures as PDF, SVG, JPEG and PNG, each also for
dark mode and high contrast. The file is a BOM store (big-endian) with trees of keys and values (little-endian). What is not in it is said in Catalog.left."""
import json, os, re, struct, zlib
import xml.etree.ElementTree as ET
import sys; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import draw
from draw import matrix, mul, put, shape, tag

KEYS = (7, 12, 15, 16, 26, 27, 25, 17, 1, 2, 10)      # appearance, scale, idiom, subtype, weight, size, target, identifier, element, part, state
LOOKS = ('UIAppearanceAny', 'UIAppearanceDark', 'UIAppearanceHighContrastAny', 'UIAppearanceHighContrastDark')
IDIOMS = {'universal': 0, 'iphone': 1, 'ipad': 2, 'tv': 3, 'car': 4, 'watch': 5}
SPACES = {'srgb': 1, 'gray-gamma-22': 2, 'display-p3': 3, 'extended-srgb': 4, 'extended-linear-srgb': 5, 'extended-gray': 6}
SYSTEM = {'systemRed': 'ff3b30', 'systemOrange': 'ff9500', 'systemYellow': 'ffcc00', 'systemGreen': '34c759', 'systemMint': '00c7be', 'systemTeal': '30b0c7', 'systemCyan': '32ade6', 'systemBlue': '007aff', 'systemIndigo': '5856d6', 'systemPurple': 'af52de',
          'systemPink': 'ff2d55', 'systemBrown': 'a2845e', 'systemGray': '8e8e93', 'label': '000000', 'systemBackground': 'ffffff', 'secondarySystemBackground': 'f2f2f7', 'tertiarySystemBackground': 'ffffff'}
WEIGHTS = ('Ultralight', 'Thin', 'Light', 'Regular', 'Medium', 'Semibold', 'Bold', 'Heavy', 'Black')

def load(d):
    try: return json.load(open(d + '/Contents.json', encoding='utf-8-sig'))
    except (OSError, ValueError): return {}

# ---- pictures

def sizes(b, kind):
    if b[:8] == b'\x89PNG\r\n\x1a\n': return struct.unpack('>II', b[16:24])
    if b[:2] == b'\xff\xd8':
        i = 2
        while i < len(b) - 8:
            if b[i] != 255: i += 1; continue
            if 0xc0 <= b[i + 1] <= 0xcf and b[i + 1] not in (0xc4, 0xc8, 0xcc): h, w = struct.unpack('>HH', b[i + 5:i + 9]); return w, h
            i += 1 if b[i + 1] == 255 else 2 if 0xd0 <= b[i + 1] <= 0xd9 else 2 + struct.unpack('>H', b[i + 2:i + 4])[0]
    l = [struct.unpack('>II', b[m.end() + 4:m.end() + 12]) for m in re.finditer(b'ispe', b[:1 << 20])]                  # HEIC: a picture of tiles names its own size too
    if b[4:8] == b'ftyp' and l: return max(l)
    if b[:6] in (b'GIF87a', b'GIF89a'): return struct.unpack('<HH', b[6:10])
    raise ValueError(f'a {kind[1:]} picture')

# ---- symbols: a template holds each weight and size on one sheet; a catalog holds them apart, for 17 points, with their place between the guides

def points(e, m, box):
    m = mul(m, matrix(e.get('transform')))
    for p, _ in shape(e): box += put(m, p)
    for c in e: points(c, m, box)
def symbol(b):
    """[(weight 1 to 9, size 1 to 3, its SVG, its measures)] of a template"""
    ET.register_namespace('', 'http://www.w3.org/2000/svg'); root = ET.fromstring(b); at = {}; style = [e for e in root.iter() if tag(e) == 'style']; r = []; version = 2.0
    def walk(e, m):
        n = mul(m, matrix(e.get('transform')))
        if e.get('id'): at.setdefault(e.get('id'), (e, m, n))
        for c in e: walk(c, n)
    walk(root, (1, 0, 0, 1, 0, 0)); m = re.search(rb'Template v\.?\s*(\d+(?:\.\d+)?)', b); version = float(m[1]) if m else version
    def guide(n, axis):
        if n not in at: return None
        e, _, m = at[n]; x, y = float(e.get('x1') or 0), float(e.get('y1') or 0); return m[0] * x + m[2] * y + m[4] if axis == 'x' else m[1] * x + m[3] * y + m[5]
    for i, w in enumerate(WEIGHTS):
        for j, s in enumerate('SML'):
            z = 1.0; have = s
            if f'{w}-{s}' not in at:                                                 # one that was drawn in one size: the others are made from it, about the middle of the capitals
                if f'{w}-S' not in at or any(f'{q}-{s}' in at for q in WEIGHTS): continue
                z = {'M': 1.277, 'L': 1.648}[s]; s = 'S'
            e, m, _ = at[f'{w}-{s}']; box = []; points(e, m, box); base = guide('Baseline-' + s, 'y'); cap = guide('Capline-' + s, 'y')
            if not box or base is None or cap is None: continue
            x0, x1 = min(x for x, _ in box), max(x for x, _ in box); y0, y1 = min(y for _, y in box), max(y for _, y in box); mid = (base + cap) / 2; k = .17; left = guide(f'left-margin-{w}-{s}', 'x'); right = guide(f'right-margin-{w}-{s}', 'x')
            if left is None: left = guide('left-margin', 'x') if s == 'S' and w == 'Regular' else None; right = guide('right-margin', 'x') if left is not None else None
            if z != 1: m = mul((z, 0, 0, z, 0, mid - mid * z), m); x0, x1, y0, y1 = x0 * z, x1 * z, mid + (y0 - mid) * z, mid + (y1 - mid) * z; left = left and left * z; right = right and right * z
            wide = 1.4829 if have == 'L' else 1.1621; g = ET.Element('{http://www.w3.org/2000/svg}svg', {'viewBox': f'0 0 {(x1 - x0) * k:.6g} {(y1 - y0) * k:.6g}', 'version': '1.1'}); o = mul((k, 0, 0, k, -x0 * k, -y0 * k), m)
            if style: d = ET.SubElement(g, '{http://www.w3.org/2000/svg}defs'); d.extend(style)
            t = ET.SubElement(g, '{http://www.w3.org/2000/svg}g', {'transform': 'matrix(' + ' '.join(f'{v:.7g}' for v in o) + ')'}); t.append(e)
            r.append((i + 1, j + 1, ET.tostring(g, encoding='UTF-8', xml_declaration=True), (y1 * k - base * k, (base - cap) * k, version, (x0 - left) * k if left is not None else 0, wide, (right - x1) * k if right is not None else 0, wide, 0.0)))
    return r, bool(re.search(rb'hierarchical-\d|multicolor-\d', b))

# ---- the file


def entry(name, pix=b'\0\0\0\0', layout=0, data=b'', w=0, h=0, scale=0, flags=0, space=0, more=()):
    t = [*more, (1004, struct.pack('<If', 0, 0.0 if layout == 1009 else 1.0)), (1006, struct.pack('<I', 1))]
    if w: t = [(1001, struct.pack('<5I', 1, 0, 0, w, h)), (1003, struct.pack('<7I', 1, 0, 0, 0, 0, w, h)), *t, *([(1007, struct.pack('<I', w * 4))] if pix == b'ARGB' else [])]
    t = b''.join(struct.pack('<II', k, len(v)) + v for k, v in t)
    return b'ISTC' + struct.pack('<5I', 1, flags, w, h, scale) + pix[::-1] + struct.pack('<II', space, 0) + struct.pack('<HH', layout, 0) + name.encode()[:127].ljust(128, b'\0') + struct.pack('<4I', len(t), 1, 0, len(data)) + t + data
def raw(b): return b'DWAR' + struct.pack('<II', 0, len(b)) + b

class Catalog:
    def __init__(self): self.names = {}; self.all = {}; self.left = {}; self.seen = set()
    def miss(self, what): self.left[what] = self.left.get(what, 0) + 1
    def add(self, name, part, value, look=0, scale=1, idiom=0, weight=0, size=0, target=0):
        if name not in self.names:
            i = zlib.crc32(name.encode()) & 0xffff or 1
            while i in self.seen: i = i % 0xffff + 1
            self.seen.add(i); self.names[name] = (i, part, target)
        self.all[(look, scale, idiom, 0, weight, size, target, self.names[name][0], 85, part, 0)] = value
    def folder(self, d, space=''):
        """All of a catalog"""
        j = load(d)
        if (j.get('properties') or {}).get('provides-namespace') and not d.endswith('.xcassets'): space += os.path.basename(d) + '/'
        for n in sorted(os.listdir(d)):
            p = f'{d}/{n}'; s, k = os.path.splitext(n)
            if not os.path.isdir(p): continue
            try:
                if k == '.colorset': self.colour(space + s, load(p))
                elif k == '.symbolset': self.symbol(space + s, load(p), p)
                elif k == '.dataset': self.data(space + s, load(p), p)
                elif k == '.imageset': self.picture(space + s, load(p), p)
                elif k in ('.appiconset', '.solidimagestack', '.imagestack', '.brandassets', '.launchimage', '.stickerpack', '.complicationset'): pass
                elif k: self.miss(k[1:])
                else: self.folder(p, space)
            except (ValueError, KeyError, IndexError, OSError, ET.ParseError, zlib.error) as x: self.miss(f'{space}{s} ({x})')
    @staticmethod
    def look(x):
        r = 0
        for a in x.get('appearances') or []:
            if (a.get('appearance'), a.get('value')) == ('luminosity', 'dark'): r |= 1
            elif (a.get('appearance'), a.get('value')) == ('contrast', 'high'): r |= 2
            elif a.get('value') != 'light': return None
        return r
    def colour(self, name, j):
        for x in j.get('colors') or []:
            c = x.get('color'); look = self.look(x); idiom = IDIOMS.get(x.get('idiom'))
            if not c or look is None or idiom is None: continue
            if 'reference' in c: n = c['reference']; v = SYSTEM.get(n.removesuffix('Color'), '000000'); v = [int(v[i:i + 2], 16) / 255 for i in (0, 2, 4)] + [1.0]; e = n.encode(); data = b'RLOC' + struct.pack('<III4d', 1, 0x101, 4, *v) + b'RLOC' + struct.pack('<II', 1, len(e)) + e
            else:
                def number(s): s = str(s); return int(s, 16) / 255 if s[:2] == '0x' else float(s) if '.' in s else int(s) / 255
                q = c['components']; v = [number(q[k]) for k in (('white', 'alpha') if 'white' in q else ('red', 'green', 'blue', 'alpha'))]; data = b'RLOC' + struct.pack('<III', 1, SPACES.get(c.get('color-space', 'srgb'), 1), len(v)) + struct.pack(f'<{len(v)}d', *v)
            self.add(name, 217, entry(name, layout=1009, data=data), look, 1, idiom)
    def data(self, name, j, d):
        for x in j.get('data') or []:
            if x.get('filename') and x.get('idiom') in IDIOMS:
                u = x.get('universal-type-identifier', 'public.data').encode() + b'\0'
                self.add(name, 181, entry('CoreStructuredImage', b'DATA', 1000, raw(open(f'{d}/{x["filename"]}', 'rb').read()), scale=100, more=[(1005, struct.pack('<II', len(u), 0)[:8] + u)]), 0, 1, IDIOMS[x['idiom']])
    def symbol(self, name, j, d):
        for x in j.get('symbols') or []:
            if x.get('filename') and x.get('idiom') in IDIOMS:
                l, layered = symbol(open(f'{d}/{x["filename"]}', 'rb').read())
                if not l: raise ValueError('no symbol in the template')
                for w, s, svg, m in l: self.add(name, 59, entry(x['filename'], b'SVG ', 1017, raw(svg), scale=100, flags=4, more=[(1018, struct.pack('<II8f', 7 if layered else 3, 17, *m)), (1019, struct.pack('<III', 1, 0, 0))]), 0, 1, IDIOMS[x['idiom']], w, s, 5)
    @staticmethod
    def pixels(f, w, h, px, scale, flags): return entry(f, b'ARGB', 12, b'MLEC' + struct.pack('<III', 0, 0, len(px)) + px, w, h, 100 * scale, flags, 1)
    def picture(self, name, j, d):
        o = j.get('properties') or {}; mode = {'template': 8, 'original': 0}.get(o.get('template-rendering-intent'), 0x10); l = []
        for x in j.get('images') or []:
            f = x.get('filename'); look = self.look(x)
            if f and look is not None and x.get('idiom') in IDIOMS and os.path.exists(f'{d}/{f}') and x.get('display-gamut') != 'display-P3' and not any(k in x for k in ('width-class', 'height-class', 'language-direction', 'graphics-feature-set', 'memory')): l.append((f, look, x))
        if not l: return self.miss('empty pictures') if j.get('images') and any(x.get('filename') for x in j['images']) else None
        for f, look, x in l:
            b = f'{d}/{f}'; e = os.path.splitext(f)[1].lower(); s = int(float((x.get('scale') or '1x').rstrip('x'))); i = IDIOMS[x['idiom']]
            b = open(b, 'rb').read()
            if e in ('.svg', '.pdf'):
                for t in (2, 3) if s == 1 else (s,): w, h, px = (draw.pdf if e == '.pdf' else draw.svg)(b, t / s); self.add(name, 181, self.pixels(f, w, h, px, t, mode | (0x104 if o.get('preserves-vector-representation') else 4)), look, t, i)
                if o.get('preserves-vector-representation'): self.all[(look, 1, i, 0, 0, 0, 0, self.names[name][0], 85, 42, 0)] = entry(f, b'PDF ' if e == '.pdf' else b'SVG ', 9, raw(b), flags=4)
            else: w, h = sizes(b, e); self.add(name, 181, entry(f, b'JPEG', 12, raw(b), w, h, 100 * s, mode, 1), look, s, i)          # iOS sees by itself what kind of picture it is
    def write(self, to):
        """False if there is nothing to write"""
        if not self.all: return False
        blocks = [b'']; var = []
        def put(b): blocks.append(b); return len(blocks) - 1
        def tree(name, items, size=4096, numbers=False):
            while 12 + 8 * len(items) + 4 > size: size *= 2
            leaf = struct.pack('>HHII', 1, len(items), 0, 0)
            t = put(b''); c = put(b'')
            for k, v in items: v = put(v); leaf += struct.pack('>II', v, k if numbers else put(k))
            blocks[c] = leaf.ljust(size, b'\0'); blocks[t] = b'tree' + struct.pack('>IIIIB', 1, c, size, len(items), numbers) + b'\0' * 8; var.append((name, t))
        used = [i for i, a in enumerate(KEYS) if a in (12, 15, 16, 17, 1, 2, 10) or any(k[i] for k in self.all)]
        var.append(('CARHEADER', put(b'RATC' + struct.pack('<IIII', 975, 17, 0, len(self.all)) + b'@(#)PROGRAM:CoreUI  PROJECT:CoreUI-975\n'.ljust(128, b'\0') + b'vPhone Launcher'.ljust(256, b'\0') + b'\0' * 16 + struct.pack('<IIII', 0, 2, 1, 2))))
        tree('RENDITIONS', sorted((struct.pack(f'<{len(used)}H', *(k[i] for i in used)), v) for k, v in self.all.items()))
        tree('FACETKEYS', sorted((n.encode(), struct.pack('<HH', 0, 0) + struct.pack('<H', 4 if t else 3) + struct.pack('<6H', 1, 85, 2, p, 17, i) + (struct.pack('<HH', 25, t) if t else b'')) for n, (i, p, t) in self.names.items()))
        tree('APPEARANCEKEYS', sorted((LOOKS[i].encode(), struct.pack('<H', i)) for i in {0} | {k[0] for k in self.all}))
        var.append(('KEYFORMAT', put(b'tmfk' + struct.pack('<II', 0, len(used)) + b''.join(struct.pack('<I', KEYS[i]) for i in used))))
        var.append(('EXTENDED_METADATA', put(b'META' + b''.ljust(256, b'\0') + b'26.0'.ljust(256, b'\0') + b'ios'.ljust(256, b'\0') + b'vPhone Launcher'.ljust(256, b'\0'))))
        maps = {}
        for k in self.all:
            m = maps.setdefault(k[7], [0] * len(used))
            for n, i in enumerate(used): m[n] = 0xffffffff if KEYS[i] in (7, 17, 1, 2) else m[n] | 1 << k[i]
        tree('BITMAPKEYS', [(i, struct.pack('<IIII', 1, 0, 4 + 4 * len(m), len(m)) + struct.pack(f'<{len(m)}I', *m)) for i, m in sorted(maps.items())], 1024, True)
        body = bytearray(); at = [(0, 0)]
        for b in blocks[1:]: body += b'\0' * (-len(body) % 16); at.append((512 + len(body), len(b))); body += b
        body += b'\0' * (-len(body) % 16); v = struct.pack('>I', len(var)) + b''.join(struct.pack('>IB', k, len(n)) + n.encode() for n, k in var); vo = 512 + len(body); body += v; body += b'\0' * (-len(body) % 16)
        n = max(256, len(at)); x = struct.pack('>I', n) + b''.join(struct.pack('>II', *a) for a in at) + b'\0' * 8 * (n - len(at)) + b'\0' * 20; io = 512 + len(body)
        with open(to, 'wb') as f: f.write((b'BOMStore' + struct.pack('>6I', 1, len(blocks) - 1, io, len(x), vo, len(v))).ljust(512, b'\0') + body + x)
        return True

if __name__ == '__main__':
    import sys
    c = Catalog()
    for d in sys.argv[2:]: c.folder(d)
    print(c.write(sys.argv[1]), len(c.names), 'names', len(c.all), 'entries', c.left)
