"""What Xcode makes of an app's string and asset catalogs, as far as it can be done without Apple's tools, which run on a Mac only.
String catalogs (.xcstrings) become .strings and .stringsdict files for each language, which iOS reads as well. Asset catalogs (.xcassets)
become an Assets.car (car.py), and the app's icons plain files."""
import json, os, plistlib, re, shutil, zlib
import car, draw

def strings(path):
    """{language: ({key: text}, {key: rules})}"""
    j = json.load(open(path, encoding='utf-8-sig')); source = j.get('sourceLanguage', 'en'); r = {}
    def text(x): return (x.get('stringUnit') or {}).get('value')
    def kind(s): m = re.search(r'%(?:\d+\$)?[-+ 0#]*\d*(?:\.\d+)?((?:hh|h|ll|l|q|z|t|j)?[a-zA-Z@])', s.replace('%%', '')); return m[1] if m and m[1] != '@' else 'lld'
    def plural(v, spec, arg=None):
        d = {'NSStringFormatSpecTypeKey': 'NSStringPluralRuleType', 'NSStringFormatValueTypeKey': spec}
        for k, x in v.items():
            s = text(x)
            if s is not None: d[k] = s.replace('%arg', f'%{arg}${spec}' if arg else '%' + spec)
        return d if 'other' in d else None
    for key, e in j.get('strings', {}).items():
        ls = dict(e.get('localizations') or {}); ls.setdefault(source, {'stringUnit': {'value': key}})
        for lang, x in ls.items():
            plain, rules = r.setdefault(lang, ({}, {})); s = text(x); v = x.get('variations') or {}
            if (x.get('stringUnit') or {}).get('state') == 'new' and lang != source: continue            # not translated yet: iOS then takes the source language
            if 'plural' in v:
                o = text(v['plural'].get('other') or {}) or ''; d = plural(v['plural'], kind(o))
                if d: rules[key] = {'NSStringLocalizedFormatKey': '%#@value@', 'value': d}
            elif 'device' in v:
                d = {k: text(y) for k, y in v['device'].items() if text(y) is not None}
                if d: rules[key] = {'NSStringDeviceSpecificRuleType': d}
            elif x.get('substitutions') and s is not None:
                d = {'NSStringLocalizedFormatKey': re.sub(r'%(?:\d+\$)?#@', '%#@', s)}
                for i, (n, y) in enumerate(x['substitutions'].items(), 1):
                    a = y.get('argNum', i); q = plural((y.get('variations') or {}).get('plural') or {}, y.get('formatSpecifier', 'lld'), a if len(x['substitutions']) > 1 or a > 1 else None)
                    if q: d[n] = q; d['NSStringLocalizedFormatKey'] = d['NSStringLocalizedFormatKey'].replace(f'%#@{n}@', f'%{a}$#@{n}@' if len(x['substitutions']) > 1 or a > 1 else f'%#@{n}@')
                rules[key] = d
            elif s is not None: plain[key] = s
    return r

def icons(cats, app, say):
    """The app's icons as plain files, which iOS takes as well, and their names in Info.plist"""
    i = plistlib.load(open(app + '/Info.plist', 'rb')); sets = {}
    for c in cats:
        for d, _, fs in os.walk(c):
            if d.endswith('.appiconset') and 'Contents.json' in fs:
                l = [x for x in json.load(open(d + '/Contents.json', encoding='utf-8-sig')).get('images') or [] if x.get('filename') and x.get('idiom') in ('universal', 'iphone', 'ipad', 'ios-marketing') and x.get('platform', 'ios') == 'ios' and not x.get('appearances') and os.path.exists(f'{d}/{x["filename"]}')]
                if l: sets[os.path.splitext(os.path.basename(d))[0]] = (d, l)
    for d in [f'{app}/{x}' for x in os.listdir(app) if x.endswith('.icon')]:                                  # Icon Composer's: one picture is drawn of each
        n = os.path.basename(d)[:-5]
        try: draw.icon(d, f'{app}/{n}~.png'); sets[n] = (app, [{'filename': n + '~.png', 'idiom': 'universal'}])
        except (ValueError, KeyError, OSError, zlib.error) as x: say(f'The icon {n} could not be drawn: {x}')
        shutil.rmtree(d)
    main = i.get('CFBundleIconName') or ('AppIcon' if 'AppIcon' in sets else next(iter(sets), None) if len(sets) == 1 else None); more = {}
    if i.get('CFBundleIcons') or i.get('CFBundleIconFile') or i.get('CFBundleIconFiles'): return
    for n, (d, l) in sets.items():
        files = {'': [], '~ipad': []}
        for x in l:
            size = x.get('size', '1024x1024').split('x')[0]; s = x.get('scale', '1x'); one = size == '1024'; pad = '~ipad' if x['idiom'] == 'ipad' else ''
            if one and len(l) > 1 and any(y.get('size', '1024x1024') != '1024x1024' for y in l): continue             # the shop's
            b = f'{n}{size}x{size}' if not one else n; shutil.copyfile(f'{d}/{x["filename"]}', f'{app}/{b}{"" if s == "1x" or one else "@" + s}{pad}.png')
            for p in ('', '~ipad') if one else (pad,):
                if b not in files[p]: files[p].append(b)
        for p, v in files.items():
            if v: q = more.setdefault('CFBundleIcons' + p, {}); e = {'CFBundleIconFiles': v}; (q.__setitem__('CFBundlePrimaryIcon', e) if n == main else q.setdefault('CFBundleAlternateIcons', {}).__setitem__(n, e))
    for n in sets:
        if os.path.exists(f'{app}/{n}~.png'): os.unlink(f'{app}/{n}~.png')
    if more:
        i.update(more)
        with open(app + '/Info.plist', 'wb') as f: plistlib.dump(i, f)

def convert(app, say=print):
    """Goes through an .app that was just built"""
    cats = []; tables = []
    for d, sub, fs in os.walk(app):
        for x in [x for x in sub if x.endswith('.xcassets')]: cats.append(f'{d}/{x}'); sub.remove(x)
        tables += [f'{d}/{x}' for x in fs if x.endswith('.xcstrings')]
    for t in tables:
        d, n = os.path.split(t[:-10])
        for lang, (plain, rules) in strings(t).items():
            if plain or rules: os.makedirs(f'{d}/{lang}.lproj', exist_ok=True)
            for x, e in ((plain, 'strings'), (rules, 'stringsdict')):
                if x:
                    with open(f'{d}/{lang}.lproj/{n}.{e}', 'wb') as f: plistlib.dump(x, f, fmt=plistlib.FMT_BINARY)
        os.unlink(t)
    left = {}; places = {app: []}
    for c in cats: places.setdefault(os.path.dirname(c), []).append(c)
    for d, l in places.items():
        k = car.Catalog()
        for c in l: k.folder(c)
        if os.path.exists(d + '/Info.plist') and d == app: icons(l, d, say)
        k.write(d + '/Assets.car')
        for x, n in k.left.items(): left[x] = left.get(x, 0) + n
        for c in l: shutil.rmtree(c)
    if left: say('Not in the app from its asset catalogs: ' + ', '.join(f'{n} {k}' for k, n in left.items()))
