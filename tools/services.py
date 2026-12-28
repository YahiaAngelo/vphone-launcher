#!/usr/bin/env python3
"""services.py SYSTEM OUT [PLIST...]: launchd's list of services without those that cannot run here, and with the ones in PLIST... (our helper in the phone).

Apple's BlastDoor helpers refuse to run without the iOS sandbox. launchd would start them again and again, several times a second, for as long as somebody's request
waits for them; left out of the list, whoever asks is told at once that there is no such service. The phone's own file stays as it is (src/mem.cpp shows this copy)."""
import plistlib, sys
src = sys.argv[1] + '/System/Library/xpc/launchd.plist'; raw = open(src, 'rb').read(); d = plistlib.loads(raw); gone = []
for name, lib in d['SystemLibraryTreeState'].items():
    keep = []
    for s in lib.get('_serviceBundles', []): (gone if s.get('_executablePath', '').endswith('BlastDoorService') else keep).append(s)
    if '_serviceBundles' in lib: lib['_serviceBundles'] = keep
# Hardware that is not here. nearbyd looks for the power tables of the ultra-wideband radio, wifip2pd for the Wi-Fi of iPhones among themselves (AirDrop); both end without. The name
# service, mDNSResponder, asks wifip2pd and waits, and until an answer comes nobody can look up a name: Safari's pages stayed empty. Told that there is no such service, it goes on
RADIOS = ('nearbyd', 'wifip2pd')
for n in RADIOS:
    if d['LaunchDaemons'].pop(f'/System/Library/LaunchDaemons/com.apple.{n}.plist', None): gone.append({'_executablePath': '/usr/libexec/' + n})
if not gone: sys.exit('services.py: found nothing to leave out, has the list changed?')
for p in sys.argv[3:]: d['LaunchDaemons']['/System/Library/LaunchDaemons/' + p.rsplit('/', 1)[-1]] = plistlib.load(open(p, 'rb'))
plistlib.dump(d, open(sys.argv[2], 'wb'), fmt=plistlib.FMT_BINARY if raw[:6] == b'bplist' else plistlib.FMT_XML, sort_keys=False)
print('services left out:', ', '.join(s['_executablePath'].rsplit('/', 1)[1] for s in gone))
