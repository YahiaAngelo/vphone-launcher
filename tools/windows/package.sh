#!/bin/bash
# tools/windows/package.sh [FOLDER]: packs what tools/windows/build.sh made (gpu, engine, app, setup, macros) into dist/vPhone-Launcher-VERSION-x86_64-setup.exe, the installer, and a .zip of the same for those who want none.
# In Git Bash. Python, Qt and the linker for `ios run` go along; nothing of Apple's does (tools/checks/noapple.sh looks).
set -e; cd "$(dirname "$0")/../.."; W=$PWD/third/win; export PATH=$W/llvm/bin:$PATH; V=$(cat VERSION); N=vPhone-Launcher-$V-x86_64; O=$(realpath -m "${1:-dist}"); T=build/package; D=$T/vPhone-Launcher; Q=$W/qt; get() { [ -e "$W/get/$1" ] || { mkdir -p "$W/get"; curl -fsSL --retry 3 -o "$W/get/$1.part" "$2"; mv "$W/get/$1.part" "$W/get/$1"; }; echo "$3 *$W/get/$1" | sha256sum -c - > /dev/null || { echo "package.sh: $1 is not the file that was tested"; exit 1; }; }
for f in build/win/{iosrun,view,apple,unpack,cc}.exe build/win/lib/reims_vgpu_c.dll build/app/vphone.exe build/macros/OpenAppleMacrosServer.exe; do [ -e $f ] || { echo "package.sh: $f is missing: tools/windows/build.sh first"; exit 1; }; done
P=3.14.11; get python-$P.zip https://www.python.org/ftp/python/$P/python-$P-embed-amd64.zip 52b9775fe08eb7344068fb2ea161482cd78fdccbbe921603271cd60aaaec5964; get nsis.zip https://downloads.sourceforge.net/project/nsis/NSIS%203/3.11/nsis-3.11.zip c7d27f780ddb6cffb4730138cd1591e841f4b7edb155856901cdf5f214394fa1
rm -rf "$T"; mkdir -p "$O" "$D"/{build/win/lib,build/macros,firmware/{shaders,sound},tools/autolock,tools/windows,app,python,third/win/llvm/bin,build/app/qml/QtQuick,build/app/plugins}
cp ios ios.cmd dscsym.py VERSION README.md LICENSE LICENSES.md "$D"/; cp -r docs licenses "$D"/; cp app/vphone.{svg,ico} "$D"/app/; cp tools/{newdata,resources,services,trust,xcode,car,draw,slim}.py "$D"/tools/; cp tools/autolock/autolock "$D"/tools/autolock/; cp tools/windows/{ios,setup,project,sdk,installed}.py "$D"/tools/windows/
cp firmware/{*.py,versions.json,models.json,helpers.sha256,*.xz,devices.txt} "$D"/firmware/; cp firmware/shaders/*.dylib "$D"/firmware/shaders/; cp firmware/sound/{Info.plist,vPhoneSound} "$D"/firmware/sound/; tar c --exclude=.build --exclude=xtool --exclude='*-host' examples | tar x -C "$D"
cp build/win/{iosrun,view,apple,unpack,cc}.exe "$D"/build/win/; cp build/win/lib/reims_vgpu_c.dll "$D"/build/win/lib/; cp build/macros/OpenAppleMacrosServer.exe "$D"/build/macros/; cp build/app/vphone.exe "$D"/build/app/
/c/Windows/System32/tar.exe xf "$(cygpath -w "$W/get/python-$P.zip")" -C "$(cygpath -w "$D/python")"
"$D/python/python.exe" -I -c "import sys; i = open('app/vphone.ico', 'rb').read(); sys.exit(i[-4096:] not in open(sys.argv[1], 'rb').read())" build/app/vphone.exe || { echo "package.sh: vphone.exe has an old icon: tools/windows/build.sh app"; exit 1; }
cp "$W/llvm/bin/ld.lld.exe" "$D/third/win/llvm/bin/ld64.lld.exe"
# Qt: what the app imports, and the libraries which that needs
B=$D/build/app; for m in QtCore QtQml; do cp -r "$Q/qml/$m" "$B/qml/"; done; for m in Controls Dialogs Layouts Shapes Window Templates Effects; do cp -r "$Q/qml/QtQuick/$m" "$B/qml/QtQuick/"; done; cp "$Q"/qml/QtQuick/{qmldir,*.dll} "$B/qml/QtQuick/"; rm -rf "$B"/qml/QtQuick/Controls/{Fusion,Imagine,Material,Universal,FluentWinUI3,Windows,Native,designer}
for m in platforms iconengines imageformats tls networkinformation; do cp -r "$Q/plugins/$m" "$B/plugins/"; done; rm -f "$B"/plugins/platforms/q{minimal,offscreen,direct2d}*.dll; find "$B" \( -name '*.qmltypes' -o -name '*.prl' -o -name '*.pdb' -o -name '*.debug' -o -name 'objects-*' \) -prune -exec rm -rf {} +
printf '[Paths]\nPrefix=.\nPlugins=plugins\nQmlImports=qml\n' > "$B/qt.conf"
needs() { llvm-objdump -p "$@" 2>/dev/null | sed -n 's/^ *DLL Name: //p' | sort -u; }
bring() { local to=$1 from=$2 i l; shift 2; for i in 1 2 3 4 5 6 7; do mapfile -t F < <(find "$to" "$@" \( -name '*.dll' -o -name '*.exe' \)); for l in $(needs "${F[@]}"); do [ -e "$to/$l" ] || { [ -e "$from/$l" ] && cp "$from/$l" "$to/"; } || [ ! -e "$W/llvm/bin/$l" ] || cp "$W/llvm/bin/$l" "$to/"; done; done; }
bring "$B" "$Q/bin"; bring "$D/third/win/llvm/bin" "$W/llvm/bin"
find "$D" -name __pycache__ -prune -exec rm -rf {} +
# the check asks each file many things, which is slow here: several at once, each with a part of the files
(cd "$D"; find . -type f -print0) > "$T/all"; rm -f "$T"/part*; split -t '\0' -n r/12 "$T/all" "$T/part"; bad=0; J=(); for p in "$T"/part??; do FILES=$PWD/$p tools/checks/noapple.sh "$PWD/$D" > "$p.said" 2>&1 & J+=($!); done
for j in "${J[@]}"; do wait $j || bad=1; done; [ $bad = 0 ] || { grep -h "^not ours" "$T"/part*.said; echo "package.sh: not packed"; exit 1; }
# the installer's list of files, for taking them away again: only what it brought
(cd "$D"; find . -type f | sed 's|^\./||; s|/|\\|g; s|.*|Delete "$INSTDIR\\&"|'; find . -mindepth 1 -type d | sort -r | sed 's|^\./||; s|/|\\|g; s|.*|RMDir "$INSTDIR\\&"|') > "$T/remove.nsh"
[ -e "$W/nsis" ] || { rm -rf "$W/nsis.part"; mkdir "$W/nsis.part"; /c/Windows/System32/tar.exe xf "$(cygpath -w "$W/get/nsis.zip")" -C "$(cygpath -w "$W/nsis.part")"; mv "$W/nsis.part"/nsis-3.11 "$W/nsis"; rmdir "$W/nsis.part"; }
S=$(du -sk "$D" | cut -f1); (cd "$T"; MSYS_NO_PATHCONV=1 "$W/nsis/makensis.exe" -V2 -INPUTCHARSET UTF8 "-DVERSION=$V" "-DSIZE=$S" "-DFILES=$(cygpath -w "$PWD/vPhone-Launcher")" "-DREMOVE=$(cygpath -w "$PWD/remove.nsh")" "-DOUT=$(cygpath -w "$O/$N-setup.exe")" "$(cygpath -w "$PWD/../../tools/windows/installer.nsi")") &
M=$!; rm -f "$O/$N.zip"; (cd "$T"; /c/Windows/System32/tar.exe -a -cf "$(cygpath -w "$O/$N.zip")" vPhone-Launcher); wait $M
(cd "$O"; for f in "$N-setup.exe" "$N.zip"; do sha256sum "$f" > "$f.sha256"; done; ls -l "$N"*); echo "$((S / 1024)) MB unpacked"
