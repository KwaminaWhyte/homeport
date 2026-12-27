#!/usr/bin/env bash
# Builds DXVK's Direct3D 8, 9 and 11 as Mac libraries in out/, beside the MoltenVK it runs on. Run fetch.sh first.
# Needs meson, ninja and glslang (brew install meson ninja glslang). The libraries in out/ need none of
# them and can be copied to another Mac.
set -euo pipefail
cd "$(dirname "$0")"
kit="$(cd ../.. && pwd)"
export MACOSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET:-15.0}"

headers="$kit/include_d3d8:$kit/include_d3d9:$kit/src/d3d8:$kit/src/d3d9"
# enable_d3d10 is only for d3d10core.dll, one function that patch 0007 writes into the d3d11 library instead: the
# Direct3D 10 objects are always built into it.
if [ ! -f build/build.ninja ]; then
    meson setup build upstream --buildtype release -Db_ndebug=true \
        -Dkit_headers="$headers" \
        -Denable_dxgi=true -Denable_d3d8=true -Denable_d3d10=false -Denable_d3d11=true \
        -Dnative_sdl3=disabled -Dnative_sdl2=disabled -Dnative_glfw=disabled -Dnative_xcb=disabled -Dnative_wayland=disabled
else
    meson configure build -Dkit_headers="$headers" -Denable_d3d8=true -Denable_dxgi=true -Denable_d3d11=true
fi
ninja -C build
mkdir -p out
cp build/src/d3d9/libdxvk_d3d9.0.dylib out/libdxvk_d3d9.dylib
cp build/src/d3d8/libdxvk_d3d8.0.dylib out/libdxvk_d3d8.dylib
cp build/src/dxgi/libdxvk_dxgi.0.dylib out/libdxvk_dxgi.dylib
cp build/src/d3d11/libdxvk_d3d11.0.dylib out/libdxvk_d3d11.dylib
strip -x out/libdxvk_d3d9.dylib out/libdxvk_dxgi.dylib out/libdxvk_d3d11.dylib
install_name_tool -id @rpath/libdxvk_d3d9.dylib out/libdxvk_d3d9.dylib
install_name_tool -id @rpath/libdxvk_dxgi.dylib out/libdxvk_dxgi.dylib
install_name_tool -id @rpath/libdxvk_d3d11.dylib out/libdxvk_d3d11.dylib
install_name_tool -change @rpath/libdxvk_dxgi.0.dylib @rpath/libdxvk_dxgi.dylib out/libdxvk_d3d11.dylib
strip -x out/libdxvk_d3d8.dylib
install_name_tool -id @rpath/libdxvk_d3d8.dylib -change @rpath/libdxvk_d3d9.0.dylib @rpath/libdxvk_d3d9.dylib out/libdxvk_d3d8.dylib
lipo moltenvk/MoltenVK/dynamic/dylib/macOS/libMoltenVK.dylib -thin arm64 -output out/libMoltenVK.dylib
codesign -f -s - out/libdxvk_d3d8.dylib out/libdxvk_d3d9.dylib out/libdxvk_dxgi.dylib out/libdxvk_d3d11.dylib out/libMoltenVK.dylib
for part in upstream upstream/subprojects/dxbc-spirv upstream/subprojects/libdisplay-info moltenvk; do
    printf '==== %s ====\n\n' "$(basename "${part/#upstream/dxvk}")"
    cat "$part/LICENSE"
    echo
done > out/Direct3D-licences.txt
ls -l out
