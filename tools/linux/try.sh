#!/bin/bash
# try.sh PACKAGE.tar.zst: installs the package on a clean Ubuntu and a clean Fedora in containers (podman, without root), as docs/INSTALL.md says, opens the app without a screen, and takes it away again.
# No phone starts here: that needs Apple's iOS, which a build machine does not have.
set -e; F=$(realpath "$1"); [ -e "$F.sha256" ] || { echo "try.sh: $F.sha256 is missing"; exit 1; }; H=$(dirname "$(realpath "$0")"); bad=0
p() { if [ -n "$WORK" ]; then podman --root "$WORK/pod" --runroot "$WORK/run" "$@"; else podman "$@"; fi; }
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; J=()
for i in ubuntu:24.04 fedora:44; do p run --rm --privileged -v "${F%/*}":/package:ro,z -v "$H/tried.sh":/tried.sh:ro,z "docker.io/library/$i" bash /tried.sh "${F##*/}" > "$T/$i" 2>&1 & J+=($!); done
for i in ubuntu:24.04 fedora:44; do r=0; wait "${J[0]}" || r=$?; J=("${J[@]:1}"); echo "== $i"; cat "$T/$i"; [ $r = 0 ] || { echo "$i: it failed ($r)"; bad=1; }; done; exit $bad
