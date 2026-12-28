"""Draws SVG and PDF pictures, as far as icons need it: paths, strokes, plain colours, gradients, clips, transparency. An asset catalog wants them as pixels too. What it cannot do raises Unable."""
import json, math, os, re, struct, zlib
import xml.etree.ElementTree as ET
class Unable(ValueError): pass
NUM = r'[-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?'; ID = (1, 0, 0, 1, 0, 0); XL = '{http://www.w3.org/1999/xlink}href'

def nums(s): return [float(x) for x in re.findall(NUM, s or '')]
def mul(m, n): a, b, c, d, e, f = m; g, h, i, j, k, l = n; return a * g + c * h, b * g + d * h, a * i + c * j, b * i + d * j, a * k + c * l + e, b * k + d * l + f
def put(m, p): return [(m[0] * x + m[2] * y + m[4], m[1] * x + m[3] * y + m[5]) for x, y in p]
def back(m):
    a, b, c, d, e, f = m; q = a * d - b * c
    if not q: raise Unable('a flat shape')
    return d / q, -b / q, -c / q, a / q, (c * f - d * e) / q, (b * e - a * f) / q
def matrix(s):
    m = ID
    for f, v in re.findall(r'(\w+)\s*\(([^)]*)\)', s or ''):
        v = nums(v)
        if f == 'matrix': n = v
        elif f == 'translate': n = (1, 0, 0, 1, v[0], v[1] if len(v) > 1 else 0)
        elif f == 'scale': n = (v[0], 0, 0, v[-1], 0, 0)
        elif f == 'rotate':
            t = math.radians(v[0]); n = (math.cos(t), math.sin(t), -math.sin(t), math.cos(t), 0, 0)
            if len(v) > 2: n = mul(mul((1, 0, 0, 1, v[1], v[2]), n), (1, 0, 0, 1, -v[1], -v[2]))
        elif f == 'skewX': n = (1, 0, math.tan(math.radians(v[0])), 1, 0, 0)
        elif f == 'skewY': n = (1, math.tan(math.radians(v[0])), 0, 1, 0, 0)
        else: continue
        m = mul(m, n)
    return m
def tag(e): return e.tag.split('}')[-1] if isinstance(e.tag, str) else ''

# ---- shapes: a list of (points, whether it is closed)

def cubic(p, a, b, e, n=16): return [tuple((1 - s) ** 3 * o + 3 * s * (1 - s) ** 2 * f + 3 * s * s * (1 - s) * g + s ** 3 * h for o, f, g, h in zip(p, a, b, e)) for s in (j / n for j in range(1, n + 1))]
def arc(x0, y0, rx, ry, turn, large, sweep, x, y):
    rx, ry = abs(rx), abs(ry)
    if not rx or not ry or (x0, y0) == (x, y): return [(x, y)]
    p = math.radians(turn); c, s = math.cos(p), math.sin(p); dx, dy = (x0 - x) / 2, (y0 - y) / 2; u, v = c * dx + s * dy, c * dy - s * dx; l = (u / rx) ** 2 + (v / ry) ** 2
    if l > 1: rx *= math.sqrt(l); ry *= math.sqrt(l)
    k = max(0, (rx * ry) ** 2 - (rx * v) ** 2 - (ry * u) ** 2) / ((rx * v) ** 2 + (ry * u) ** 2); k = math.sqrt(k) * (-1 if large == sweep else 1); cu, cv = k * rx * v / ry, -k * ry * u / rx
    a = math.atan2((v - cv) / ry, (u - cu) / rx); z = math.atan2((-v - cv) / ry, (-u - cu) / rx) - a; z += 2 * math.pi if sweep and z < 0 else -2 * math.pi if not sweep and z > 0 else 0
    return [(c * (cu + rx * math.cos(a + z * i / 32)) - s * (cv + ry * math.sin(a + z * i / 32)) + (x0 + x) / 2, s * (cu + rx * math.cos(a + z * i / 32)) + c * (cv + ry * math.sin(a + z * i / 32)) + (y0 + y) / 2) for i in range(1, 33)]
def path(d):
    f = re.compile(r'[\s,]*(' + NUM + ')'); flag = re.compile(r'[\s,]*([01])'); word = re.compile(r'[\s,]*([A-Za-z])'); need = {'M': 2, 'L': 2, 'H': 1, 'V': 1, 'C': 6, 'S': 4, 'Q': 4, 'T': 2, 'A': 7, 'Z': 0}
    i = 0; x = y = 0.0; r = []; p = []; c = ''; q = None; d = d or ''
    while 1:
        m = word.match(d, i)
        if m: c = m[1]; i = m.end()
        elif c in ('', 'Z', 'z'): break
        k = c.upper(); v = []
        if k not in need: break
        for j in range(need[k]):
            m = (flag if k == 'A' and j in (3, 4) else f).match(d, i)
            if not m: break
            v.append(float(m[1])); i = m.end()
        if len(v) < need[k]: break
        rel = c.islower()
        if k == 'Z':
            if p: r.append((p, True)); x, y = p[0]; p = []
            q = None; continue
        if k != 'M' and not p: p = [(x, y)]
        if k == 'H': x = v[0] + x * rel; p.append((x, y)); q = None
        elif k == 'V': y = v[0] + y * rel; p.append((x, y)); q = None
        elif k == 'A': e = v[5] + x * rel, v[6] + y * rel; p += arc(x, y, *v[:5], *e); x, y = e; q = None
        else:
            t = [(v[j] + x * rel, v[j + 1] + y * rel) for j in range(0, len(v), 2)]
            if k in 'ST': t.insert(0, (2 * x - q[1][0], 2 * y - q[1][1]) if q and q[0] == ('C' if k == 'S' else 'Q') else (x, y)); k = 'C' if k == 'S' else 'Q'
            if k == 'C': p += cubic((x, y), *t); q = ('C', t[1])
            elif k == 'Q': a, e = t; p += cubic((x, y), tuple(o + 2 / 3 * (g - o) for o, g in zip((x, y), a)), tuple(o + 2 / 3 * (g - o) for o, g in zip(e, a)), e); q = ('Q', a)
            elif k == 'M':
                if len(p) > 1: r.append((p, False))
                p = [t[0]]; c = 'l' if rel else 'L'; q = None
            else: p.append(t[0]); q = None
            x, y = t[-1]
    if len(p) > 1: r.append((p, False))
    return r
def length(s, of=1.0):
    m = re.match(r'\s*(' + NUM + r')\s*(%|\w*)', s or ''); return 0.0 if not m else float(m[1]) * (of / 100 if m[2] == '%' else {'pt': 4 / 3, 'in': 96, 'cm': 96 / 2.54, 'mm': 96 / 25.4}.get(m[2], 1))
def shape(e, w=0, h=0):
    t = tag(e); f = lambda k, of=w: length(e.get(k), of)
    if t == 'path': return path(e.get('d'))
    if t == 'rect':
        x, y, a, b = f('x'), f('y', h), f('width'), f('height', h); rx, ry = f('rx') or f('ry', h), f('ry', h) or f('rx'); rx, ry = min(rx, a / 2), min(ry, b / 2)
        if not a or not b: return []
        if not rx: return [([(x, y), (x + a, y), (x + a, y + b), (x, y + b)], True)]
        return path(f'M{x + rx} {y}H{x + a - rx}A{rx} {ry} 0 0 1 {x + a} {y + ry}V{y + b - ry}A{rx} {ry} 0 0 1 {x + a - rx} {y + b}H{x + rx}A{rx} {ry} 0 0 1 {x} {y + b - ry}V{y + ry}A{rx} {ry} 0 0 1 {x + rx} {y}Z')
    if t in ('circle', 'ellipse'): a, b = (f('r'),) * 2 if t == 'circle' else (f('rx'), f('ry', h)); return [([(f('cx') + a * math.cos(i * math.pi / 48), f('cy', h) + b * math.sin(i * math.pi / 48)) for i in range(96)], True)] if a and b else []
    if t in ('polygon', 'polyline'): v = nums(e.get('points')); return [(list(zip(v[::2], v[1::2])), t == 'polygon')] if len(v) > 3 else []
    if t == 'line': return [([(f('x1'), f('y1', h)), (f('x2'), f('y2', h))], False)]
    return []
def stroke(sub, w, cap='butt', join='miter', limit=4, dash=None, off=0):
    """Its outline as shapes that all turn the same way, so that together they fill as one"""
    r = []; h = w / 2
    def add(p):
        if sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(p, p[1:] + p[:1])) < 0: p = p[::-1]
        r.append((p, True))
    def disc(c): add([(c[0] + h * math.cos(i * math.pi / 12), c[1] + h * math.sin(i * math.pi / 12)) for i in range(24)])
    if dash and sum(dash) > 0:
        n = []; dash = dash * (1 + len(dash) % 2)
        for p, shut in sub:
            p = p + p[:1] if shut else p; i = 0; left = off % sum(dash)
            while left >= dash[i % len(dash)]: left -= dash[i % len(dash)]; i += 1
            left = dash[i % len(dash)] - left; cur = [p[0]]
            for a, b in zip(p, p[1:]):
                l = math.dist(a, b); at = 0
                while l - at > left: at += left; c = tuple(o + (g - o) * at / l for o, g in zip(a, b)); cur.append(c); (n.append((cur, False)) if i % 2 == 0 else None); cur = [c]; i += 1; left = dash[i % len(dash)] or 1e-6
                left -= l - at; cur.append(b)
            if i % 2 == 0 and len(cur) > 1: n.append((cur, False))
        sub = n
    for p, shut in sub:
        p = [a for i, a in enumerate(p) if not i or math.dist(a, p[i - 1]) > 1e-9]
        if shut and len(p) > 1 and math.dist(p[0], p[-1]) < 1e-9: p.pop()
        if len(p) < 2:
            if p and cap == 'round': disc(p[0])
            continue
        q = list(zip(p, p[1:] + p[:1] if shut else p[1:])); u = [((b[0] - a[0]) / math.dist(a, b), (b[1] - a[1]) / math.dist(a, b)) for a, b in q]
        for i, ((a, b), (x, y)) in enumerate(zip(q, u)):
            if cap == 'square' and not shut:
                if i == 0: a = (a[0] - x * h, a[1] - y * h)
                if i == len(q) - 1: b = (b[0] + x * h, b[1] + y * h)
            add([(a[0] - y * h, a[1] + x * h), (b[0] - y * h, b[1] + x * h), (b[0] + y * h, b[1] - x * h), (a[0] + y * h, a[1] - x * h)])
        for i in range(0 if shut else 1, len(q)):
            c = q[i][0]; (x0, y0), (x1, y1) = u[i - 1], u[i]; z = x0 * y1 - y0 * x1; k = x0 * x1 + y0 * y1
            if abs(z) < 1e-6 and k > 0: continue
            if join == 'round' or k > .97: disc(c); continue
            s = -1 if z > 0 else 1; a, b = (c[0] - s * y0 * h, c[1] + s * x0 * h), (c[0] - s * y1 * h, c[1] + s * x1 * h); half = math.sqrt(max(0, (1 + k) / 2))
            if join == 'miter' and half and 1 / half <= limit: mx, my = (a[0] + b[0]) / 2 - c[0], (a[1] + b[1]) / 2 - c[1]; g = h / half / max(1e-9, math.hypot(mx, my)); add([c, a, (c[0] + mx * g, c[1] + my * g), b])
            else: add([c, a, b])
        if cap == 'round' and not shut: disc(p[0]); disc(p[-1])
    return r

# ---- pixels

class Canvas:
    def __init__(self, w, h): self.w, self.h = w, h; self.px = [[0.0] * (w * 4) for _ in range(h)]
    def cover(self, sub, odd=False):
        """{row: (first, last + 1, share of each pixel)}"""
        e = []; n = 4 if self.w * self.h > 160000 else 8; r = {}; w = self.w
        for p, _ in sub:
            for (x0, y0), (x1, y1) in zip(p, p[1:] + p[:1]):
                if y0 != y1: e.append((y0, y1, x0, (x1 - x0) / (y1 - y0), 1) if y0 < y1 else (y1, y0, x1, (x1 - x0) / (y1 - y0), -1))
        if not e: return r
        rows = {}
        for y0, y1, x, k, s in e:
            for j in range(max(0, math.ceil(y0 * n - .5)), min(self.h * n, math.ceil(y1 * n - .5))): rows.setdefault(j, []).append((x + ((j + .5) / n - y0) * k, s))
        acc = {}
        for j, l in rows.items():
            l.sort(); z = 0; a = acc.setdefault(j // n, []); at = None
            for x, s in l:
                was = z & 1 if odd else z; z += s; now = z & 1 if odd else z
                if now and not was: at = x
                elif was and not now and at is not None: xa, xb = max(0, at), min(w, x); (a.append((xa, xb)) if xb > xa else None)
        for y, l in acc.items():
            if not l: continue
            lo = int(min(a for a, _ in l)); hi = min(w, math.ceil(max(b for _, b in l))); d = [0.0] * (hi - lo + 2)      # steps of a sum: whole pixels cost nothing that way
            for a, b in l:
                a -= lo; b -= lo
                for x, s in ((a, 1), (b, -1)): i = int(x); f = x - i; d[i] += s * (1 - f); d[i + 1] += s * f
            t = 0.0; c = []
            for i in range(hi - lo): t += d[i]; c.append(min(1.0, t / n) if t > 1e-6 else 0.0)
            r[y] = (lo, hi, c)
        return r
    def paint(self, cov, what, alpha=1.0, clip=()):
        """`what`: a colour, or a function that gives the row of colours"""
        for y, (lo, hi, c) in cov.items():
            for k in clip:
                if y not in k: c = None; break
                a, b, m = k[y]; c = [v * m[x - a] if a <= x < b else 0.0 for x, v in enumerate(c, lo)]
            if c is None: continue
            row = self.px[y]; p = what(y, lo, hi) if callable(what) else None
            for i, v in enumerate(c):
                if not v: continue
                r, g, b, a = p[i] if p else what; a *= v * alpha; j = (lo + i) * 4; k = 1 - a; row[j] = row[j] * k + b * a; row[j + 1] = row[j + 1] * k + g * a; row[j + 2] = row[j + 2] * k + r * a; row[j + 3] = row[j + 3] * k + a
    def over(self, o, alpha=1.0):
        for a, b in zip(self.px, o.px):
            for j in range(0, len(a), 4):
                s = b[j + 3] * alpha
                if s: k = 1 - s; a[j] = a[j] * k + b[j] * alpha; a[j + 1] = a[j + 1] * k + b[j + 1] * alpha; a[j + 2] = a[j + 2] * k + b[j + 2] * alpha; a[j + 3] = a[j + 3] * k + s
    def bytes(self): return b''.join(bytes([min(255, max(0, int(v * 255 + .5))) for v in r]) for r in self.px)

def gradient(kind, at, stops, m, spread='pad'):
    """`at`: x1 y1 x2 y2, or cx cy r fx fy; `m`: from its own space to pixels"""
    n = back(m); t = []; stops = sorted(stops, key=lambda s: s[0])
    for i in range(257):
        v = i / 256; j = next((j for j, s in enumerate(stops) if s[0] >= v), len(stops)); a, b = stops[max(0, j - 1)], stops[min(j, len(stops) - 1)]; f = (v - a[0]) / (b[0] - a[0]) if b[0] > a[0] else 0; f = min(1, max(0, f)); t.append(tuple(p + (q - p) * f for p, q in zip(a[1], b[1])))
    def pick(v): v = v % 1 if spread == 'repeat' else 1 - abs(v % 2 - 1) if spread == 'reflect' else min(1, max(0, v)); return t[int(v * 256)]
    if kind == 'linear':
        x1, y1, x2, y2 = at; dx, dy = x2 - x1, y2 - y1; l = dx * dx + dy * dy or 1e-12
        def f(y, lo, hi): return [pick(((n[0] * x + n[2] * (y + .5) + n[4] - x1) * dx + (n[1] * x + n[3] * (y + .5) + n[5] - y1) * dy) / l) for x in (i + .5 for i in range(lo, hi))]
    else:
        cx, cy, r, fx, fy = at; r = r or 1e-6; ux, uy = fx - cx, fy - cy; A = r * r - ux * ux - uy * uy
        if A <= 0: ux = uy = 0; fx, fy = cx, cy; A = r * r
        def f(y, lo, hi):
            o = []
            for x in range(lo, hi): px = n[0] * (x + .5) + n[2] * (y + .5) + n[4] - fx; py = n[1] * (x + .5) + n[3] * (y + .5) + n[5] - fy; b = px * ux + py * uy; o.append(pick((b + math.sqrt(max(0, b * b + A * (px * px + py * py)))) / A))
            return o
    return f

# ---- SVG

COLOURS = dict(x.split(':') for x in 'black:000000 white:ffffff red:ff0000 green:008000 blue:0000ff yellow:ffff00 orange:ffa500 purple:800080 gray:808080 grey:808080 silver:c0c0c0 maroon:800000 navy:000080 teal:008080 lime:00ff00 aqua:00ffff cyan:00ffff magenta:ff00ff fuchsia:ff00ff olive:808000 pink:ffc0cb brown:a52a2a gold:ffd700 tomato:ff6347 coral:ff7f50 salmon:fa8072 crimson:dc143c indigo:4b0082 violet:ee82ee turquoise:40e0d0 tan:d2b48c beige:f5f5dc ivory:fffff0 khaki:f0e68c lightgray:d3d3d3 lightgrey:d3d3d3 darkgray:a9a9a9 darkgrey:a9a9a9 dimgray:696969 whitesmoke:f5f5f5 skyblue:87ceeb steelblue:4682b4 royalblue:4169e1 dodgerblue:1e90ff'.split())
def colour(s):
    s = s.strip().lower(); s = '#' + COLOURS[s] if s in COLOURS else s
    if s[:1] == '#':
        s = s[1:]; s = ''.join(c * 2 for c in s) if len(s) in (3, 4) else s; return tuple(int(s[i:i + 2], 16) / 255 for i in (0, 2, 4)) + (int(s[6:8], 16) / 255 if len(s) == 8 else 1.0,)
    if s[:3] == 'rgb': v = re.findall(r'([-\d.]+)(%?)', s); return tuple(float(a) / (100 if b else 255) for a, b in v[:3]) + (float(v[3][0]) / (100 if v[3][1] else 1) if len(v) > 3 else 1.0,)
    if s[:6] == 'color(': v = nums(s.split(None, 1)[1]); return (*v[:3], v[3] if len(v) > 3 else 1.0)
    if s in ('currentcolor', 'inherit', 'context-fill'): return 0.0, 0.0, 0.0, 1.0
    if s == 'transparent': return 0.0, 0.0, 0.0, 0.0
    raise Unable(f'the colour {s}')
def size(root):
    v = nums(root.get('viewBox')); w, h = length(root.get('width'), v[2] if v else 100), length(root.get('height'), v[3] if v else 100); w = w or (v[2] if v else 0); h = h or (v[3] if v else 0)
    if not w or not h: raise Unable('a picture without a size')
    return w, h, v if len(v) == 4 and v[2] and v[3] else [0, 0, w, h]
def svg(b, scale):
    """(width, height, pixels) at so many pixels for a point"""
    root = ET.fromstring(b); w, h, v = size(root); W, H = max(1, round(w * scale)), max(1, round(h * scale)); c = Canvas(W, H); ids = {e.get('id'): e for e in root.iter() if e.get('id')}; css = {}
    for e in root.iter():
        if tag(e) == 'style':
            for names, d in re.findall(r'([^{}]+)\{([^}]*)\}', re.sub(r'/\*.*?\*/', '', e.text or '', flags=re.S)):
                for n in names.split(','): css.setdefault(n.strip(), {}).update(x.split(':', 1) for x in d.split(';') if ':' in x)
    k = min(W / v[2], H / v[3]); base = (k, 0, 0, k, (W - v[2] * k) / 2 - v[0] * k, (H - v[3] * k) / 2 - v[1] * k) if root.get('preserveAspectRatio') != 'none' else (W / v[2], 0, 0, H / v[3], -v[0] * W / v[2], -v[1] * H / v[3])
    own = ('fill', 'stroke', 'stroke-width', 'fill-opacity', 'stroke-opacity', 'fill-rule', 'clip-rule', 'stroke-linecap', 'stroke-linejoin', 'stroke-miterlimit', 'stroke-dasharray', 'stroke-dashoffset', 'color', 'visibility')
    def style(e, s):
        d = {a: x for a, x in e.attrib.items()}
        for n in [tag(e)] + ['.' + x for x in (e.get('class') or '').split()] + ['#' + (e.get('id') or '')]: d.update({a.strip(): x.replace('!important', '').strip() for a, x in css.get(n, {}).items()})
        d.update({a.strip(): x.replace('!important', '').strip() for a, x in (y.split(':', 1) for y in (e.get('style') or '').split(';') if ':' in y)}); return {**s, **{a: d[a] for a in own if a in d and d[a] != 'inherit'}}, d
    def ref(s): m = re.search(r'url\(["\']?#([^)"\']+)', s or ''); return ids.get(m[1]) if m else None
    def paint(s, st, m, box):
        if s == 'none': return None
        g = ref(s)
        if g is None:
            if (s or '').startswith('url'): return None
            return colour(st.get('color', 'black') if s.lower() == 'currentcolor' else s)
        t = tag(g); a = {}; stops = []; e = g
        if t not in ('linearGradient', 'radialGradient'): raise Unable(t)
        for _ in range(9):
            a = {**e.attrib, **a}
            if not stops:
                for q in e:
                    if tag(q) == 'stop': _, d = style(q, {}); x = colour(d.get('stop-color', 'black')); stops.append((min(1, max(0, length(d.get('offset'), 1))), (*x[:3], x[3] * float(d.get('stop-opacity', 1)))))
            e = ids.get((e.get(XL) or e.get('href') or '')[1:])
            if e is None: break
        if not stops: return None
        ob = a.get('gradientUnits') != 'userSpaceOnUse'; f = lambda n, z, of: length(a.get(n, z), 1 if ob else of); n = mul(m, (box[2] or 1e-6, 0, 0, box[3] or 1e-6, box[0], box[1])) if ob else m; n = mul(n, matrix(a.get('gradientTransform')))
        if t[0] == 'l': return gradient('linear', (f('x1', '0%', v[2]), f('y1', '0%', v[3]), f('x2', '100%', v[2]), f('y2', '0%', v[3])), stops, n, a.get('spreadMethod', 'pad'))
        x, y = f('cx', '50%', v[2]), f('cy', '50%', v[3]); return gradient('radial', (x, y, f('r', '50%', v[2]), f('fx', '0', v[2]) if 'fx' in a else x, f('fy', '0', v[3]) if 'fy' in a else y), stops, n, a.get('spreadMethod', 'pad'))
    def outline(e, m):
        r = []
        for q in e: n = mul(m, matrix(q.get('transform'))); q = ids.get((q.get(XL) or q.get('href') or '')[1:], q) if tag(q) == 'use' else q; r += [(put(n, p), s) for p, s in shape(q, v[2], v[3])]
        return r
    def go(e, m, s, alpha, clip, deep=0):
        t = tag(e)
        if t in ('defs', 'clipPath', 'mask', 'linearGradient', 'radialGradient', 'style', 'title', 'desc', 'metadata', 'symbol', 'marker', 'pattern', 'filter', 'namedview', '') and not (t == 'symbol' and deep) or deep > 40: return
        if t in ('text', 'image', 'foreignObject'): raise Unable({'text': 'text', 'image': 'a picture in it'}.get(t, t))
        s, d = style(e, s); m = mul(m, matrix(d.get('transform')))
        if d.get('display') == 'none': return
        alpha *= length(d.get('opacity', '1'))
        if ref(d.get('mask')) is not None: raise Unable('a mask')
        q = ref(d.get('clip-path'))
        if q is not None:
            n = mul(m, matrix(q.get('transform')))
            if q.get('clipPathUnits') == 'objectBoundingBox': raise Unable('a clip of that kind')
            clip = clip + (c.cover(outline(q, n), any((y.get('clip-rule') or s.get('clip-rule')) == 'evenodd' for y in q)),)
        if t == 'use':
            q = ids.get((e.get(XL) or e.get('href') or '')[1:])
            if q is not None: go(q, mul(m, (1, 0, 0, 1, length(e.get('x'), v[2]), length(e.get('y'), v[3]))), s, alpha, clip, deep + 1)
            return
        p = shape(e, v[2], v[3])
        if p and s.get('visibility') != 'hidden':
            xs = [x for z, _ in p for x, _ in z]; ys = [y for z, _ in p for _, y in z]; box = (min(xs), min(ys), max(xs) - min(xs), max(ys) - min(ys))
            f = paint(s.get('fill', 'black'), s, m, box) if t != 'line' else None
            if f: c.paint(c.cover([(put(m, z), k) for z, k in p], s.get('fill-rule') == 'evenodd'), f, alpha * length(s.get('fill-opacity', '1'), 1), clip)
            f = paint(s.get('stroke', 'none'), s, m, box); wide = length(s.get('stroke-width', '1'), v[2])
            if f and wide: o = stroke(p, wide, s.get('stroke-linecap', 'butt'), s.get('stroke-linejoin', 'miter'), float(s.get('stroke-miterlimit', 4)), nums(s.get('stroke-dasharray')) if s.get('stroke-dasharray', 'none') != 'none' else None, length(s.get('stroke-dashoffset'))); turn = m[0] * m[3] - m[1] * m[2] < 0; c.paint(c.cover([(put(m, z)[::-1] if turn else put(m, z), k) for z, k in o]), f, alpha * length(s.get('stroke-opacity', '1'), 1), clip)
        if t in ('svg', 'g', 'a', 'symbol', 'switch'):
            for q in e: go(q, m, s, alpha, clip, deep + 1 if t != 'g' else deep)
    go(root, base, {}, 1.0, ()); return W, H, c.bytes()

# ---- PDF

class Name(str): pass
class Ref(tuple): pass
class Stream(dict): data = b''
TOKEN = re.compile(rb'[\0\t\n\f\r ]*(?:%[^\r\n]*[\0\t\n\f\r ]*)*(<<|>>|\[|\]|\(|<|/[^\0\t\n\f\r ()<>\[\]{}/%]*|\{|\}|\)|[^\0\t\n\f\r ()<>\[\]{}/%]+)')
class PDF:
    def __init__(self, b):
        self.b = b; self.at = {}; self.got = {}
        for m in re.finditer(rb'(\d+)[\0\t\n\f\r ]+(\d+)[\0\t\n\f\r ]+obj\b', b): self.at[int(m[1])] = m.end()
        self.root = None
        for n in list(self.at):
            o = self.get(Ref((n,)))
            if isinstance(o, Stream) and o.get('Type') == 'ObjStm':
                d = self.data(o); k = [int(x) for x in d[:o['First']].split()]
                for i, a in zip(k[::2], k[1::2]): self.got.setdefault(i, self.value(d, o['First'] + a)[0])
        if b'/Encrypt' in b: raise Unable('a locked PDF')
        l = [o for o in (self.get(Ref((n,))) for n in sorted({*self.at, *self.got})) if isinstance(o, dict) and o.get('Type') == 'Page']
        if not l: raise Unable('a PDF without a page')
        self.page = l[0]
    def get(self, o):
        n = 0
        while isinstance(o, Ref) and n < 20:
            n += 1
            if o[0] not in self.got: self.got[o[0]] = None; self.got[o[0]] = self.value(self.b, self.at[o[0]])[0] if o[0] in self.at else None
            o = self.got[o[0]]
        return o
    def value(self, b, i):
        m = TOKEN.match(b, i)
        if not m: return None, len(b)
        t = m[1]; i = m.end()
        if t == b'<<':
            d = {}
            while 1:
                m = TOKEN.match(b, i)
                if not m or m[1] == b'>>': i = m.end() if m else len(b); break
                k, i = self.value(b, i); v, i = self.value(b, i); d[k] = v
            m = re.compile(rb'[\0\t\n\f\r ]*stream\r?\n').match(b, i)
            if m and b is self.b:
                n = self.get(d.get('Length')); s = Stream(d); a = m.end()
                if not isinstance(n, int) or b[a + n:a + n + 20].lstrip()[:9] != b'endstream': n = b.index(b'endstream', a) - a
                s.data = b[a:a + n]; return s, a + n
            return d, i
        if t == b'[':
            l = []
            while 1:
                m = TOKEN.match(b, i)
                if not m or m[1] == b']': return l, m.end() if m else len(b)
                v, i = self.value(b, i); l.append(v)
        if t == b'(':
            n = 1; j = i
            while n and j < len(b): c = b[j]; j += 1; n += (c == 40) - (c == 41); j += c == 92
            return b[i:j - 1], j
        if t == b'<': j = b.index(b'>', i); s = re.sub(rb'\s', b'', b[i:j]); return bytes.fromhex((s + b'0' * (len(s) % 2)).decode()), j + 1
        if t[:1] == b'/': return Name(re.sub(rb'#([0-9a-fA-F]{2})', lambda m: bytes([int(m[1], 16)]), t[1:]).decode('latin1')), i
        if re.fullmatch(rb'[-+]?\d+', t):
            m = re.compile(rb'[\0\t\n\f\r ]+(\d+)[\0\t\n\f\r ]+R\b').match(b, i); return (Ref((int(t),)), m.end()) if m else (int(t), i)
        if re.fullmatch(rb'[-+]?(\d+\.?\d*|\.\d+)', t): return float(t), i
        return {b'true': True, b'false': False, b'null': None}.get(t, t), i
    def data(self, s):
        f = self.get(s.get('Filter')); f = [f] if isinstance(f, Name) else [self.get(x) for x in f or []]; d = s.data; p = self.get(s.get('DecodeParms')); p = p if isinstance(p, list) else [p]
        for i, k in enumerate(f):
            if k != 'FlateDecode': raise Unable(k)
            d = zlib.decompressobj().decompress(d); q = self.get(p[i]) if i < len(p) else None
            if q and self.get(q.get('Predictor', 1)) >= 10:
                n = (self.get(q.get('Columns', 1)) * self.get(q.get('Colors', 1)) * self.get(q.get('BitsPerComponent', 8)) + 7) // 8; up = bytes(n); o = b''
                for a in range(0, len(d), n + 1):
                    r = d[a + 1:a + 1 + n]
                    if d[a] == 2: r = bytes(x + y & 255 for x, y in zip(r, up))
                    elif d[a]: raise Unable('a PDF of that kind')
                    o += r; up = r
                d = o
        return d
    def inherited(self, k):
        p = self.page
        for _ in range(20):
            if not p or k in p: break
            p = self.get(p.get('Parent'))
        return self.get(p.get(k)) if p else None
    def space(self, s, res):
        """How many numbers a colour has, and what makes red, green and blue of them"""
        s = self.get(s)
        if isinstance(s, Name) and s not in ('DeviceGray', 'DeviceRGB', 'DeviceCMYK', 'Pattern', 'G', 'RGB', 'CMYK'): s = self.get(self.get((res.get('ColorSpace') or {})).get(s))
        k = self.get(s[0]) if isinstance(s, list) else s
        n = self.get(self.get(s[1])['N']) if k == 'ICCBased' else {'DeviceGray': 1, 'CalGray': 1, 'G': 1, 'DeviceRGB': 3, 'CalRGB': 3, 'RGB': 3, 'DeviceCMYK': 4, 'CMYK': 4, 'Pattern': 0}.get(k)
        if k in ('Separation', 'DeviceN'): f = self.function(s[3]); _, g = self.space(s[2], res); return (1 if k == 'Separation' else len(self.get(s[1]))), lambda v: g(f(v[0]))
        if n is None: raise Unable(f'colours as {k}')
        return n, {0: None, 1: lambda v: (v[0],) * 3, 3: lambda v: tuple(v[:3]), 4: lambda v: tuple((1 - x) * (1 - v[3]) for x in v[:3])}[n]
    def function(self, f):
        f = self.get(f)
        if isinstance(f, list): l = [self.function(x) for x in f]; return lambda t: [y for g in l for y in g(t)]
        k = self.get(f['FunctionType']); dom = self.get(f['Domain'])
        if k == 2: a, b, n = self.get(f.get('C0', [0.0])), self.get(f.get('C1', [1.0])), self.get(f['N']); return lambda t: [x + (y - x) * min(1, max(0, t)) ** n for x, y in zip(a, b)]
        if k == 3:
            l = [self.function(x) for x in self.get(f['Functions'])]; bd = self.get(f['Bounds']); en = self.get(f['Encode']); e = [dom[0], *bd, dom[1]]
            def g(t): i = next((i for i, x in enumerate(bd) if t < x), len(bd)); a, b = e[i], e[i + 1]; return l[i](en[2 * i] + (en[2 * i + 1] - en[2 * i]) * ((min(b, max(a, t)) - a) / (b - a) if b > a else 0))
            return g
        if k == 0:
            d = self.data(f); n = self.get(f['Size'])[0]; bits = self.get(f['BitsPerSample']); r = self.get(f['Range']); c = len(r) // 2; q = self.get(f.get('Decode')) or r
            if bits not in (8, 16) or len(self.get(f['Size'])) > 1: raise Unable('a PDF function')
            def g(t): i = min(n - 1, max(0, round((t - dom[0]) / (dom[1] - dom[0]) * (n - 1)))) * c; return [q[2 * j] + (q[2 * j + 1] - q[2 * j]) * (d[i + j] / 255 if bits == 8 else int.from_bytes(d[(i + j) * 2:(i + j) * 2 + 2], 'big') / 65535) for j in range(c)]
            return g
        raise Unable('a PDF function')
def pdf(b, scale):
    d = PDF(b); x0, y0, x1, y1 = [d.get(x) for x in d.inherited('CropBox') or d.inherited('MediaBox')]; w, h = abs(x1 - x0), abs(y1 - y0); W, H = max(1, round(w * scale)), max(1, round(h * scale)); c = Canvas(W, H)
    def shade(s, res, m):
        s = d.get(s); k = d.get(s['ShadingType']); n, f = d.space(s['ColorSpace'], res); fn = d.function(s['Function']); at = [d.get(x) for x in d.get(s['Coords'])]; lo, hi = d.get(s.get('Domain')) or (0, 1); stops = [(i / 64, (*f(fn(lo + (hi - lo) * i / 64)), 1.0)) for i in range(65)]
        if k == 2: return gradient('linear', at, stops, m)
        if k == 3 and at[2] < 1e-6: return gradient('radial', (at[3], at[4], at[5], at[0], at[1]), stops, m)
        raise Unable('a gradient of that kind')
    def run(code, res, m, g, deep=0):
        i = 0; st = []; keep = []; sub = []; p = []; pend = None; res = d.get(res) or {}
        def flush():
            nonlocal p
            if len(p) > 1: sub.append((p, False))
            p = []
        def draw(kind, odd):
            nonlocal pend, sub
            flush()
            if 'f' in kind and g['f']: c.paint(c.cover([(put(m, z), k) for z, k in sub], odd), g['f'] if not callable(g['f']) else g['f'], g['ca'], g['clip'])
            if 's' in kind and g['s']: o = stroke(sub, max(g['w'], .5 / scale), g['cap'], g['join'], g['limit'], g['dash']); turn = m[0] * m[3] - m[1] * m[2] < 0; c.paint(c.cover([(put(m, z)[::-1] if turn else put(m, z), k) for z, k in o]), g['s'], g['CA'], g['clip'])
            if pend is not None: g['clip'] = g['clip'] + (c.cover([(put(m, z), k) for z, k in sub], pend),); pend = None
            sub = []
        while i < len(code):
            t, i = d.value(code, i)
            if not isinstance(t, bytes) or isinstance(t, Name): st.append(t); continue
            o = t.decode('latin1'); a = st; st = []
            if o == 'q': keep.append((m, dict(g)))
            elif o == 'Q': m, g = keep.pop() if keep else (m, g)
            elif o == 'cm': m = mul(m, a)
            elif o == 'm': flush(); p = [tuple(a)]
            elif o == 'l': p.append(tuple(a))
            elif o == 'c': p += cubic(p[-1], a[:2], a[2:4], tuple(a[4:]))
            elif o == 'v': p += cubic(p[-1], p[-1], a[:2], tuple(a[2:]))
            elif o == 'y': p += cubic(p[-1], a[:2], a[2:], tuple(a[2:]))
            elif o == 'h':
                if p: sub.append((p, True)); p = [p[0]]
            elif o == 're': flush(); x, y, e, f = a; sub.append(([(x, y), (x + e, y), (x + e, y + f), (x, y + f)], True))
            elif o in ('f', 'F', 'f*'): draw('f', '*' in o)
            elif o in ('B', 'B*', 'b', 'b*', 's', 'S'):
                if o[0] in 'bs' and p: sub.append((p, True)); p = []
                draw('s' if o in 'sS' else 'fs', '*' in o)
            elif o == 'n': draw('', False)
            elif o in ('W', 'W*'): pend = '*' in o
            elif o == 'w': g['w'] = a[0]
            elif o == 'J': g['cap'] = ('butt', 'round', 'square')[a[0]]
            elif o == 'j': g['join'] = ('miter', 'round', 'bevel')[a[0]]
            elif o == 'M': g['limit'] = a[0]
            elif o == 'd': g['dash'] = a[0] or None
            elif o in ('g', 'rg', 'k', 'G', 'RG', 'K'): z = o.isupper(); g['s' if z else 'f'] = (*d.space(Name({'g': 'DeviceGray', 'rg': 'DeviceRGB', 'k': 'DeviceCMYK'}[o.lower()]), res)[1](a), 1.0); g['ss' if z else 'fs'] = Name({'g': 'DeviceGray', 'rg': 'DeviceRGB', 'k': 'DeviceCMYK'}[o.lower()])
            elif o in ('cs', 'CS'): z = o == 'CS'; g['ss' if z else 'fs'] = a[0]; n, f = d.space(a[0], res); g['s' if z else 'f'] = (*f([0] * (n - 1) + [1] if n == 4 else [0] * n), 1.0) if n else None
            elif o in ('sc', 'scn', 'SC', 'SCN'):
                z = o[0] == 'S'
                if a and isinstance(a[-1], Name):
                    q = d.get(d.get(res.get('Pattern'))[a[-1]])
                    if d.get(q['PatternType']) != 2: raise Unable('a pattern')
                    g['s' if z else 'f'] = shade(q['Shading'], res, mul(start, [d.get(x) for x in d.get(q.get('Matrix')) or ID]))
                else: g['s' if z else 'f'] = (*d.space(g['ss' if z else 'fs'], res)[1](a), 1.0)
            elif o == 'gs':
                e = d.get(d.get(res.get('ExtGState'))[a[0]])
                for k, n in (('ca', 'ca'), ('CA', 'CA'), ('LW', 'w')):
                    if k in e: g[n] = d.get(e[k])
                if isinstance(d.get(e.get('SMask')), dict): raise Unable('a mask')
            elif o == 'sh':
                cov = {y: (0, W, [1.0] * W) for y in range(H)}; c.paint(cov, shade(d.get(res['Shading'])[a[0]], res, m), g['ca'], g['clip'])
            elif o == 'Do':
                q = d.get(d.get(res['XObject'])[a[0]])
                if q.get('Subtype') != 'Form': raise Unable('a picture in it')
                if deep < 12: run(d.data(q), q.get('Resources') or res, mul(m, [d.get(x) for x in d.get(q.get('Matrix')) or ID]), dict(g), deep + 1)
            elif o == 'BI': raise Unable('a picture in it')
            elif o in ('Tj', 'TJ', "'", '"'): raise Unable('text')
    q = d.get(d.page.get('Contents')); code = b'\n'.join(d.data(d.get(x)) for x in (q if isinstance(q, list) else [q]) if d.get(x)); start = (W / w, 0, 0, -H / h, -min(x0, x1) * W / w, max(y0, y1) * H / h)
    run(code, d.inherited('Resources'), start, {'f': (0.0, 0.0, 0.0, 1.0), 's': (0.0, 0.0, 0.0, 1.0), 'fs': Name('DeviceGray'), 'ss': Name('DeviceGray'), 'ca': 1.0, 'CA': 1.0, 'w': 1.0, 'cap': 'butt', 'join': 'miter', 'limit': 10, 'dash': None, 'clip': ()}); return W, H, c.bytes()

# ---- icons of Icon Composer (.icon): layers over a ground. The glass, its light and its shadows are iOS's own work and are left out

def png(b):
    """(width, height, whether it is opaque, bytes as blue, green, red, alpha, already multiplied)"""
    if b[:8] != b'\x89PNG\r\n\x1a\n': raise ValueError('no PNG')
    i = 8; data = b''; pal = trans = None
    while i < len(b):
        n, t = struct.unpack('>I4s', b[i:i + 8]); v = b[i + 8:i + 8 + n]; i += 12 + n
        if t == b'IHDR': w, h, bits, kind, _, _, lace = struct.unpack('>IIBBBBB', v)
        elif t == b'PLTE': pal = v
        elif t == b'tRNS': trans = v
        elif t == b'IDAT': data += v
        elif t == b'IEND': break
    if lace: raise ValueError('interlaced PNG')
    ch = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[kind]; bpp = max(1, ch * bits // 8); line = (w * ch * bits + 7) // 8; raw = zlib.decompress(data); prev = bytearray(line); out = bytearray(w * h * 4); solid = True
    for y in range(h):
        p = y * (line + 1); f = raw[p]; r = bytearray(raw[p + 1:p + 1 + line])
        if f == 1:
            for x in range(bpp, line): r[x] = r[x] + r[x - bpp] & 255
        elif f == 2:
            M = int.from_bytes(b'\x7f' * line, 'little'); a = int.from_bytes(r, 'little'); c = int.from_bytes(prev, 'little'); r = bytearray(((a & M) + (c & M) ^ (a ^ c) & ~M & (1 << 8 * line) - 1).to_bytes(line, 'little'))
        elif f == 3:
            for x in range(line): r[x] = r[x] + ((r[x - bpp] if x >= bpp else 0) + prev[x] >> 1) & 255
        elif f == 4:
            for x in range(min(bpp, line)): r[x] = r[x] + prev[x] & 255
            for x in range(bpp, line):
                a = r[x - bpp]; u = prev[x]; c = prev[x - bpp]; pa = abs(u - c); pb = abs(a - c); pc = abs(a + u - c - c); r[x] = r[x] + (a if pa <= pb and pa <= pc else u if pb <= pc else c) & 255
        prev = r
        if bits == 16: s = r[::2]
        elif bits < 8: k = (1 << bits) - 1; s = bytearray((r[x * bits // 8] >> 8 - bits - x * bits % 8 & k) * (1 if kind == 3 else 255 // k) for x in range(w * ch))
        else: s = r
        a = None
        if kind == 3: R, G, B = (bytes(s).translate((pal[c::3] + bytes(256))[:256]) for c in (0, 1, 2)); a = bytes(s).translate((trans + b'\xff' * 256)[:256]) if trans else None
        elif kind in (0, 4): R = G = B = s[::ch]; a = s[1::2] if kind == 4 else None
        else: R, G, B = s[::ch], s[1::ch], s[2::ch]; a = s[3::4] if kind == 6 else None
        if a is None and trans and bits >= 8 and kind in (0, 2): q = trans[1::2] if bits == 8 else trans[::2]; a = bytes(0 if (R[x], G[x], B[x]) == (tuple(q) if kind == 2 else (q[0],) * 3) else 255 for x in range(w))
        if a is not None and a.count(255) != w: solid = False; R, G, B = (bytes([(c * o * 257 + 32896) >> 16 for c, o in zip(C, a)]) for C in (R, G, B))
        o = y * w * 4; e = o + w * 4; out[o:e:4] = B; out[o + 1:e:4] = G; out[o + 2:e:4] = R; out[o + 3:e:4] = a if a is not None else b'\xff' * w
    return w, h, solid, bytes(out)


def save(w, h, px, to):
    """As a PNG without transparency, which icons must not have"""
    r = b''.join(b'\0' + bytes(v for i in range(y * w * 4, y * w * 4 + w * 4, 4) for v in (px[i + 2], px[i + 1], px[i])) for y in range(h)); k = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    with open(to, 'wb') as f: f.write(b'\x89PNG\r\n\x1a\n' + k(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + k(b'IDAT', zlib.compress(r, 9)) + k(b'IEND', b''))
def icon(folder, to, n=256):
    j = json.load(open(folder + '/icon.json', encoding='utf-8-sig')); c = Canvas(n, n); whole = {y: (0, n, [1.0] * n) for y in range(n)}; k = n / 1024
    def pick(o, key, none=None):
        if key in o: return o[key]
        return next((x.get('value') for x in o.get(key + '-specializations') or [] if not x.get('appearance') and x.get('idiom', 'square') in ('square', 'iOS')), none)
    def col(s): p, _, v = s.partition(':'); v = nums(v); return tuple(v[:1] * 3 + v[1:2]) if p.endswith('gray') or len(v) == 2 else tuple(v[:4])
    def ground(f):
        if f is None or f in ('none', 'automatic'): return None
        if f == 'system-light': f = {'linear-gradient': ['srgb:1,1,1,1', 'srgb:0.93,0.93,0.94,1']}
        if f == 'system-dark': f = {'linear-gradient': ['srgb:0.19,0.19,0.2,1', 'srgb:0.08,0.08,0.08,1']}
        if 'solid' in f: return col(f['solid'])
        if 'automatic-gradient' in f: r, g, b, a = col(f['automatic-gradient']); f = {'linear-gradient': [f'srgb:{r + (1 - r) * .2},{g + (1 - g) * .2},{b + (1 - b) * .2},{a}', f'srgb:{r},{g},{b},{a}']}
        if 'linear-gradient' in f: o = f.get('orientation') or {}; s, e = o.get('start') or {'x': .5, 'y': 0}, o.get('stop') or {'x': .5, 'y': 1}; l = f['linear-gradient']; return gradient('linear', (s['x'] * n, s['y'] * n, e['x'] * n, e['y'] * n), [(i / max(1, len(l) - 1), col(x)) for i, x in enumerate(l)], ID)
        raise Unable('a ground of that kind')
    c.paint(whole, (1.0, 1.0, 1.0, 1.0)); f = ground(pick(j, 'fill'))
    if f: c.paint(whole, f)
    for g in reversed(j.get('groups') or []):
        if pick(g, 'hidden', False): continue
        gp = pick(g, 'position') or {}; gs = gp.get('scale', 1); gt = gp.get('translation-in-points', (0, 0))
        for l in reversed(g.get('layers') or []):
            if pick(l, 'hidden', False): continue
            p = pick(l, 'position') or {}; s = p.get('scale', 1) * gs; t = p.get('translation-in-points', (0, 0)); x, y = 512 + (t[0] * gs + gt[0]), 512 + (t[1] * gs + gt[1]); file = f'{folder}/Assets/{pick(l, "image-name")}'; b = open(file, 'rb').read(); see = pick(l, 'opacity', 1) * pick(g, 'opacity', 1)
            if file.lower().endswith('.svg'): w, h, px = svg(b, s * k); W, H = w, h
            else: W, H, _, px = png(b); w, h = max(1, round(W * s * k)), max(1, round(H * s * k))
            x, y = round(x * k - w / 2), round(y * k - h / 2); f = ground(pick(l, 'fill')); o = Canvas(n, n)
            for v in range(max(0, y), min(n, y + h)):
                q = o.px[v]; a, e = (v - y) * H // h, max((v - y) * H // h + 1, (v - y + 1) * H // h)
                for u in range(max(0, x), min(n, x + w)):
                    i, z = (u - x) * W // w, max((u - x) * W // w + 1, (u - x + 1) * W // w); m = (e - a) * (z - i) * 255
                    for d in range(4): q[u * 4 + d] = sum(sum(px[(r * W + i) * 4 + d:(r * W + z) * 4:4]) for r in range(a, e)) / m
            if f:                                                                                 # the picture is only a shape for it
                for v in range(n):
                    q = o.px[v]; w_ = f(v, 0, n) if callable(f) else None
                    for u in range(n):
                        a = q[u * 4 + 3]
                        if a: r, g_, b_, z = w_[u] if w_ else f; a *= z; q[u * 4:u * 4 + 4] = [b_ * a, g_ * a, r * a, a]
            c.over(o, see)
    save(n, n, c.bytes(), to)
