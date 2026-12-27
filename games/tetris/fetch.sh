#!/usr/bin/env bash
# Unlicense. Fetched, never committed here.
set -euo pipefail
cd "$(dirname "$0")"
git clone -q https://github.com/eliangcs/tetris-win32 upstream
git -C upstream checkout -q 85c6d0a30b3914966f8d59093b2ca5261635ba10
