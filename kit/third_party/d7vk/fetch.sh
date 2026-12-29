#!/usr/bin/env bash
# Fetches D7VK (zlib licence) at a fixed commit with its submodules, and applies the patches: those of ../dxvk that are
# about the code both have in common, then our own. See NOTES.md. Nothing fetched here is ever committed.
set -euo pipefail
cd "$(dirname "$0")"
commit=ee4fc6bda366ef6d421e8dc0e1446f702c3dbaec # DXVK 3.2.1 with src/ddraw; it also fixes the submodules' commits
shared=(0001-macos-and-moltenvk 0005-moltenvk-resource-lifetimes 0008-kit-device-child-references 0009-kit-mapped-memory)

rm -rf upstream
git init -q upstream
git -C upstream fetch -q --depth 1 https://github.com/WinterSnowfall/d7vk "$commit"
git -C upstream -c advice.detachedHead=false checkout -q FETCH_HEAD
git -C upstream submodule update -q --init --recursive --depth 1
for patch in "${shared[@]/#/../dxvk/patches/}" patches/*; do
    patch="${patch%.patch}.patch"
    [ -e "$patch" ] || { echo "$patch is missing" >&2; exit 1; }
    git -C upstream apply --whitespace=nowarn "../$patch"
    echo "applied $patch"
done
