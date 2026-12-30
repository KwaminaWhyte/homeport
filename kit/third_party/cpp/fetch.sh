#!/usr/bin/env bash
# Fetches Microsoft's STL (Apache 2.0 with LLVM exception) at a fixed commit and applies our patches. See NOTES.md.
# Nothing fetched here is ever committed. Its submodules (Boost, benchmarks, tests) are not needed.
set -euo pipefail
cd "$(dirname "$0")"
commit=7581ffdf333eb8d85f5daf254687a0cc332f9336

rm -rf upstream
git init -q upstream
git -C upstream fetch -q --depth 1 https://github.com/microsoft/STL "$commit"
git -C upstream -c advice.detachedHead=false checkout -q FETCH_HEAD
# The number stands for every byte of the source. LICENSE.txt and NOTICE.txt go with the library.
[ "$(git -C upstream rev-parse HEAD)" = "$commit" ] && git -C upstream diff --quiet HEAD && [ -s upstream/LICENSE.txt ] && [ -s upstream/NOTICE.txt ] ||
    { echo "what came is not $commit of Microsoft's STL" >&2; exit 1; }
for patch in patches/*.patch; do
    git -C upstream apply --whitespace=nowarn "../$patch"
    echo "applied $patch"
done
