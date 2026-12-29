#!/usr/bin/env bash
# Builds D7VK as one Mac library, out/libdxvk_ddraw.dylib. Run fetch.sh first. It runs on the MoltenVK of ../dxvk, which
# must have been built. Needs meson, ninja and glslang (brew install meson ninja glslang); the library itself does not.
set -euo pipefail
cd "$(dirname "$0")"
kit="$(cd ../.. && pwd)"
export MACOSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET:-15.0}"

# The kit's DirectDraw headers live beside its windows.h, and DXVK needs its own windows.h: so links to these alone.
mkdir -p build/kit_headers/rr95_win32 out
for header in ddraw.h ddraw4.h ddraw7.h rr95_win32/ddraw_classes.h; do
    ln -sf "$kit/src/platform/posix/include/$header" "build/kit_headers/$header"
done
headers="$PWD/build/kit_headers:$kit/include_d3d7:$kit/include_d3d9:$kit/src/d3d7:$kit/src/d3d9"
if [ ! -f build/library/build.ninja ]; then
    meson setup build/library upstream --buildtype release -Db_ndebug=true -Dkit_headers="$headers" \
        -Denable_ddraw=true -Denable_dxgi=false -Denable_d3d8=false -Denable_d3d10=false -Denable_d3d11=false \
        -Dnative_sdl3=disabled -Dnative_sdl2=disabled -Dnative_glfw=disabled -Dnative_xcb=disabled -Dnative_wayland=disabled
else
    meson configure build/library -Dkit_headers="$headers"
fi
nice ninja -C build/library ${JOBS:+-j "$JOBS"}
cp build/library/src/ddraw/libdxvk_ddraw.0.dylib out/libdxvk_ddraw.dylib
strip -x out/libdxvk_ddraw.dylib
install_name_tool -id @rpath/libdxvk_ddraw.dylib out/libdxvk_ddraw.dylib
codesign -f -s - out/libdxvk_ddraw.dylib
for part in upstream upstream/subprojects/dxbc-spirv upstream/subprojects/libdisplay-info; do
    printf '==== %s ====\n\n' "$(basename "${part/#upstream/d7vk}")"
    cat "$part/LICENSE"
    echo
done > out/D7VK-licences.txt
ls -l out
