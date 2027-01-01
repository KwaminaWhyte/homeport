#!/usr/bin/env bash
# build.sh [year ...]
# Builds the runtime of each Unity year that fetch.sh got, as out/<year>/libmonoboehm-2.0.1.dylib. See NOTES.md for the options.
# JOBS=<number> builds with fewer processes. Needs autoconf, automake and libtool (brew install autoconf automake libtool). The libraries need none of them.
set -euo pipefail
cd "$(dirname "$0")"
export MACOSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET:-15.0}"
name=libmonoboehm-2.0.1.dylib
[ $# -gt 0 ] || set -- $(ls upstream 2>/dev/null)
[ $# -gt 0 ] || { echo "nothing was fetched: run fetch.sh first" >&2; exit 1; }

for year; do
    src=$PWD/upstream/$year out=$PWD/out/$year
    # No path of this Mac goes into the library: app/build.sh would refuse it.
    export CFLAGS="-g -O2 -ffile-prefix-map=$src=/mono"
    export CXXFLAGS=$CFLAGS
    machine=() built=$name
    # Before Unity 2021.2 the source takes a Mac with Apple Silicon for an iPhone, unless it is named as Unity does. "boehm" is an older collector
    # there, and Unity's is called bdwgc. Two kinds of conversion that the source makes were warnings for the compilers of its time.
    if [ "$year" = 2020.3 ]; then
        built=libmonobdwgc-2.0.1.dylib machine=(--build=aarch64-apple-darwinmacos20 --host=aarch64-apple-darwinmacos20 --disable-boehm)
        CFLAGS+=" -Wno-error=int-conversion -Wno-error=incompatible-function-pointer-types"
    fi
    (
        cd "$src"
        [ -x configure ] || NOCONFIGURE=1 ./autogen.sh
        # The second and third line are Unity's own options, from external/buildscripts/build.pl. Without them games crash.
        ./configure ${machine[@]+"${machine[@]}"} --prefix=/mono --with-glib=embedded --disable-nls --with-mcs-docs=no --disable-mcs-build \
            --enable-no-threads-discovery=yes --enable-ignore-dynamic-loading=yes --enable-dont-register-main-static-data=yes \
            --enable-thread-local-alloc=no --enable-unity-define=yes --with-monotouch=no \
            --disable-btls --disable-system-aot --disable-llvm --disable-parallel-mark
        make -j"${JOBS:-$(sysctl -n hw.ncpu)}"
    ) > "upstream/$year.log" 2>&1 || { tail -40 "upstream/$year.log" >&2; exit 1; }
    mkdir -p "$out"
    cp "$src/mono/mini/.libs/$built" "$out/$name"
    install_name_tool -id "@rpath/$name" "$out/$name" 2> /dev/null
    strip -S "$out/$name" 2> /dev/null
    codesign -f -s - "$out/$name" 2> /dev/null
    cp "$src/LICENSE" out/Mono-license.txt
    echo "built out/$year/$name"
done
