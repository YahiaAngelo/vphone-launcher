#!/usr/bin/env python3
"""catalog.py: firmware/versions.json, the iOS versions that `ios setup` offers, for the models of firmware/models.json: of iOS 26 and newer the last release of each line (27.3, 27.2, ...).
The addresses are those of Apple's own servers, as the public list of ipsw.me has them. Run it again after an Apple release. What was tested stays marked so."""
import json, os, sys, urllib.request
from concurrent.futures import ThreadPoolExecutor
F = os.path.dirname(os.path.dirname(os.path.realpath(__file__))) + '/firmware/'; line = lambda v: '.'.join(v.split('.')[:2])
def files(machine): return json.load(urllib.request.urlopen(urllib.request.Request(f'https://api.ipsw.me/v4/device/{machine}?type=ipsw', headers={'User-Agent': 'Mozilla/5.0'}), timeout=30))['firmwares']
def lines(l):
    r = {}
    for x in sorted(l, key=lambda x: [int(n) for n in x['version'].split('.')], reverse=True):
        if int(x['version'].split('.')[0]) >= 26: r.setdefault(line(x['version']), x)
    return r
def main():
    old = json.load(open(F + 'versions.json')); models = json.load(open(F + 'models.json')); keep = {(x['machine'], x['ios']): x for x in old['systems'] if x.get('tested')}; out = []
    with ThreadPoolExecutor(6) as p: got = list(p.map(files, ['VirtualMac2,1'] + [m['machine'] for m in models]))
    drivers = {k: {'macos': x['version'], 'url': x['url']} for k, x in lines(got[0]).items()} | {k: v for k, v in old.get('drivers', {}).items() if v.get('tested')}
    for m, l in zip(models, got[1:]):
        r = lines(l); r |= {line(i): {'version': i, 'buildid': x['build'], 'url': x['url']} for (n, i), x in keep.items() if n == m['machine']}
        for x in sorted(r.values(), key=lambda x: [int(n) for n in x['version'].split('.')], reverse=True):
            k = keep.get((m['machine'], x['version'])); out.append(k or {'ios': x['version'], 'build': x['buildid'], 'model': m['name'], 'machine': m['machine'], 'id': f"{x['version']}-{x['buildid']}-{m['machine']}", 'url': x['url']})
    s = '{"helpers": ' + json.dumps(old['helpers']) + ',\n "drivers": {\n' + ',\n'.join(f'  {json.dumps(k)}: {json.dumps(v)}' for k, v in drivers.items()) + '},\n "systems": [\n' + ',\n'.join('  ' + json.dumps(x) for x in out) + ']}\n'
    json.loads(s); open(F + 'versions.json', 'w').write(s); print(f'{len(out)} versions for {len(models)} models, {len(drivers)} drivers')
if __name__ == '__main__': main()
