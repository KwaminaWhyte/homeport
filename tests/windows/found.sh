#!/bin/sh
# found.sh program home: runs found.cpp twice, and looks at what is kept for Homeport about the DLL that was not converted.
set -e
rm -rf "$2"
mkdir -p "$2/Library/Application Support"
kept="$2/Library/Application Support/$(basename "$1")/not converted"
HOME=$2 "$1" --clock virtual
HOME=$2 "$1" --clock virtual
[ ! -e "$kept/stopped.txt" ] || { echo "FAILED  it did not stop in a DLL"; exit 1; }
if HOME=$2 "$1" --clock virtual '!'; then echo "FAILED  it ends in a DLL"; exit 1; fi
[ "$(cat "$kept/stopped.txt")" = found_named.dll ] || { echo "FAILED  which DLL that was"; exit 1; }
[ "$(wc -l < "$kept/list.txt")" -eq 1 ] || { echo "FAILED  one line about it"; exit 1; }
read -r sha where < "$kept/list.txt"
case $where in */Two*.tmp) ;; *) echo "FAILED  its path: $where"; exit 1 ;; esac
[ "$(shasum -a 256 "$kept/$sha.dll" | cut -d ' ' -f 1)" = "$sha" ] || { echo "FAILED  the copy of it"; exit 1; }
