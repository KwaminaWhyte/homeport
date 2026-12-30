#!/usr/bin/env bash
# unpackers.sh <build folder> [folder with boost.tar.xz, unar.tar.gz, detector.tar.gz and unshield.tar.gz already downloaded]
# unar, lsar and unshield from source, and the parts of Boost that innoextract needs: for older versions of macOS than this Mac's
# Homebrew builds for, and in programs that need no library but the system's.
# Builds them again when this script is not the one that built what is there: prefix/.built holds the checksum of that one.
set -euo pipefail
mkdir -p "$1"
cache=$(cd "$1" && pwd) prefix=$(cd "$1" && pwd)/prefix have=${2:-} for=13.0
stamp=$(shasum -a 256 < "$0" | cut -d' ' -f1)
if [[ -f $prefix/.built && $(cat "$prefix/.built") == "$stamp" ]]; then exit 0; fi

fetch() { # <file> <checksum> <address> <folder>
    local file=$cache/$1
    if [[ ! -f $file && -n $have && -f $have/$1 ]]; then cp "$have/$1" "$file"; fi
    "$(dirname "$0")/fetch_source.sh" "$file" "$2" "$3"
    rm -rf "${cache:?}/$4"
    mkdir "$cache/$4"
    tar xf "$file" -C "$cache/$4" --strip-components 1
}
fetch boost.tar.xz ea7b982002cc9dfbe59b0b217b206f470dc75f3de0bb2973d844118934d82411 \
    https://github.com/boostorg/boost/releases/download/boost-1.92.0/boost-1.92.0-b2-nodocs.tar.xz boost
fetch unar.tar.gz 652953d7988b3c33f4f52b61c357afd1a7c2fc170e5e6e2219f4432b0c4cd39f \
    https://github.com/MacPaw/XADMaster/archive/refs/tags/v1.10.8.tar.gz XADMaster
fetch detector.tar.gz 8e8532111d0163628eb828a60d67b53133afad3f710b1967e69d3b8eee28a811 \
    https://github.com/MacPaw/universal-detector/archive/refs/tags/1.1.tar.gz UniversalDetector # where XADMaster looks for it
fetch unshield.tar.gz 50add1dd2a8889ff14fd56c2669e3ae3c7e51a10be64dfd086f375eae20600d2 \
    https://github.com/twogood/unshield/archive/refs/tags/1.7.0.tar.gz unshield
rm -rf "$prefix"
mkdir -p "$prefix/bin"
jobs=${HOMEPORT_JOBS:-4}

# Boost: static, and with what macOS has of zlib and bzip2. innoextract unpacks LZMA itself, with liblzma.
(cd "$cache/boost"
 ./bootstrap.sh --with-toolset=clang > /dev/null
 nice ./b2 -d0 -j "$jobs" --prefix="$prefix" --layout=system toolset=clang link=static variant=release threading=multi \
    --with-iostreams --with-filesystem --with-date_time --with-program_options \
    -sNO_LZMA=1 -sNO_ZSTD=1 "cxxflags=-std=c++17 -mmacosx-version-min=$for -ffile-prefix-map=$cache/=" install > /dev/null)

# unshield, with the MD5 it brings, so that OpenSSL is not needed.
cmake -S "$cache/unshield" -B "$cache/unshield/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_STATIC=ON -DUSE_OUR_OWN_MD5=ON -DBUILD_TESTING=OFF \
    -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=$for '-DCMAKE_IGNORE_PREFIX_PATH=/opt/homebrew;/usr/local' \
    "-DCMAKE_C_FLAGS=-ffile-prefix-map=$cache/=" -DCMAKE_EXE_LINKER_FLAGS=-liconv \
    "-DZLIB_LIBRARY=$(xcrun --show-sdk-path)/usr/lib/libz.tbd" > /dev/null # static but for what is macOS's own
nice ninja -C "$cache/unshield/build" -j "$jobs" > /dev/null
cp "$(find "$cache/unshield/build" -type f -name unshield -perm +111)" "$prefix/bin/"

# unar and lsar. Their project names a C++ library that macOS no longer has, and writes the day of the build into the programs.
(cd "$cache/XADMaster"
 sed -i '' 's/libstdc++\.6\.dylib/libc++.1.dylib/g' XADMaster.xcodeproj/project.pbxproj
 sed -i '' 's/@__DATE__/@"1.10.8"/' lsar.m unar.m
 for target in XADMaster unar lsar; do
     nice xcodebuild -quiet -jobs "$jobs" -target "$target" -project XADMaster.xcodeproj "SYMROOT=$cache/XADMaster/build" "OBJROOT=$cache/XADMaster/objects" \
         -configuration Release "MACOSX_DEPLOYMENT_TARGET=$for" ARCHS=arm64 ONLY_ACTIVE_ARCH=YES CODE_SIGN_IDENTITY=- \
         "OTHER_CFLAGS=\$(inherited) -ffile-prefix-map=$cache/=" > "$cache/unar-$target.log" 2>&1 || { tail -30 "$cache/unar-$target.log" >&2; exit 1; }
 done
 cp build/Release/unar build/Release/lsar "$prefix/bin/")
strip -x "$prefix"/bin/*
for file in "$prefix"/bin/*; do
    codesign -f -s - "$file" 2> /dev/null
    if otool -L "$file" | tail -n +2 | awk '{print $1}' | grep -vE '^/(usr/lib|System)/'; then echo "$file needs the library above" >&2; exit 1; fi
done
echo "$stamp" > "$prefix/.built"
