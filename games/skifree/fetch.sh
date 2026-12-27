#!/usr/bin/env bash
# The source has no licence and is never committed here.
set -euo pipefail
cd "$(dirname "$0")"
git clone -q https://github.com/yuv422/skifree_decomp upstream
curl -fsSL -o ski32.exe https://ski.ihoc.net/ski32.exe
[ "$(md5 -q ski32.exe)" = c5515451d8f90a822457a4a8e4bf1791 ] || { echo "unexpected ski32.exe" >&2; exit 1; }
