#!/bin/sh
# build.sh out.exe folder [option]... source.cpp...: builds a 64-bit Windows test program with Homebrew's llvm and lld, and no
# Microsoft files. Options for the linker begin with a slash. A .def file among the sources names what a DLL exports.
# /Ob1: the parts of a test stay functions of their own. All in one, the memory checks need 13 minutes to compile it.
set -e
out=$1 made=$2; shift 2 # made: a folder with generated headers
here=$(cd "$(dirname "$0")" && pwd)
llvm=$(brew --prefix llvm@22 2>/dev/null || brew --prefix llvm)/bin
lld=$(brew --prefix lld@22 2>/dev/null || brew --prefix lld)/bin
[ -x "$llvm/clang-cl" ] && [ -x "$lld/lld-link" ] || exit 3 # not installed
work=$(mktemp -d) handlers=/EHsc
trap 'rm -rf "$work"' EXIT
objects= options="/subsystem:windows /entry:start"
for source in "$@"; do
    case $source in
    /EHa) handlers=/EHa; continue ;; # a fault may be turned into a C++ exception
    /dll:yes) options="$options /dll"; continue ;;
    /fixed) options="$options /fixed"; continue ;;
    /[a-z]*:*) options="$options $source"; continue ;;
    *.lib|*.res) objects="$objects $source"; continue ;;
    *.def) options="$options /def:$source"; continue ;;
    *.rc) # a DLL of nothing but resources
        "$llvm/llvm-rc" /nologo /no-preprocess "/FO$work/texts.res" "$source"
        objects="$objects $work/texts.res" options="/dll /noentry"; continue ;;
    esac
    object=$work/$(basename "$source").obj
    "$llvm/clang-cl" --target=x86_64-pc-windows-msvc -c ${OPTIMIZE:-/O2} /Ob1 $handlers /GS- /W3 -Wno-invalid-noreturn -Wno-unused-value -Wno-unused-function -Wno-builtin-requires-header \
        "/I$made" "/I$here" "/Fo$object" -- "$source"
    objects="$objects $object"
done
# An import library for each .def file in imports/, and for the 32-bit tests' ones, whose names lose their @bytes.
mkdir "$work/old"
for def in "$here"/imports/*.def "$here"/../windows/imports/*.def; do
    name=$(basename "$def" .def)
    [ "$name" = msvcrt ] && [ "${def#"$here"/imports}" = "$def" ] && continue
    lib=$work/$name.lib plain=$work/$name.def
    [ -e "$lib" ] && lib=$work/old/$name.lib plain=$work/old/$name.def
    sed 's/@[0-9][0-9]*\( @[0-9]* NONAME\)\{0,1\}$/\1/' "$def" > "$plain"
    "$llvm/llvm-dlltool" -m i386:x86-64 -d "$plain" -l "$lib"
    objects="$objects $lib"
done
"$lld/lld-link" /nologo /machine:x64 $options /nodefaultlib "/out:$out" $objects
