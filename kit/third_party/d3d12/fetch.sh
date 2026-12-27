#!/usr/bin/env bash
# Fetches what the kit's Direct3D 12 needs beside DXVK's MoltenVK, each at a fixed commit: dxil-spirv (MIT) with its
# dxbc-spirv and SPIRV-Headers, Microsoft's DirectX-Headers (MIT) and Khronos' Vulkan-Headers (Apache 2.0 or MIT).
# See NOTES.md. Nothing fetched here is ever committed.
set -euo pipefail
cd "$(dirname "$0")"

fetch() { # <folder> <repository> <commit>
    git init -q "upstream/$1"
    git -C "upstream/$1" fetch -q --depth 1 "https://github.com/$2" "$3"
    git -C "upstream/$1" -c advice.detachedHead=false checkout -q FETCH_HEAD
    echo "fetched $2 $3"
}

rm -rf upstream
mkdir upstream
fetch dxil-spirv HansKristian-Work/dxil-spirv 5544e4080ad9d13863be6c2809b627a183d99c6e # its submodules have these commits:
fetch dxil-spirv/third_party/spirv-headers KhronosGroup/SPIRV-Headers f6f78c717057ac7f5f3ea021f3f962aaf9d4da7e
fetch dxil-spirv/subprojects/dxbc-spirv doitsujin/dxbc-spirv ffb2ce3d07acbeebcc0599a6de97c6972a5cea4e
fetch directx-headers microsoft/DirectX-Headers 6064ae312901a77e8700e84a2341470d050fcbca # tag v1.721.2
fetch vulkan-headers KhronosGroup/Vulkan-Headers 6802bb4733b63ed5efd3adb308a6c885ef180ea1 # the one DXVK 3.2.1 uses
