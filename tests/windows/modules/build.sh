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
for def in "$up"/imports/*.def "$here"/*.def; do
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
dll modules_held modules_held.cpp modules_held.def "$out/modules_held.dll"
dll modules_holds modules_holds.cpp modules_holds.def "$out/modules_holds.dll"
dll modules_fail modules_fail.cpp modules_fail.def "$out/modules_fail.dll"
dll modules_quiet modules_quiet.cpp modules_quiet.def "$out/modules_quiet.dll"
dll modules_lost modules_lost.cpp modules_lost.def "$out/modules_lost.dll"
dll modules_asks modules_asks.cpp modules_asks.def "$out/modules_asks.dll"
"$llvm/llvm-rc" /nologo /no-preprocess "/FO$work/modules_texts.res" modules_texts.rc
"$lld/lld-link" /nologo /machine:x86 /dll /noentry /nodefaultlib "/out:$out/modules_texts.dll" "$work/modules_texts.res"
cp "$out/modules_texts.dll" "$out/modules_unknown.dll" # the converter is not told of this one,
printf x >> "$out/modules_unknown.dll" # and it is not the same file: that one the kit would know by its contents
