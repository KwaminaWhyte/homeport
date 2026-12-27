#!/bin/sh
# build.sh out.exe folder source.cpp...: builds a 32-bit Windows test program with Homebrew's llvm and lld, and no Microsoft files.
set -e
out=$1 made=$2; shift 2 # made: a folder with generated headers
here=$(cd "$(dirname "$0")" && pwd)
llvm=$(brew --prefix llvm@22 2>/dev/null || brew --prefix llvm)/bin
lld=$(brew --prefix lld@22 2>/dev/null || brew --prefix lld)/bin
[ -x "$llvm/clang-cl" ] && [ -x "$lld/lld-link" ] || exit 3 # not installed
work=$(mktemp -d)
objects=
for source in "$@"; do
    object=$work/$(basename "$source").obj
    "$llvm/clang-cl" --target=i686-pc-windows-msvc -c /O2 /EHsc -mssse3 /GS- /W3 -Wno-invalid-noreturn -Wno-unused-value -Wno-unused-function "/I$made" "/Fo$object" "$source"
    objects="$objects $object"
done
# An import library for each .def file here: lines are name@bytes of arguments.
for def in "$here"/*.def; do
    lib=$work/$(basename "$def" .def).lib
    "$llvm/llvm-dlltool" -m i386 -k -d "$def" -l "$lib"
    objects="$objects $lib"
done
"$lld/lld-link" /nologo /machine:x86 /subsystem:windows /entry:start /nodefaultlib /safeseh:no "/out:$out" $objects
