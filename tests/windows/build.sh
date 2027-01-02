#!/bin/sh
# build.sh out.exe folder [/dll:<name it exports>] [/large: may use 4 GB] source.cpp...: builds a 32-bit Windows test program with Homebrew's llvm and lld, and no Microsoft files.
# /Ob1: the parts of a test stay functions of their own. All in one, the memory checks need 13 minutes to compile it.
set -e
out=$1 made=$2; shift 2 # made: a folder with generated headers
here=$(cd "$(dirname "$0")" && pwd)
llvm=$(brew --prefix llvm@22 2>/dev/null || brew --prefix llvm)/bin
lld=$(brew --prefix lld@22 2>/dev/null || brew --prefix lld)/bin
[ -x "$llvm/clang-cl" ] && [ -x "$lld/lld-link" ] || exit 3 # not installed
work=$(mktemp -d) handlers=/EHsc
objects= options=/entry:start large=
for source in "$@"; do
    case $source in
    /EHa) handlers=/EHa; continue ;; # a fault may be turned into a C++ exception
    /large) large=/largeaddressaware; continue ;;
    *.res) objects="$objects $source"; continue ;;
    /dll:*) options="/dll /entry:DllMain /export:${source#/dll:}"; continue ;;
    esac
    object=$work/$(basename "$source").obj
    "$llvm/clang-cl" --target=i686-pc-windows-msvc -c /O2 /Ob1 $handlers -mssse3 /GS- /W3 -Wno-invalid-noreturn -Wno-unused-value -Wno-unused-function "/I$made" "/Fo$object" -- "$source"
    objects="$objects $object"
done
# An import library for each .def file in imports/: lines are name@bytes of arguments.
for def in "$here"/imports/*.def; do
    lib=$work/$(basename "$def" .def).lib
    "$llvm/llvm-dlltool" -m i386 -k -d "$def" -l "$lib"
    objects="$objects $lib"
done
"$lld/lld-link" /nologo /machine:x86 /subsystem:windows $options $large /nodefaultlib /safeseh:no "/out:$out" $objects
