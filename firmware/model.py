#!/usr/bin/env python3
"""model.py URL|FILE.ipsw MACHINE OUT: the device list (devices.txt) of one iPhone model.

firmware/devices.txt is ours: the names and numbers of a plain machine that iOS's programs look for. What iOS asks its hardware about the model itself - name, screen, corners,
Dynamic Island, buttons - is read here from the device tree in Apple's own firmware for it (devicetree.py), on the user's computer. None of that comes with this program."""
import base64, json, os, re, struct, sys
import devicetree
HERE = os.path.dirname(os.path.realpath(__file__)); BASE = HERE + '/devices.txt'
# Taken as they are in Apple's tree. Others describe hardware that is not here (radio, NFC, secure element), and stay out.
OWN = set('''allow-32bit-apps artwork-device-idiom artwork-device-subtype artwork-display-gamut artwork-dynamic-displaymode artwork-scale-factor assistant builtin-mics camera-button-location car-integration
carplay-2 chrome-identifier compatible-app-variant compatible-device-fallback dictation display-corner-radius display-mirroring ephemeral-data-mode fdr-product-type framebuffer-identifier front-cam-offset-from-center has-virtualization
hme-in-arkit island-notch-location large-format-phone location-reminders name offline-dictation oled-display partition-style product-description product-id product-name rear-cam-offset-from-center RF-exposure-separation-distance
ringer-button-location side-button-location single-stage-boot siri-gesture special-region-0-corner-curve special-region-0-frame special-region-0-type special-region-1-corner-curve special-region-1-frame special-region-1-type
special-region-1-web-frame special-regions-count sub-product-type supports-camera-button supports-recoveryos thin-bezel udid-version ui-background-quality ui-pip ui-reachability ui-weather-quality unique-model
volume-down-button-location volume-up-button-location watch-companion'''.split())
n4 = lambda n: struct.pack('<I', n)
# What this machine is, whatever the model: the graphics of a virtual GPU, no exclaves, no low power mode chip, no boot chime
HERE_IS = {'lockdown-certtype': n4(0), 'sandman-support': n4(0), 'mobiledevice-min-ver': b'1810\0', 'exclaves-enabled': n4(0), 'has-exclaves': n4(0), 'has-boot-chime': n4(0), 'has-applelpm': n4(0), 'device-perf-memory-class': n4(8), 'sw-pro-res': n4(1),
           'graphics-featureset-class': b'APPLE7\0', 'graphics-featureset-fallbacks': b'APPLE6:APPLE5:APPLE4:APPLE3:APPLE3v1:APPLE2:APPLE1:GLES2,0\0', 'app-macho-architecture': b'arm64e\0', 'product-soc-name': b'Apple M1 (Virtual)\0'}
def models(): return json.load(open(HERE + '/models.json'))
def data(b): return '<data>' + base64.b64encode(b).decode() + '</data>'
def line(k, v): return f'V\t{k}\t{len(v.encode())}\t{v}'
def make(text, m, t):
    root = t[0]; o = []; kind = m['board'].removesuffix('AP').encode(); screens = [x for x in (devicetree.find(t, 'display0'), devicetree.find(t, 'display1')) if x]
    product = {k: v for k, v in devicetree.find(t, 'product')[0].items() if k in OWN and not (screens and k == 'framebuffer-identifier')} | HERE_IS
    for l in text.split('\n'):                                                  # @KEY@ in it: the model's
        if l == '@product@': o += [line(k, data(v)) for k, v in product.items()]; continue
        if l == '@root@': o += [line(k, data(v)) for k, v in (('model', root['model']), ('compatible', kind + b'AP\0VPHONE600AP\0AppleVirtualPlatformARM\0'), ('target-type', kind + b'\0'), ('target-sub-type', kind + b'VM2025\0'))]; continue
        if l == '@screens@': o += [y for i, s in enumerate(screens) for y in (f'E\t{4294967633 + i}\tIOService\tdisplay{i}\t\t0', *(f'P\tIODeviceTree\t{p}' for p in re.findall(r'^E\t(\d+)\t\w+\tproduct\t', text, re.M)), f'N\tIODeviceTree\tdisplay{i}\t', *(line(k, data(v)) for k, v in s[0].items()))]; continue
        if '@' in l and (x := re.fullmatch(r'V\t([^\t]+)\t@\t(.*)', l)): l = line(x[1], x[2].replace('@W@', f"{m['width']:#x}").replace('@H@', f"{m['height']:#x}").replace('@WH@', f"{(m['width'] << 16) // m['height']:#x}").replace('@SCALE@', base64.b64encode(product['artwork-scale-factor']).decode()))   # (Apple's boot loader would fill the scale in)
        o.append(l.replace('@BOARD@', m['board']))
    return '\n'.join(o)
def write(where, machine, out):
    m = next(x for x in models() if x['machine'] == machine); s = make(open(BASE, encoding='utf8').read(), m, devicetree.read(where, m['board'].removesuffix('AP')))
    with open(out + '.new', 'w', encoding='utf8', newline='\n') as f: f.write(s)
    os.replace(out + '.new', out); return m
if __name__ == '__main__':
    if len(sys.argv) != 4: sys.exit(__doc__)
    write(*sys.argv[1:])
