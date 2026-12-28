#!/bin/bash
# finish.sh SYSTEM HELPERS DRIVER DEVICES: adds what is ours to a system made by system.py. Of Apple's files only two change: one list
# of feature switches, and one answer of the activation service (activation.py). HELPERS: our programs for the phone (vphoned, and the libraries that stand for its hinge, tilt sensors and camera). DRIVER: the folder
# AppleParavirtGPUMetalIOGPUFamily.bundle, Apple's driver for virtual GPUs. DEVICES: the registry of a phone (devices.txt).
set -e; cd "$(dirname "$0")/.."; S=$1 H=$2 L=$1/sys/usr/lib
cp "$H"/vphoned "$S"/sys/usr/bin/; chmod 755 "$S"/sys/usr/bin/vphoned
for f in launchdhook-vphone SystemHook-vphone libbatteryhealthfix libcamfix libdevicehubfix libdevicename libhapticsfix libmisfix libprefsfix libsigninfix libvcamcaptured libvphone{accelerometer,attitude,folddisplay,foldguard,gyro,hinge}; do cp "$H"/$f.dylib "$L"/; [ ! -e "$H"/$f.plist ] || cp "$H"/$f.plist "$L"/; done
D=$S/sys/System/Library/Extensions/${3##*/}; rm -rf "$D"; mkdir -p "$D"; cp -r "$3"/. "$D"/; rm -f "$D"/*.bak
[ "$4" -ef "$S"/devices.txt ] || cp "$4" "$S"/devices.txt
# location services group phones for an experiment with parts that a phone without a radio lacks, and crash: off
python3 -I - "$S"/sys/System/Library/FeatureFlags/Domain/CoreLocation.plist <<'P'
import os, plistlib, sys
f = sys.argv[1]; b = open(f, 'rb').read(); d = plistlib.loads(b)
if 'CLAutoCohort' in d and d['CLAutoCohort'].get('Enabled') is not False:
    d['CLAutoCohort']['Enabled'] = False; open(f + '.new', 'wb').write(plistlib.dumps(d, fmt=plistlib.FMT_BINARY if b[:6] == b'bplist' else plistlib.FMT_XML)); os.replace(f + '.new', f)
P
python3 -I firmware/activation.py "$S"/sys
python3 -I tools/services.py "$S"/sys "$S"/launchd.plist "$H"/vphoned.plist; python3 -I tools/trust.py "$S"/sys "$S"/trust.bin "$S"/fresh/staged_system_apps
[ ! -s "$S"/aot/list ] || IOSRUN_SYSTEM=$(realpath "$S") ./aot.sh | grep " blocks"    # without a list, the first start makes one
