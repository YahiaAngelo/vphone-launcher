#!/bin/bash
# inside.sh: the part of old.sh that runs in the container
set -e; X=$HOME/extra; mkdir -p "$X"; J=${JOBS:-$(nproc)}
# Qt's own server is not always there: then a mirror, for the checksum says whether it is the same file
fetch() { local u; for u in "$2" "${2/download.qt.io/mirrors.dotsrc.org\/qtproject}" "${2/download.qt.io/ftp.fau.de\/qtproject}"; do curl -fsSL --connect-timeout 20 --speed-limit 20000 --speed-time 30 --retry 2 -o "$1" "$u" && return; done; return 1; }
get() { [ -e "$X/$1" ] && echo "$3 *$X/$1" | sha256sum -c --status - && return; fetch "$X/$1" "$2"; echo "$3 *$X/$1" | sha256sum -c --status - || { sha256sum "$X/$1"; echo "inside.sh: $1 is not the file that was tested"; exit 1; }; }
# Qt, as its makers build it for older systems
U=https://download.qt.io/online/qtsdkrepository/linux_x64/desktop/qt6_6121/qt6_6121/qt.qt6.6121; V=6.12.1-0-202611180427; T=-Linux-RHEL_9_6-GCC-Linux-RHEL_9_6-X86_64.7z; Q=$X/qt
get qtbase.7z $U.linux_gcc_64/${V}qtbase$T 4d788ab11c38af56f0d6fead23cf6e133e5fb9c8c31ffe41bfc1df2a21c1dc39 & get qtdeclarative.7z $U.linux_gcc_64/${V}qtdeclarative$T f1099a9debf5c610ea4d59504dda85b62536febc62e68f47e47cb65c870f08d5 & get qtsvg.7z $U.linux_gcc_64/${V}qtsvg$T 7f1be015cf4adb403e671410931605da3ec4d446cd18407fdac16199dab2e75e & get qtwayland.7z $U.linux_gcc_64/${V}qtwayland$T df935afbc94287e2f916ce24d27758cbc63c3368eb194ba815c434ee8fc56565 &
get qtshadertools.7z $U.addons.qtshadertools.linux_gcc_64/${V}qtshadertools$T 2bedd95167d4af3ae0fde66bcf018cc464ebad151d4c9cbd6a085c1b807f43fb & get icu.7z $U.linux_gcc_64/${V}icu-linux-Rhel8.6-x86_64.7z 5e2f2e0016e4c3264a2eb38073e65f4a39b7aea8d48424e205551b3ac44c5937 & get curl.tar.xz https://curl.se/download/curl-8.16.0.tar.xz 40c8cddbcb6cc6251c03dea423a472a6cea4037be654ba5cf5dec6eb2d22ff1d &
get openssl.tar.gz https://github.com/openssl/openssl/releases/download/openssl-3.5.4/openssl-3.5.4.tar.gz 967311f84955316969bdb1d8d4b983718ef42338639c621ec4c34fddef355e99 &
for j in $(jobs -p); do wait "$j"; done
if [ ! -e "$Q/bin/qmake" ]; then rm -rf "$Q" "$Q.part"; mkdir "$Q.part"; for f in qtbase qtdeclarative qtsvg qtwayland qtshadertools; do 7z x -y -bso0 -bsp0 -o"$Q.part" "$X/$f.7z"; done; 7z x -y -bso0 -bsp0 -o"$Q.part/lib" "$X/icu.7z"
    B=$(dirname "$(dirname "$(find "$Q.part" -path '*/bin/qmake' | head -1)")"); [ "$B" = "$Q.part" ] || { mv "$Q.part"/lib/libicu* "$B"/lib/ 2>/dev/null || true; }; mv "$B" "$Q"; rm -rf "$Q.part"; fi
# OpenSSL with HPKE (3.2 or newer), which Apple's image keys need, and a small curl, both inside the program that uses them
[ -e "$X/openssl/lib/libssl.a" ] || { rm -rf "$X"/openssl-3.5.4 "$X/curl"; tar xf "$X/openssl.tar.gz" -C "$X"; (cd "$X/openssl-3.5.4"; ./Configure --prefix="$X/openssl" --libdir=lib --openssldir=/etc/ssl no-shared no-tests no-apps no-docs no-module no-legacy > configure.out 2>&1 && make -j"$J" > make.out 2>&1 && make install_sw >> make.out 2>&1) || { tail -5 "$X"/openssl-3.5.4/{configure,make}.out; exit 1; }; }
[ -e "$X/curl/lib/libcurl.a" ] || { rm -rf "$X"/curl-8.16.0; tar xf "$X/curl.tar.xz" -C "$X"; (cd "$X/curl-8.16.0"; CC=gcc ./configure --prefix="$X/curl" --disable-shared --with-openssl="$X/openssl" --without-libpsl --without-zstd --without-brotli --without-nghttp2 --without-libidn2 --disable-ldap --disable-manual --disable-docs --enable-http \
    --disable-{ftp,file,dict,telnet,tftp,pop3,imap,smb,smtp,gopher,mqtt,rtsp} > configure.out 2>&1 && make -j"$J" install > make.out 2>&1) || { tail -5 "$X"/curl-8.16.0/{configure,make}.out; exit 1; }; }
export CARGO_HOME=$HOME/cargo RUSTUP_HOME=$HOME/rustup PATH=$HOME/cargo/bin:$PATH; command -v cargo > /dev/null || curl -fsSL https://sh.rustup.rs | sh -s -- -y -q --default-toolchain none --no-modify-path > /dev/null 2>&1
export PKG_CONFIG_PATH=$X/openssl/lib/pkgconfig:$X/curl/lib/pkgconfig:$Q/lib/pkgconfig CMAKE_PREFIX_PATH=$Q LD_LIBRARY_PATH=$Q/lib OLD=1; git config --global --add safe.directory '*'; touch firmware/shaders/*.dylib
./build.sh
BUNDLE=$Q ./package.sh
