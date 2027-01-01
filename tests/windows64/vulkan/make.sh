#!/usr/bin/env bash
# Writes ../vulkan_shaders.h from the shaders here. Needs glslang (brew install glslang); the result is kept in the repository.
set -euo pipefail
cd "$(dirname "$0")"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
{
    echo "/* Made by vulkan/make.sh from the shaders there. */"
    for file in triangle.vert triangle.frag; do
        glslang -V --target-env vulkan1.0 -Os -g0 "$file" -o "$work/made.spv" >&2
        echo "static const unsigned ${file/./_}[] = {"
        od -An -v -tx4 "$work/made.spv" | awk '{ line = "   "; for (i = 1; i <= NF; ++i) line = line " 0x" $i ","; print line }'
        echo "};"
    done
} > ../vulkan_shaders.h
