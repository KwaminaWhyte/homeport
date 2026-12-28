#!/bin/sh
# Builds the converted multi-module test: modules.exe beside its DLLs, a subfolder .ocx and run-time modules.
set -e
here=$(cd "$(dirname "$0")" && pwd)
up=$(dirname "$here")
out=$1
shift
cd "$here"
llvm=$(brew --prefix llvm@22 2>/dev/null || brew --prefix llvm)/bin
lld=$(brew --prefix lld@22 2>/dev/null || brew --prefix lld)/bin
[ -x "$llvm/clang-cl" ] && [ -x "$lld/lld-link" ] || exit 3
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
libs=
for def in "$up"/*.def "$here"/*.def; do
    lib=$work/$(basename "$def" .def).lib
    "$llvm/llvm-dlltool" -m i386 -k -d "$def" -l "$lib"
    libs="$libs $lib"
done
compile() {
    "$llvm/clang-cl" --target=i686-pc-windows-msvc -c /O2 /EHsc -mssse3 /GS- /W3 -Wno-invalid-noreturn -Wno-unused-value -Wno-unused-function "-I.." "-I." "/Fo$2" "$1"
}
objects=
for source in modules_main.cpp ../tiny_runtime.cpp; do
    object=$work/$(basename "$source").obj
    compile "$source" "$object"
    objects="$objects $object"
done
"$lld/lld-link" /nologo /machine:x86 /subsystem:windows /entry:start /nodefaultlib /safeseh:no "/out:$out/modules.exe" $objects $libs
dll() {
    name=$1
    source=$2
    def=$3
    output=$4
    object=$work/$name.obj
    compile "$source" "$object"
    mkdir -p "$(dirname "$output")"
    "$lld/lld-link" /nologo /machine:x86 /dll /entry:DllMain /nodefaultlib /safeseh:no "/def:$here/$def" "/out:$output" "$object" $libs
}
dll modules_a modules_a.cpp modules_a.def "$out/modules_a.dll"
dll modules_b modules_b.cpp modules_b.def "$out/modules_b.dll"
dll modules_sub modules_sub.cpp modules_sub.def "$out/plugins/modules_sub.ocx"
dll modules_dyn modules_dyn.cpp modules_dyn.def "$out/modules_dyn.dll"
dll modules_fail modules_fail.cpp modules_fail.def "$out/modules_fail.dll"
dll modules_quiet modules_quiet.cpp modules_quiet.def "$out/modules_quiet.dll"
