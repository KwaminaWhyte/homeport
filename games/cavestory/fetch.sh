#!/usr/bin/env bash
# Cave Story, freeware by Studio Pixel, in English by Aeon Genesis, 1.1 MB. Only the .exe was ever published. Never commit it.
# With the .zip already on disk: fetch.sh cavestoryen.zip
set -euo pipefail
cd "$(dirname "$0")" && here="$PWD" && cd - > /dev/null
mkdir -p "$here/upstream"
zip="$here/upstream/cavestoryen.zip"
if [ $# -gt 0 ]; then cp "$1" "$zip"; else curl -fsSL -o "$zip" https://www.cavestory.org/downloads/cavestoryen.zip; fi
[ "$(shasum -a 256 "$zip" | cut -d' ' -f1)" = aa87fa30bee9b4980640c7e104791354e0f1f6411ee0d45a70af70046aa0685f ] || { echo "not the expected cavestoryen.zip" >&2; exit 1; }
unzip -qo "$zip" -d "$here/upstream"
# What the game reads at run time, beside the program as it was.
mkdir -p "$here/data"
cp -R "$here/upstream/CaveStory/data" "$here/upstream/CaveStory/Config.dat" "$here/upstream/CaveStory/Manual" "$here/upstream/CaveStory/Manual.html" "$here/data/"
