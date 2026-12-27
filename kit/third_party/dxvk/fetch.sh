#!/usr/bin/env bash
# Fetches DXVK 3.2.1 (zlib licence) at a fixed commit with its submodules, applies our patches, and
# fetches the MoltenVK 1.4.2 release (Apache 2.0). See NOTES.md. Nothing fetched here is ever committed.
set -euo pipefail
cd "$(dirname "$0")"
commit=83247ae03db742faee609d31619a86dcdbfe0a3e # tag v3.2.1; it also fixes the submodules' commits

rm -rf upstream
git init -q upstream
git -C upstream fetch -q --depth 1 https://github.com/doitsujin/dxvk "$commit"
git -C upstream -c advice.detachedHead=false checkout -q FETCH_HEAD
git -C upstream submodule update -q --init --recursive --depth 1
for patch in patches/*.patch; do
    [ -e "$patch" ] || continue
    git -C upstream apply --whitespace=nowarn "../$patch"
    echo "applied $patch"
done

rm -rf moltenvk
mkdir moltenvk
curl -fsSL -o moltenvk/MoltenVK-macos.tar https://github.com/KhronosGroup/MoltenVK/releases/download/v1.4.2/MoltenVK-macos.tar
echo "f95765a6229cb7b915990a2890ce12ebe36a730b021545d3d52ae69ce4c4024e  moltenvk/MoltenVK-macos.tar" | shasum -a 256 -c -
tar xf moltenvk/MoltenVK-macos.tar -C moltenvk --strip-components 1 MoltenVK/LICENSE MoltenVK/MoltenVK/dynamic/dylib/macOS/libMoltenVK.dylib
rm moltenvk/MoltenVK-macos.tar
