#!/usr/bin/env bash
# Writes shaders.h from shaders.hlsl. Needs Microsoft's DirectXShaderCompiler (dxc), which builds on a Mac; the result is
# kept in the repository, so that only a change to the shaders needs it. Usage: make_shaders.sh <path of dxc>
set -euo pipefail
cd "$(dirname "$0")"
dxc="$1"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
{
    echo "/* Made by make_shaders.sh from shaders.hlsl. */"
    for name in vs_coloured ps_coloured vs_textured ps_textured vs_numbered cs_sums cs_all; do
        "$dxc" -nologo -T "${name%%_*}_6_0" -E "$name" -Qstrip_debug -Qstrip_reflect -Fo "$work/$name" shaders.hlsl >&2
        echo "static const unsigned char $name[] = {"
        xxd -i -c 20 < "$work/$name"
        echo "};"
    done
} > shaders.h
