#!/bin/bash
# tools/windows/try.sh SETUP.exe: installs it silently, asks the command and each program something, opens the app, and uninstalls it. In Git Bash, for a computer that does not have vPhone Launcher: a build machine.
# No phone starts here: that needs Apple's iOS, which a build machine does not have.
set -e; F=$(realpath "$1"); D=$(cygpath -u "$LOCALAPPDATA")/Programs/vPhone\ Launcher; [ ! -e "$D" ] || { echo "try.sh: vPhone Launcher is installed here, and this would take it away"; exit 1; }
export MSYS2_ARG_CONV_EXCL='*'; T=$(mktemp -d); (cd "$(dirname "$F")"; sha256sum -c "$(basename "$F").sha256")
"$F" /S; [ -e "$D/build/app/vphone.exe" ] || { echo "it did not install"; exit 1; }; echo "installed: $(find "$D" -type f | wc -l) files"
cmd /c "$(cygpath -w "$D/ios.cmd")" help > "$T/help"; head -1 "$T/help"; cmd /c "$(cygpath -w "$D/ios.cmd")" devices
# a program whose libraries are missing ends with 127 here, before it says anything
for p in build/win/{iosrun,view,apple,unpack,cc}.exe third/win/llvm/bin/ld64.lld.exe build/macros/OpenAppleMacrosServer.exe; do r=0; timeout 10 "$D/$p" < /dev/null > "$T/said" 2>&1 || r=$?; echo "$p: $r"; [ $r != 127 ] && [ $r != 126 ] || { cat "$T/said"; exit 1; }; done
export VPHONE_TEST=try QT_QUICK_BACKEND=software; A=$D/build/app/vphone.exe; W=$(cygpath -w "$T/window.png"); "$A" > "$T/app" 2>&1 & for _ in $(seq 30); do sleep 1; "$A" grab "" "$W" > /dev/null 2>&1 || true; [ ! -s "$T/window.png" ] || break; done
[ -s "$T/window.png" ] || { echo "the app shows no window:"; cat "$T/app"; exit 1; }; echo "the app shows its window ($(stat -c %s "$T/window.png") bytes)"; taskkill /F /IM vphone.exe > /dev/null; wait || true
"$D/uninstall.exe" /S; for _ in $(seq 60); do [ -e "$D" ] || break; sleep 1; done; [ ! -e "$D" ] || { echo "left after uninstalling:"; find "$D" | head; exit 1; }; echo "uninstalled"
