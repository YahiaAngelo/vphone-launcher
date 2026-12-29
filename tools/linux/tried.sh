#!/bin/bash
# tried.sh PACKAGE: the part of try.sh that runs in the container
set -e; export DEBIAN_FRONTEND=noninteractive; cd "$(mktemp -d)"
# what a desktop has anyway, then what install.sh itself tells people to install
if command -v apt-get > /dev/null; then apt-get update -qq; I="apt-get install -y -qq --no-install-recommends"; $I systemd zstd fonts-dejavu-core > /dev/null 2>&1; W="Debian, Ubuntu:"; else I="dnf install -y -q --setopt=install_weak_deps=False"; $I systemd zstd tar util-linux findutils dejavu-sans-fonts > /dev/null 2>&1; W="Fedora:"; fi
(cd /package; sha256sum -c "$1.sha256"); tar xf "/package/$1"; cd vphone-launcher-*-x86_64
P=$(sed -nE "s/.*echo \"$W +sudo (apt|dnf) install ([^\"\$]*).*/\2/p" install.sh); [ -n "$P" ] || { echo "install.sh does not say what to install"; exit 1; }
$I $P > /dev/null 2>&1 || { echo "these cannot be installed: $P"; exit 1; }
./install.sh; export PATH=$HOME/.local/bin:$PATH; ios help | head -1; ios devices
export VPHONE_TEST=try QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software XDG_RUNTIME_DIR=$PWD; A=$HOME/.local/lib/vphone-launcher/build/vphone
"$A" > app.txt 2>&1 & for _ in $(seq 20); do sleep 1; "$A" grab "" "$PWD/window.png" > /dev/null 2>&1 || true; [ ! -s window.png ] || break; done
[ -s window.png ] || { echo "the app shows no window:"; cat app.txt; exit 1; }; echo "the app shows its window ($(stat -c %s window.png) bytes)"; kill %1; wait %1 || true
./install.sh --uninstall; [ ! -e "$HOME/.local/lib/vphone-launcher" ] && [ ! -e "$HOME/.local/bin/ios" ]
