#!/usr/bin/env bash
# parts.sh <build folder> <python with capstone and pefile>: everything make_game.py needs, in <build folder>/app-parts.
# The compiler is ours (kit/third_party/llvm), or else Homebrew's llvm@22, lld@22 and zstd, whose licences allow passing them on.
# Python is uv's relocatable build.
set -euo pipefail
trap 'echo "$0 stopped at line $LINENO" >&2' ERR
cd "$(dirname "$0")/.."
build=$(cd "$1" && pwd) venv=$2 brew=/opt/homebrew/opt
parts=$build/app-parts prefix=$build/app-libraries/prefix
python=$(uv python find --managed-python --no-project 3.10)
python=$(cd "$(dirname "$python")/.." && pwd -P)
if [[ -d $parts ]]; then rm -r "$parts"; fi
mkdir -p "$parts"/{compiler/bin,compiler/lib,compiler/clang/include,convert,packages,libraries,python/bin,python/lib}

PKG_CONFIG_LIBDIR=$prefix/lib/pkgconfig PKG_CONFIG_PATH='' cmake -S app -B "$build/app-runner" -G Ninja -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0 \
    "-DCMAKE_PREFIX_PATH=$prefix" '-DCMAKE_IGNORE_PREFIX_PATH=/opt/homebrew;/usr/local' > /dev/null
nice ninja -C "$build/app-runner" > /dev/null
if nm -m "$build"/app-runner/runner{,64} | grep 'from libgame' | grep -v ' weak '; then echo "a runner needs these from a game's code before it can say that the two do not fit" >&2; exit 1; fi
cp "$build/app-runner/runner" "$build/app-runner/runner64" "$parts/" # for 32-bit and for 64-bit programs
cp -L "$prefix/lib/libSDL3.0.dylib" "$prefix/lib/libfluidsynth.3.dylib" "$parts/libraries/"
# Unity's Mono runtime for each Unity year Homeport knows (kit/third_party/mono/NOTES.md).
for year in 2020.3 2021.3 2022.3 6000.0; do
    src=kit/third_party/mono/out/$year/libmonoboehm-2.0.1.dylib
    if [[ ! -f $src ]]; then
        echo "missing $src: run kit/third_party/mono/fetch.sh and build.sh first" >&2
        exit 1
    fi
    mkdir -p "$parts/mono/$year"
    cp "$src" "$parts/mono/$year/libmonoboehm-2.0.1.dylib"
done
# Direct3D 8 to 11 for converted games: DXVK on MoltenVK (10 is in the library of 11), built by kit/third_party/dxvk/build.sh.
for lib in libdxvk_d3d8.dylib libdxvk_d3d9.dylib libdxvk_dxgi.dylib libdxvk_d3d11.dylib libMoltenVK.dylib; do
    src=kit/third_party/dxvk/out/$lib
    if [[ ! -f $src ]]; then
        echo "missing $src: run kit/third_party/dxvk/fetch.sh and build.sh first" >&2
        exit 1
    fi
    cp "$src" "$parts/libraries/"
done
# Direct3D 3 to 7: D7VK, which uses the same libraries.
if [[ ! -f kit/third_party/d7vk/out/libdxvk_ddraw.dylib ]]; then
    echo "missing libdxvk_ddraw.dylib: run kit/third_party/d7vk/fetch.sh and build.sh first" >&2
    exit 1
fi
cp kit/third_party/d7vk/out/libdxvk_ddraw.dylib "$parts/libraries/"
# Direct3D 12 is the kit's own, in the runner; this library turns its shaders into Vulkan's.
if [[ ! -f kit/third_party/d3d12/out/libdxil-spirv.dylib ]]; then
    echo "missing libdxil-spirv.dylib: run kit/third_party/d3d12/fetch.sh and build.sh first" >&2
    exit 1
fi
cp kit/third_party/d3d12/out/libdxil-spirv.dylib "$parts/libraries/"
# The C++ library that a converted program gets in place of Microsoft's. The converter takes it along.
for library in 32/msvcp140.dll 64/msvcp140.dll 32/msvcp71.dll 32/msvcp90.dll 32/mfc71.dll 32/vcomp90.dll; do # the last four are for 32-bit programs alone
    if [[ ! -f kit/third_party/cpp/out/$library ]]; then
        echo "missing $library: run kit/third_party/cpp/fetch.sh and build.sh first" >&2
        exit 1
    fi
    mkdir -p "$parts/convert/own/${library%/*}"
    cp "kit/third_party/cpp/out/$library" "$parts/convert/own/$library"
done
mkdir -p "$parts/rr95data" && cp -R kit/assets/FONTS "$parts/rr95data/"
swiftc -O -target arm64-apple-macos13 -o "$parts/icon" app/icon.swift

cp app/{make_game,recipe_files,build_code,check_game,confined,peel,peel_formats,peel_patch,runtimes,found_modules,more_programs,nearby_programs,own_games,player_files,reasons,convert_alone,unity,unity_build,trial,room,other_machines,terms,rpg_maker}.py "$parts/"
cp app/replacing.py "$parts/"
cp -R app/games "$parts/games"
mkdir -p "$parts/convert/unity"
cp convert/{convert,convert64,survey}.py convert/translate/{borland,bridge_lists,left_out,limits,movable,registers32,named,microsoft,own_libraries,code_page,packed,setjmp,upx,x86_to_c,sse_to_c,packed_to_c,x87_to_c,x87_cache,flags,newer_to_c}.py convert/runtime/guest.h convert/shared/{guest_files.h,newer_instructions.inc} "$parts/convert/"
cp convert/unity/*.py "$parts/convert/unity/"
# For 64-bit programs. The generated C includes these headers.
cp convert/translate/{program64,unwind64,x64_to_c,avx_to_c,vectors_to_c}.py convert/runtime64/{guest64,flow64,runtime64}.h "$parts/convert/"
"$venv" - "$parts/convert/calls.json" <<'PY'
import json, sys
sys.path.insert(0, 'convert')
import survey
json.dump({'bridge': sorted(survey.bridge_calls()), 'bridge64': sorted(survey.bridge_calls_64()), 'kit': sorted(survey.kit_calls()),
           'refused': sorted(survey.refused_calls(False)), 'refused64': sorted(survey.refused_calls(True))}, open(sys.argv[1], 'w'))
PY
packages=$("$venv" -c 'import capstone, os; print(os.path.dirname(os.path.dirname(capstone.__file__)))')
cp -R "$packages/capstone" "$packages/pefile.py" "$packages/ordlookup" "$packages/dnfile" "$parts/packages/"

cp -L "$python/bin/python3.10" "$parts/python/bin/python3"
rsync -a --exclude=__pycache__ --exclude=test --exclude=idlelib --exclude=tkinter --exclude=turtledemo --exclude=ensurepip --exclude=lib2to3 \
    --exclude=site-packages --exclude='config-*' --exclude='*tkinter*' --exclude=pydoc_data --exclude=distutils "$python/lib/python3.10" "$parts/python/lib/"
# uv writes there where this Mac keeps Python. Nothing reads it, and it is nobody else's business.
sed -i '' "s|$python|/python|g; s|$HOME|~|g" "$parts"/python/lib/python3.10/_sysconfigdata_*.py

if [[ -x kit/third_party/llvm/out/bin/clang ]]; then # programs that need no library, for older versions of macOS too
    cp kit/third_party/llvm/out/bin/* "$parts/compiler/bin/"
    cp kit/third_party/llvm/out/include/* "$parts/compiler/clang/include/"
    rmdir "$parts/compiler/lib"
else
    cp -L $brew/llvm@22/bin/clang $brew/lld@22/bin/ld64.lld "$parts/compiler/bin/"
    cp -L $brew/llvm@22/lib/{libLLVM,libclang-cpp}.dylib $brew/lld@22/lib/liblld*.dylib $brew/zstd/lib/libzstd.1.dylib "$parts/compiler/lib/"
    # Only the compiler's own headers that the generated C uses: no Mac or C library headers.
    cp $brew/llvm@22/lib/clang/22/include/{stdbool,stddef,stdint}.h $brew/llvm@22/lib/clang/22/include/__stddef_*.h "$parts/compiler/clang/include/"
fi
app/tools.sh "$parts"
chmod -R u+w "$parts"
for file in "$parts"/compiler/bin/* "$parts"/compiler/lib/*; do
    if [[ ! -f $file ]]; then continue; fi
    otool -L "$file" | tail -n +2 | awk '$1 ~ "^(/opt/homebrew|@rpath)" {print $1}' | sort -u | while read -r needs; do
        install_name_tool -change "$needs" "@loader_path/../lib/$(basename "$needs")" "$file" 2> /dev/null
    done
    if [[ $file == *.dylib ]]; then install_name_tool -id "@loader_path/$(basename "$file")" "$file" 2> /dev/null; fi
    codesign --force --sign - "$file" 2> /dev/null
done

# Nothing may point back to this Mac's own tools.
find "$parts" -type f \( -perm +111 -o -name '*.dylib' -o -name '*.so' \) | while read -r file; do
    if otool -L "$file" 2> /dev/null | tail -n +2 | grep -E '/opt/homebrew|/usr/local|/Users/'; then echo "$file needs the line above" >&2; exit 1; fi
done
# The texts that must go with all this. The build ends here when one is missing.
"$venv" -B app/licences.py "$parts" "$build" "$packages" "$python"
# What an app is made with. make_game.py writes it into each, and Homeport tells by it which ones were made with older parts.
echo "$(date +%F) $(cd "$parts" && find runner runner64 libraries convert -type f | LC_ALL=C sort | tr '\n' '\0' | xargs -0 shasum -a 256 | shasum -a 256 | cut -c1-16)" > "$parts/version"
du -sh "$parts"
