#!/usr/bin/env bash
# run.sh <Homeport.app> <ski32.exe> [other options of flows.swift, such as: -other game.exe, -download yes]
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd) app=$(cd "$1" && pwd) ski=$(cd "$(dirname "$2")" && pwd)/$(basename "$2")
shift 2
work=$(mktemp -d)
trap 'rm -r "$work"' EXIT
cp -cR "$app" "$work/Flows.app"
swiftc -parse-as-library -target arm64-apple-macos13 -o "$work/Flows.app/Contents/MacOS/Homeport" \
    "$here/flows.swift" "$here"/../window/{Library,Maker,Diary,Works,GameSettings,Saves}.swift
plutil -replace CFBundleIdentifier -string local.homeport.flows "$work/Flows.app/Contents/Info.plist" # not the player's own preferences
codesign --force --sign - "$work/Flows.app"
mkdir "$work/made" "$work/temporary"
TMPDIR=$work/temporary/ "$work/Flows.app/Contents/MacOS/Homeport" -folder "$work/made" -support "$work/support" -ski "$ski" "$@"
left=$(ls -A "$work/temporary" "$work/made" | grep -E 'homeport-|\.making-' || true)
[[ -z $left ]] || { echo "FAILED  left behind: $left"; exit 1; }
echo 'ok      nothing left behind'
codesign --verify --deep --strict "$work/Flows.app" || { echo 'FAILED  the app changed itself'; exit 1; }
echo 'ok      the app is as it was'
