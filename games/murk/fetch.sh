#!/usr/bin/env bash
# Murk, MIT licence, by Mark Longo. The source is never edited or committed here.
set -euo pipefail
cd "$(dirname "$0")"
commit=ae600861807d8aa5e805c9008ab2b0dfc3857237
from="${1:-https://github.com/moonwho101/Murk}"
git clone -q "$from" upstream
git -C upstream checkout -q "$commit"
# What the game reads at run time, laid out as it was: it starts in bin and looks for ../artwork and ../sound.
mkdir -p data/bin
cp upstream/bin/levels*.dat upstream/bin/murk.sav upstream/bin/server.cfg data/bin/
cp -R upstream/sound data/sound
mkdir -p data/artwork
cp upstream/artwork/*.bmp data/artwork/
