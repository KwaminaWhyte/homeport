#!/usr/bin/env bash
# Builds clang and Mac's linker of lld from source, for Homeport to carry: out/. Run fetch.sh first. Needs Xcode, cmake and ninja,
# and most of an hour. What is in out/ can be copied to another Mac. JOBS=<n> compiles that many files at once.
set -euo pipefail
cd "$(dirname "$0")"
here=$PWD
# Only what Homeport uses: C for Macs with Apple silicon, in two programs that need no library but the system's.
cmake -S upstream/llvm -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 \
    "-DCMAKE_OSX_DEPLOYMENT_TARGET=${MACOSX_DEPLOYMENT_TARGET:-13.0}" '-DCMAKE_IGNORE_PREFIX_PATH=/opt/homebrew;/usr/local' \
    '-DLLVM_ENABLE_PROJECTS=clang;lld' -DLLVM_TARGETS_TO_BUILD=AArch64 -DLLVM_DEFAULT_TARGET_TRIPLE=arm64-apple-darwin22.0.0 \
    -DLLVM_PARALLEL_LINK_JOBS=1 -DLLVM_ENABLE_ZSTD=OFF -DLLVM_ENABLE_LIBXML2=OFF -DLLVM_ENABLE_LIBEDIT=OFF -DLLVM_ENABLE_Z3_SOLVER=OFF \
    -DLLVM_ENABLE_PLUGINS=OFF -DLLVM_INCLUDE_TESTS=OFF -DLLVM_INCLUDE_BENCHMARKS=OFF -DLLVM_INCLUDE_EXAMPLES=OFF -DLLVM_INCLUDE_DOCS=OFF \
    -DCLANG_INCLUDE_TESTS=OFF -DCLANG_ENABLE_STATIC_ANALYZER=OFF -DCLANG_PLUGIN_SUPPORT=OFF \
    "-DCMAKE_C_FLAGS=-ffile-prefix-map=$here/=" "-DCMAKE_CXX_FLAGS=-ffile-prefix-map=$here/="
nice ninja -C build ${JOBS:+-j "$JOBS"} clang lld
rm -rf out
mkdir -p out/bin out/include
cp -L build/bin/clang out/bin/clang
cp -L build/bin/lld out/bin/ld64.lld # it is Mac's linker by this name
strip -x out/bin/*
for file in out/bin/*; do
    codesign -f -s - "$file"
    if otool -L "$file" | tail -n +2 | awk '{print $1}' | grep -vE '^/(usr/lib|System)/'; then echo "$file needs the library above" >&2; exit 1; fi
done
# The headers of the compiler itself that the generated C uses: no Mac or C library headers.
cp upstream/clang/lib/Headers/{stdbool,stddef,stdint}.h upstream/clang/lib/Headers/__stddef_*.h out/include/
mkdir out/licences
cp upstream/llvm/LICENSE.TXT upstream/llvm/include/llvm/Support/{ConvertUTF,xxhash}.h out/licences/
du -sh out
