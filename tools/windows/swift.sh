#!/bin/bash
# tools/windows/swift.sh: installs Swift for Windows silently, for a build machine: tools/windows/build.sh macros needs it. The version that was tested, 2 GB. In Git Bash.
set -e; V=6.4.4; SUM=ead2fd8269437d2fbb993f076f05d04824a93b685f0d290d0cedf4c35a51a525; F=$(cygpath -u "${RUNNER_TEMP:-$TEMP}")/swift-$V.exe
curl -fsSL --retry 3 -o "$F" https://download.swift.org/swift-$V-release/windows10/swift-$V-RELEASE/swift-$V-RELEASE-windows10.exe; echo "$SUM *$F" | sha256sum -c -
MSYS2_ARG_CONV_EXCL='*' "$F" /quiet /norestart /log "$(cygpath -w "$F.log")" || { tail -40 "$F.log"; exit 1; }; rm "$F"
