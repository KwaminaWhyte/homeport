#!/usr/bin/env bash
# Builds dxil-spirv, which turns Direct3D shaders into Vulkan's, as a Mac library in out/, beside the headers the kit's
# Direct3D 12 is built with. Run fetch.sh first. Needs cmake and ninja. What is in out/ can be copied to another Mac.
set -euo pipefail
cd "$(dirname "$0")"
export MACOSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET:-13.0}" # what the Homeport app is built for

cmake -G Ninja -S upstream/dxil-spirv -B build -DCMAKE_BUILD_TYPE=Release -DDXIL_SPIRV_CLI=OFF
ninja -C build dxil-spirv-c-shared
rm -rf out
mkdir -p out/include
cp "$(find build -maxdepth 1 -name 'libdxil-spirv-c-shared*.dylib' -type f | head -1)" out/libdxil-spirv.dylib
strip -x out/libdxil-spirv.dylib
install_name_tool -id @rpath/libdxil-spirv.dylib out/libdxil-spirv.dylib
codesign -f -s - out/libdxil-spirv.dylib
cp upstream/dxil-spirv/dxil_spirv_c.h out/include/
cp -R upstream/directx-headers/include/directx upstream/vulkan-headers/include/vulkan upstream/vulkan-headers/include/vk_video out/include/
licence() { printf '==== %s ====\n\n' "$1"; cat "$2"; echo; }
comment() { printf '==== %s ====\n\n' "$1"; sed '/^$/q' "$2"; } # the licence is the file's first comment
{
    licence dxil-spirv upstream/dxil-spirv/LICENSE.MIT
    comment "dxil-spirv's bc-decoder" upstream/dxil-spirv/third_party/bc-decoder/llvm_decoder.h
    comment "dxil-spirv's SPIR-V builder, from glslang" upstream/dxil-spirv/third_party/glslang-spirv/SpvBuilder.h
    licence dxbc-spirv upstream/dxil-spirv/subprojects/dxbc-spirv/LICENSE
    licence SPIRV-Headers upstream/dxil-spirv/third_party/spirv-headers/LICENSE
    licence DirectX-Headers upstream/directx-headers/LICENSE
    licence Vulkan-Headers upstream/vulkan-headers/LICENSE.md
} > out/Direct3D-12-licences.txt
ls -l out
