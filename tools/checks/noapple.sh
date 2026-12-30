#!/bin/bash
# noapple.sh [FOLDER]: is anything of Apple's in here, or of vphone-cli's ready-made programs? Of the repository's files (no FOLDER), or of an unpacked package (FILES=LIST: only of those in it, each ended by a zero). package.sh asks it for every package.
# It knows the ways it could happen, not every one: look at new data files yourself too.
R=$(dirname "$(dirname "$(dirname "$(realpath "$0")")")"); cd "${1:-$R}" || exit 1; bad=0; no() { echo "not ours: $*"; bad=$((bad + 1)); }
OURS='^(\./)?(tools/autolock/autolock|firmware/shaders/libAppleParavirtCompilerPluginIOGPUFamily\.dylib|firmware/sound/vPhoneSound|tools/checks/Xcode/Classic/Assets\.xcassets/AppIcon\.appiconset/icon\.png|docs/images/(banner-dark|banner-light|devices)\.png)$'   # built from the source beside them, and our own drawings
if [ -n "$FILES" ]; then mapfile -d '' L < "$FILES"; elif [ -n "$1" ]; then mapfile -d '' L < <(find . -type f -print0); else mapfile -d '' L < <(git ls-files -z); fi
H=$(cut -d' ' -f1 "$R/firmware/helpers.sha256")
for f in "${L[@]}"; do
    case $f in *.ipsw|*.dmg|*.aea|*.im4p|*.im4m|*.img4|*.xip|*.tbd|*.car|*.metallib|*.ips|*.icns|*.ipa|*/dyld_shared_cache*) no "$f (kind of file)";; esac
    m=$(head -c 4 "$f" | od -An -tx1 | tr -d ' \n'); case $m in cffaedfe|cefaedfe|cafebabe|cafebabf) [[ $f =~ $OURS ]] || no "$f (a program for Apple's systems)";; 89504e47|ffd8ff*) [[ $f =~ $OURS ]] || no "$f (a picture: of what?)";; 53514c69|62706c69) no "$f (a database or a binary list)";; esac
    if head -c 65536 "$f" | grep -qaE 'IM4[PMR]|IMG4|MTLB' && [[ $f != *.py && $f != *.sh && $f != *.cpp && $f != *.h && $f != *.md && $f != *.patch ]]; then no "$f (Apple's firmware or shader format)"; fi
    [[ $f == *.patch || $f == licenses/* || $m == 7f454c46 || $m == 4d5a* ]] || ! grep -qaE '[A-Za-z0-9+/]{1500}' "$f" || no "$f (a long piece of recorded data)"                                       # (in a program for Linux or Windows these are names, one after another)
    [[ $f == licenses/* || $f == */licenses/* ]] || ! grep -qaiE 'copyright[^a-z]{0,20}(19|20)[0-9]{2}[^a-z]{0,12}apple|apple inc\. all rights' "$f" || no "$f (Apple's copyright line)"
    [ "$(stat -c %s "$f")" -gt 2000 ] && grep -qF "$(sha256sum "$f" | cut -d' ' -f1)" <<< "$H" && no "$f (vphone-cli's)"
done
if [ $bad != 0 ]; then echo "$bad to look at"; exit 1; fi
echo "nothing of Apple's found in ${#L[@]} files"
