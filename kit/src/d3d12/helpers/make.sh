#!/usr/bin/env bash
# Writes ../d3d12_helper_shaders.h from the .comp files here. Needs glslang (brew install glslang); the result is kept in the
# repository, so that only a change to these shaders needs it.
set -euo pipefail
cd "$(dirname "$0")"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
{
    echo "/* Made by helpers/make.sh from the shaders there. */"
    for file in *.comp; do
        name="${file%.comp}"
        glslang -V --target-env vulkan1.2 -Os -g0 "$file" -o "$work/$name.spv" >&2
        echo "static const uint32_t helper_$name[] = {"
        od -An -v -tx4 "$work/$name.spv" | awk '{ line = "   "; for (i = 1; i <= NF; ++i) line = line " 0x" $i ","; print line }'
        echo "};"
    done
} > ../d3d12_helper_shaders.h
