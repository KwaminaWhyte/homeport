#!/bin/sh
# Asks an x86 processor, or Rosetta on an Apple Silicon Mac, for the answers simd.cpp expects. Needed only when its list changes.
# simd_answers.sh show: prints every single answer instead.
set -e
cd "$(dirname "$0")"
work=$(mktemp -d)
clang++ -target x86_64-apple-macos11 -std=c++20 -O1 -mssse3 -DRECORD simd.cpp -o "$work/simd"
if [ "$1" = show ]; then "$work/simd" show; else "$work/simd" > "$work/answers" && cp "$work/answers" simd_answers.h; fi
