#!/usr/bin/env bash
# Fetches the source of LLVM, with clang and lld, as LLVM released it (167 MB). See NOTES.md. Nothing fetched here is ever committed.
set -euo pipefail
cd "$(dirname "$0")"
version=22.1.8 sum=922f1817a0df7b1489272d18134ee0087a8b068828f87ac63b9861b1a9965888
rm -rf upstream upstream.part
mkdir upstream.part
curl -fL --retry 3 -o upstream.part/source.tar.xz "https://github.com/llvm/llvm-project/releases/download/llvmorg-$version/llvm-project-$version.src.tar.xz"
echo "$sum  upstream.part/source.tar.xz" | shasum -a 256 -c -
mkdir upstream.part/source
tar xf upstream.part/source.tar.xz -C upstream.part/source --strip-components 1
mv upstream.part/source upstream
rm -r upstream.part
echo "fetched LLVM $version"
