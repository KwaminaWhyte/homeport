#!/usr/bin/env bash
# build.sh <build folder> <python with capstone and pefile> [folder with the libraries' sources already downloaded]
# Makes <build folder>/Homeport.app. Needs Xcode, and from Homebrew cmake, ninja, uv, llvm@22, lld@22, zstd,
# and for app/tools.sh go, boost, sevenzip, unar and unshield. app/tools.sh builds innoextract itself.
set -euo pipefail
cd "$(dirname "$0")/.."
app/libraries.sh "$1/app-libraries" "${3:-}" > /dev/null
app/parts.sh "$1" "$2"
app=$1/Homeport.app contents=$1/Homeport.app/Contents
if [[ -d $app ]]; then rm -r "$app"; fi
mkdir -p "$contents"/{MacOS,Resources}
# The compiler inside is built for macOS 27, so the app asks for that. The window alone would run from 14: see app/tests/window_macos14.sh.
# The games it makes still run from 13.
swiftc -O -parse-as-library -target arm64-apple-macos27.0 -o "$contents/MacOS/Homeport" app/window/*.swift
cp -cR "$1/app-parts" "$contents/Resources/parts"
cp app/window/Info.plist "$contents/Info.plist"
cp app/window/icon.png "$contents/Resources/icon.png"
swift app/app_icon.swift app/window/icon.png "$contents/Resources/AppIcon.icns"
plutil -lint "$contents/Info.plist" > /dev/null
# Before it is signed: no app with a path of this Mac in it is finished. It says which file has one.
/usr/bin/python3 -IB app/own_paths.py "$app" "$PWD"
# The programs inside are signed one by one: codesign does not look for them in Resources.
find "$contents/Resources/parts" -type f \( -perm +111 -o -name '*.dylib' -o -name '*.so' \) -print0 | while IFS= read -r -d '' file; do
    if file -b "$file" | grep -q Mach-O; then codesign --force --sign - "$file" 2> /dev/null; fi
done
codesign --force --sign - "$app"
codesign --verify --deep --strict "$app"
du -sh "$app"
