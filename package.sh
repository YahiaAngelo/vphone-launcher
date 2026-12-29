#!/bin/bash
# BUNDLE=FOLDER: a Qt that goes along (tools/linux/old.sh, for a package that runs on older systems too).
# package.sh [FOLDER]: packs what was built into dist/vphone-launcher-VERSION-x86_64.tar.zst: the program, its installer and the documents. Nothing of Apple's is in it.
set -e; cd "$(dirname "$(realpath "$0")")"; V=$(cat VERSION); N=vphone-launcher-$V-x86_64; O=${1:-dist}; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; D=$T/$N
for f in build/{iosrun,view,vphone,aeafs,apfsfuse,lib/libreims_vgpu_c.so}; do [ -e $f ] || { echo "package.sh: $f is missing: ./build.sh first"; exit 1; }; done
mkdir -p "$O" "$D"/{build/lib,firmware/{shaders,sound},tools,app}
for p in iosrun view vphone aeafs apfsfuse lib/libreims_vgpu_c.so; do strip -o "$D/build/$p" build/$p; done; ln -s libreims_vgpu_c.so "$D"/build/lib/libreims_vgpu.so; ln -s build/vphone "$D/vphone-launcher"
cp ios aot.sh l.sh dscsym.py install.sh VERSION README.md LICENSE LICENSES.md "$D"/; cp -r docs licenses "$D"/; cp app/vphone.svg "$D"/app/; cp tools/{newdata,resources,services,trust,xcode,car,draw,slim}.py "$D"/tools/; mkdir "$D"/tools/autolock; cp tools/autolock/autolock "$D"/tools/autolock/
cp -r firmware/{*.py,finish.sh,versions.json,models.json,helpers.sha256,*.xz,devices.txt} "$D"/firmware/; cp firmware/shaders/*.dylib "$D"/firmware/shaders/; cp firmware/sound/{Info.plist,vPhoneSound} "$D"/firmware/sound/
tar c --exclude=.build --exclude=xtool --exclude='*-host' examples | tar x -C "$D"
if [ -n "$BUNDLE" ]; then B=$D/build/qt; mkdir -p "$B"/{lib,plugins,qml/QtQuick}; printf '[Paths]\nPrefix=qt\n' > "$D/build/qt.conf"   # what the app imports, and what that needs
    for m in QtCore QtQml; do cp -r "$BUNDLE/qml/$m" "$B/qml/"; done; for m in Controls Dialogs Layouts Shapes Window Templates Effects; do [ ! -e "$BUNDLE/qml/QtQuick/$m" ] || cp -r "$BUNDLE/qml/QtQuick/$m" "$B/qml/QtQuick/"; done; cp "$BUNDLE"/qml/QtQuick/{qmldir,*.so,*.qmltypes} "$B/qml/QtQuick/"
    rm -rf "$B"/qml/QtQuick/Controls/{Fusion,Imagine,Material,Universal,FluentWinUI3,designer}; for m in platforms wayland-shell-integration wayland-decoration-client wayland-graphics-integration-client xcbglintegrations egldeviceintegrations imageformats iconengines tls platformthemes platforminputcontexts networkinformation; do [ ! -e "$BUNDLE/plugins/$m" ] || cp -r "$BUNDLE/plugins/$m" "$B/plugins/"; done
    rm -f "$B"/plugins/platforms/libq{eglfs,linuxfb,vnc,vkkhrdisplay,minimal*}.so "$B"/plugins/platformthemes/libqgtk3.so; rm -rf "$B"/plugins/egldeviceintegrations; find "$B" \( -name '*.debug' -o -name '*.qmltypes' -o -name '*.prl' -o -name 'objects-*' \) -prune -exec rm -rf {} +
    for i in 1 2 3 4 5 6; do find "$D/build/vphone" "$B" \( -name '*.so*' -o -name vphone \) -type f -exec readelf -d {} + 2>/dev/null | grep -oE '\[(libQt6|libicu)[^]]*' | tr -d '[' | sort -u | while read -r l; do [ -e "$B/lib/$l" ] || cp -L "$BUNDLE/lib/$l" "$B/lib/$l"; done; done
    X=/usr/lib/x86_64-linux-gnu; for l in libxcb-{cursor,icccm,image,keysyms,render-util,render,shape,xinerama,xkb,sync,xfixes,randr,shm,util}.so.? libwayland-{cursor,egl}.so.?; do for f in $X/$l; do [ ! -e "$f" ] || cp -L "$f" "$B/lib/"; done; done   # Qt's helpers for X11 and Wayland, which many systems do not have. Not libxkbcommon-x11: it fits only the libxkbcommon that it was built with
    find "$B" -name '*.so*' -type f -exec strip --strip-unneeded {} + 2>/dev/null || true; fi
find "$D" -name __pycache__ -prune -exec rm -rf {} +;
tools/checks/noapple.sh "$D" || { echo "package.sh: not packed"; exit 1; }
ZSTD_CLEVEL=${LEVEL:-19} ZSTD_NBTHREADS=0 tar --owner=0 --group=0 --sort=name -C "$T" --zstd -cf "$O/$N.tar.zst" "$N"; ls -la "$O/$N.tar.zst" | cut -c25-; (cd "$O"; sha256sum "$N.tar.zst" > "$N.tar.zst.sha256")
