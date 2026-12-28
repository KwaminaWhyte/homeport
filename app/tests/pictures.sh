#!/bin/zsh
# [GAMES=<folder>] pictures.sh <Homeport.app> <folder for the pictures> [report.json ...]: the cat's moods and Homeport's screens,
# drawn without a window. A report is what `make_game.py check <place>` prints. With SkiFree.app in GAMES its page is drawn too.
set -e; setopt extended_glob
app=$1 out=${2:A} here=${0:A:h}; shift 2
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
mkdir -p "$work/Pictures.app/Contents/"{MacOS,Resources} "$work/home" "$out"
if [[ -n ${GAMES:-} ]]; then cp -cR "$GAMES" "$work/home/Applications"; fi
ln -s "${app:A}/Contents/Resources/parts" "$work/Pictures.app/Contents/Resources/parts"
swiftc -parse-as-library -target arm64-apple-macos27.0 -o "$work/Pictures.app/Contents/MacOS/Pictures" "$here/pictures.swift" "$here"/../window/*.swift~*HomeportApp.swift
CFFIXED_USER_HOME="$work/home" HOME="$work/home" "$work/Pictures.app/Contents/MacOS/Pictures" "$out" "${@:A}"
