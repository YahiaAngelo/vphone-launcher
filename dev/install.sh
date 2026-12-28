#!/bin/bash
# install.sh APP.ipa [BUNDLE_ID]: install an app built for a real iPhone into the running boot, and open it when its id is given.
# vphoned unpacks, signs and registers it (the VM's tools/install-ipa.py does the same); an encrypted App Store app does not run.
F=$(realpath "$1") || exit 1; cd ~/ios-native; N=$(basename "$F"); P=/var/root/Library/Caches/$N
curl -sS -m 120 --unix-socket "${IOSRUN_DEVICE:-devices/duo}"/vsock.1339 -T "$F" -H 'Expect:' -H 'Content-Type: application/octet-stream' "http://localhost/v1/files/content?path=$P" > /dev/null || exit 1
T=300 dev/rpc.sh apps.install "{\"path\":\"$P\"}"; [ -n "$2" ] && dev/rpc.sh apps.launch "{\"bundle_id\":\"$2\"}"
