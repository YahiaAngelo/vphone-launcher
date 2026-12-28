#!/usr/bin/env python3
"""registry.py DUMP LOG... OUT: the short device list of firmware/devices.txt. DUMP is what tools/iodump writes on a phone; the LOGs (IOSRUN_DEVLOG=FILE ios start) say what iOS
really asks for. Only that stays: names and numbers that iOS's programs look for. What describes one iPhone model is left out: `ios setup` reads it from Apple's firmware (firmware/model.py)."""
import base64, hashlib, re, sys
# a model's own, from its device tree at setup
TREE = ('product', 'display0', 'display1'); ROOT = ('model', 'compatible', 'target-type', 'target-sub-type')
# counters, measurements and tables of the system that was recorded: nobody needs them, even who asks for all
NEVER = re.compile(r'Statistics|Stats|IOReport|sfr-manifest|iboot-profile|time-stamp|Legend|copyright|UserClientCreator|DebugState|IOMatchedPersonality|personalization', re.I)
def read(f):
    t = open(f, encoding='latin1').read()  # latin1: the lengths count bytes
    nodes, cls, p = {}, [], 0; cur = None
    while p < len(t):
        e = t.find('\n', p); e = len(t) if e < 0 else e; l = t[p:e]
        if l[:2] == 'E\t': cur = nodes[l.split('\t')[1]] = {'e': l, 'up': [], 'n': [], 'v': []}
        elif l[:2] == 'P\t': cur['up'].append(l)
        elif l[:2] == 'N\t': cur['n'].append(l)
        elif l[:2] == 'V\t': k, n, _ = l[2:].split('\t', 2); a = p + 4 + len(k) + len(n); e = a + int(n); cur['v'].append((k, t[a:e]))
        elif l[:2] == 'C\t': cls.append(l.split('\t'))
        p = e + 1
    return nodes, cls
def main(dump, *logs, out):
    nodes, cls = read(dump); asked = {}; keep = set()
    for f in logs:
        for l in open(f, errors='replace'):
            q = l.rstrip('\n').split('\t')
            if len(q) == 3 and q[1] in nodes: asked.setdefault(q[1], set()).add(q[2])
    for i, n in nodes.items():
        c = n['e'].split('\t')[2]
        if asked.get(i, set()) - {'@'} or i in asked and not re.search(r'UserClient$|Client$|^IOPowerConnection$|HubPort$|XHCIPort$', c): keep.add(i)
    for i in list(keep):                                                        # and what they hang on
        todo = [i]
        while todo:
            for l in nodes[todo.pop()]['up']:
                u = l.split('\t')[2]
                if u in nodes and u not in keep: keep.add(u); todo.append(u)
    o = []; sup = {c[1]: c for c in cls}; need = set()
    for i, n in nodes.items():
        if i not in keep: continue
        a = asked.get(i, set()); dt = next((l.split('\t')[2] for l in n['n'] if l.split('\t')[1] == 'IODeviceTree'), ''); c = n['e'].split('\t')[2]
        if dt in TREE[1:]: continue
        e = n['e'].split('\t')
        if c == 'IOPlatformExpertDevice': e[3] = '@BOARD@'
        o.append('\t'.join(e)); o += [l for l in n['up'] if l.split('\t')[2] in keep] + n['n']
        if dt == TREE[0]: o.append('@product@'); continue
        if dt == 'device-tree': o.append('@root@')
        q = c
        while q in sup and q not in need: need.add(q); q = sup[q][2]
        for k, v in n['v']:
            if k in a and NEVER.search(k): print('left out, but asked for:', c, k, len(v))
            if NEVER.search(k) or not (k in a or '*' in a) or dt == 'device-tree' and k in ROOT: continue
            if k not in a and len(v) > 700: continue
            v = re.sub('<!--.*?-->', '', v, flags=re.S); v = '<string>IOSNATIVE001</string>' if k == 'IOPlatformSerialNumber' else v
            if k == 'boot-manifest-hash': v = '<data>' + base64.b64encode(hashlib.sha384(b'vPhone Launcher').digest()).decode() + '</data>'
            w = v.replace('>0x576<', '>@W@<').replace('>0x7f2<', '>@H@<').replace('>0xaff3<', '>@WH@<') if c == 'AppleParavirtDisplay' else v; o.append(f'V\t{k}\t{len(v) if v == w else "@"}\t{w}')
    o.append('@screens@'); o += ['\t'.join(c) for c in cls if c[1] in need]
    open(out, 'w', encoding='latin1', newline='\n').write('\n'.join(o) + '\n'); print(len(keep), 'of', len(nodes), 'entries,', len(need), 'of', len(cls), 'classes,', sum(map(len, o)), 'bytes')
if __name__ == '__main__':
    if len(sys.argv) < 4: sys.exit(__doc__)
    main(*sys.argv[1:-1], out=sys.argv[-1])
