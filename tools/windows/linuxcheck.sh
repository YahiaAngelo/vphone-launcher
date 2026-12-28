#!/bin/bash
# On a Windows PC with WSL: is Linux still right? Builds this checkout's engine and dynarmic's tests in a folder of their own in WSL (~/ios-native-check) and runs what needs no phone. Development only; the program itself never needs WSL.
# tools/windows/linuxcheck.sh [NAME]: NAME keeps a second build beside the first (default: now). Run it in Git Bash.
if [ -z "$IN_WSL" ]; then cd "$(dirname "$0")/../.."; T=$(mktemp -d); git ls-files -co --exclude-standard | tar cf "$T/src.tar" -T -
    C=$(sed -n 's/^.*take dynarmic [^ ]* \([0-9a-f]*\) .*/\1/p' build.sh); git -C dynarmic archive --prefix=dynarmic/ "$C" -o "$(cygpath -m "$T")/dyn.tar"; tar cf "$T/ext.tar" --exclude=.git dynarmic/externals; [ -e build/boost.tar ] || tar cf build/boost.tar third/boost
    H=crates/reims-vgpu-c/include/reims_vgpu.h; G=$(sed -n 's/^.*take third\/reims-vgpu [^ ]* \([0-9a-f]*\);.*/\1/p' build.sh)   # all that the engine needs of the GPU library to compile
    [ -e "build/reims-$G.h" ] || gh api "repos/YahiaAngelo/reims-vgpu/contents/$H?ref=$G" -H "Accept: application/vnd.github.raw" > "build/reims-$G.h"; cp "build/reims-$G.h" "$T/reims.h"
    W=$(cygpath -m "$T"); P=/mnt/$(echo "${W%%:*}" | tr A-Z a-z)${W#*:}; B=$(cygpath -m "$PWD"); B=/mnt/$(echo "${B%%:*}" | tr A-Z a-z)${B#*:}
    MSYS_NO_PATHCONV=1 wsl.exe -- env IN_WSL=1 P="$P" B="$B" NAME="${1:-now}" bash -s < tools/windows/linuxcheck.sh 2> >(tr -d '\0' | grep -v 'Failed to mount' >&2); r=$?; rm -r "$T"; exit $r; fi
set -e; D=~/ios-native-check/$NAME; mkdir -p "$D"; cd "$D"; rm -rf src app tools firmware; tar xf "$P/src.tar"; [ -e third/boost ] || tar xf "$B/build/boost.tar"
mkdir -p third/reims-vgpu/crates/reims-vgpu-c/include; cmp -s "$P/reims.h" third/reims-vgpu/crates/reims-vgpu-c/include/reims_vgpu.h || cp "$P/reims.h" third/reims-vgpu/crates/reims-vgpu-c/include/reims_vgpu.h
# dynarmic anew only when its patch or version is another: exactly what build.sh makes on Linux
K=$(cat dynarmic.patch build.sh | sha256sum | cut -c1-16); [ "$(cat dyn.key 2>/dev/null)" = "$K" ] || { rm -rf dynarmic; tar xf "$P/dyn.tar"; tar xf "$P/ext.tar"; (cd dynarmic && patch -s -p1 < ../dynarmic.patch); echo "$K" > dyn.key; }
[ -e build/build.ninja ] || cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=Release . > cmake.out 2>&1 || { tail -20 cmake.out; exit 1; }
ninja -C build iosrun > engine.out 2>&1 || { grep -E "error|FAILED" engine.out | head -30; exit 1; }; echo "engine: built ($(grep -c warning: engine.out || true) warnings)"
T=build-tests; [ -e $T/build.ninja ] || cmake -G Ninja -S dynarmic -B $T -DCMAKE_BUILD_TYPE=Release -DDYNARMIC_TESTS=ON -DDYNARMIC_FRONTENDS=A64 -DDYNARMIC_USE_BUNDLED_EXTERNALS=ON -DDYNARMIC_WARNINGS_AS_ERRORS=OFF -DBoost_NO_BOOST_CMAKE=ON -DBoost_INCLUDE_DIR="$D/third/boost/usr/include" > tests.out 2>&1 || { tail -20 tests.out; exit 1; }
ninja -C $T > tests.out 2>&1 || { grep -E "error|FAILED" tests.out | head; exit 1; }
# the tests do not depend on each other: all at once, then what each said
for t in ostest memtest; do g++ -std=c++20 -O2 -Wall -Isrc -o $t tools/checks/$t.cpp src/os_linux.cpp -lpthread & done; g++ -std=c++20 -O2 -o posixtest tools/checks/posixtest.cpp & wait
D=$T/tests/dynarmic_tests; set +e; bad=0; p=(); run() { "${@:2}" > "$1.txt" 2>&1 & p+=("$!:$1"); }; run dynarmic $D; run rand2 $D "A64: rand2"; run ostest ./ostest; run memtest ./memtest; run posixtest ./posixtest $(mktemp -d files.XXXX)
for x in "${p[@]}"; do wait "${x%%:*}"; r=$?; n=${x#*:}; echo "$n: $([ $r = 0 ] && echo passed || echo "FAILED ($r)"): $(grep . "$n.txt" | tail -1)"; [ $r = 0 ] || { bad=1; grep -vE '^right' "$n.txt" | tail -20; }; done
# real iPhone programs, if ~/ios-native-check/mini has a part of a system (sys, dsc, devices.txt, empty data/var and data/tmp): the same words as from the build named "before"
M=~/ios-native-check/mini; O=~/ios-native-check/before/build/iosrun; [ -e $M/dsc ] && [ -x $O ] || { echo "programs: not tested, no system or no build to compare with"; exit $bad; }
export IOSRUN_SYSTEM=$M IOSRUN_DATA=$M/data IOSRUN_DEVICE=$M; n=0; same=0; for p in /bin/ps /usr/bin/vm_stat /usr/bin/truncate /usr/bin/zprint /usr/bin/hidutil /usr/bin/nfsstat /usr/bin/taskinfo /usr/bin/umtool; do n=$((n + 1)); b=prog-$(basename $p)
    (timeout 20 $O $p > $b.old 2>&1; echo "exit $?" >> $b.old) & (timeout 20 build/iosrun $p > $b.new 2>&1; echo "exit $?" >> $b.new) & done; wait
for b in prog-*.new; do o=${b%.new}.old; clean() { sed -E 's/0x[0-9a-f]+/X/g; s/[0-9]+/N/g' "$1"; }; if [ "$(clean $b)" = "$(clean $o)" ]; then same=$((same + 1)); else echo "differs: $b"; diff $o $b | head -5; bad=1; fi; done; echo "programs: $same of $n say the same as before ($(cat prog-*.new | grep -c '^exit 0') end with 0)"; exit $bad
