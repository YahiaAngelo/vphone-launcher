#!/bin/bash
# base.sh DEVICE: makes the clean phone (root/base) that `ios create` starts from, out of a phone that is off and has no apps of others:
# without test programs, logs, temporary files and Safari's history. The phone itself is not changed.
cd ~/ios-native || exit 1; S=devices/${1:?which phone}; N=root/base.new
[ -f "$S/device.json" ] || { echo "no phone $1"; exit 1; }; ./ios -d "$1" status | grep -q '^not' || { echo "$1 runs: stop it first"; exit 1; }
[ -z "$(./ios -d "$1" apps)" ] || { echo "$1 has apps of others: remove them first"; exit 1; }; [ -e $N ] && { echo "$N is in the way"; exit 1; }
mkdir -p $N; btrfs subvolume snapshot "$S/data" $N/data > /dev/null && rmdir $N/data/var/mobile && btrfs subvolume snapshot "$S/data/var/mobile" $N/data/var/mobile > /dev/null || exit 1
D=$N/data; find "${D:?}/var" -maxdepth 1 -type f -delete; rm -rf "${D:?}/bench"; : > $D/console.log; find "${D:?}/tmp" "${D:?}/var/tmp" -mindepth 1 -delete
find "${D:?}/var/log" "${D:?}/var/logs" "${D:?}/var/mobile/Library/Logs" -type f -delete
rm -rf "${D:?}"/var/mobile/Library/Caches/com.apple.mobilesafari "${D:?}"/var/mobile/Library/Safari/{History,SafariTabs,BrowserState}.db* "${D:?}"/var/root/Library/Caches/vphone.guestbench.* "${D:?}"/var/root/Library/Caches/{netprobe,ios-run.ipa}
cp "$S/device.json" $N/; [ -e root/base ] && mv root/base root/base.old; mv $N root/base; echo "made; the one before is root/base.old"
