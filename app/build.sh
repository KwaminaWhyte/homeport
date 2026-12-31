#!/usr/bin/env bash
# build.sh <build folder> <python with capstone and pefile> [folder with the libraries' sources already downloaded]
# Makes <build folder>/Homeport.app. Needs Xcode, and from Homebrew cmake, ninja, uv, llvm@22, lld@22, zstd,
# and for app/tools.sh go, cargo and sevenzip. app/unpackers.sh and app/tools.sh build the other unpackers themselves.
set -euo pipefail
trap 'echo "$0 stopped at line $LINENO" >&2' ERR
cd "$(dirname "$0")/.."
app/libraries.sh "$1/app-libraries" "${3:-}" > /dev/null
app/unpackers.sh "$1/app-unpackers" "${3:-}" > /dev/null
app/parts.sh "$1" "$2"
app=$1/Homeport.app contents=$1/Homeport.app/Contents
if [[ -d $app ]]; then rm -r "$app"; fi
mkdir -p "$contents"/{MacOS,Resources}
# Our own compiler runs on macOS 15, as the games do that Homeport makes. Homebrew's is built for macOS 27, so an app with that one asks for 27.
# The window alone would run from 14: see app/tests/window_macos14.sh.
if [[ -x kit/third_party/llvm/out/bin/clang ]]; then least=15.0; else least=27.0; fi
whole=$(cd "$contents" && pwd)
app/intents.sh "$least" "$whole/MacOS/Homeport" "$whole/Resources"
cp -cR "$1/app-parts" "$contents/Resources/parts"
cp app/window/Info.plist "$contents/Info.plist"
app/stamp_version.sh "$contents/Info.plist"
plutil -replace LSMinimumSystemVersion -string "$least" "$contents/Info.plist"
cp app/window/icon.png "$contents/Resources/icon.png"
swift app/app_icon.swift app/window/icon.png "$contents/Resources/AppIcon.icns"
plutil -lint "$contents/Info.plist" > /dev/null
# Before it is signed: no app with a path of this Mac in it is finished. It says which file has one.
/usr/bin/python3 -IB app/own_paths.py "$app" "$PWD"
# The programs inside are signed one by one: codesign does not look for them in Resources.
find "$contents/Resources/parts" -type f \( -perm +111 -o -name '*.dylib' -o -name '*.so' \) -print0 | while IFS= read -r -d '' file; do
    if ! file -b "$file" | grep -q Mach-O; then continue; fi
    codesign --force --sign - "$file" 2> /dev/null
    needs=$(otool -l "$file" | awk '$1 == "minos" || $1 == "version" { print $2; exit }')
    if [[ $(printf '%s\n' "$needs" "$least" | sort -V | tail -1) != "$least" ]]; then echo "$file needs macOS $needs, and the app says $least" >&2; exit 1; fi
done
codesign --force --sign - "$app"
codesign --verify --deep --strict "$app"
du -sh "$app"
