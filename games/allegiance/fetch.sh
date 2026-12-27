#!/usr/bin/env bash
# Allegiance, MIT: https://github.com/FreeAllegiance/Allegiance
set -euo pipefail
cd "$(dirname "$0")"
commit=c1065318bfd6459173fbd2434661c2231d67106e
git init -q upstream
git -C upstream fetch -q --depth 1 https://github.com/FreeAllegiance/Allegiance "$commit"
git -C upstream checkout -q -f FETCH_HEAD
# Each patch is explained in NOTES.md.
for patch in patches/*.patch; do git -C upstream apply "../$patch"; done
# The free artwork, MIT, about 800 MB: https://github.com/FreeAllegiance/Artwork
artwork=4a60aa636405de66bca6bf48bff99c25a16a2ca3
git init -q artwork
git -C artwork fetch -q --depth 1 https://github.com/FreeAllegiance/Artwork "$artwork"
git -C artwork checkout -q FETCH_HEAD
# Lua 5.3.4, MIT: the client links the closed copy of it that upstream ships for Windows.
mkdir -p lua
curl -fsSL https://www.lua.org/ftp/lua-5.3.4.tar.gz -o lua/lua.tar.gz
echo "f681aa518233bc407e23acf0f5887c884f17436f000d453b2491a9f11a52400c  lua/lua.tar.gz" | shasum -a 256 -c - > /dev/null
tar -xzf lua/lua.tar.gz -C lua --strip-components 1
