#!/usr/bin/env bash
# build.sh 32|64 out.exe source.cpp: a Windows program that uses our msvcp140.dll (kit/third_party/cpp), as one of Visual Studio would.
# What a program holds of the library in itself is compiled along, from the library's source.
set -euo pipefail
size=$1 out=$2 source=$3
here=$(cd "$(dirname "$0")" && pwd)
cpp=$here/../../kit/third_party/cpp
llvm=$(brew --prefix llvm@22 2> /dev/null)/bin lld=$(brew --prefix lld@22 2> /dev/null)/bin
[ -x "$llvm/clang-cl" ] && [ -x "$lld/lld-link" ] && [ -f "$cpp/build/$size/msvcp140.lib" ] && [ -d "$cpp/upstream/stl/src" ] || exit 3 # not installed, or not built here
case $size in
32) target=i686 machine=x86 more=/safeseh:no ;;
64) target=x86_64 machine=x64 more=/nologo ;;
esac
work=$(mktemp -d)
if [[ $source = old* ]]; then # a program of 2003, with msvcp71.dll. Ob0: what the library has is called, and not taken into the program
    [ -f "$cpp/build/old/msvcp71.lib" ] || exit 3
    "$llvm/clang-cl" --target=$target-pc-windows-msvc -fms-compatibility-version=19.52 -c /std:c++20 /O1 /Ob0 /EHsc /GS- /Zc:threadSafeInit- /X /Zl "/Fo$work/program.obj" -- "$source"
    "$llvm/clang-cl" --target=$target-pc-windows-msvc -fms-compatibility-version=19.52 -c /std:c++20 /O1 /EHsc /GS- /X /Zl "/Fo$work/start.obj" -- "$cpp/old/start.cpp"
    "$lld/lld-link" "/machine:$machine" /entry:start /subsystem:console /nodefaultlib "$more" "/out:$out" "$work"/*.obj "$cpp"/build/old/{msvcp71,msvcr71,kernel32,vcruntime140}.lib
    exit
fi
for file in "$source" "$cpp"/src/{start,stack}.cpp "$cpp"/upstream/stl/src/{locale0_implib,regex,sharedmutex,syserror_import_lib,xonce2}.cpp; do
    # The library's faster searches ask the processor what it is, and are not what is tried here.
    "$llvm/clang-cl" --target=$target-pc-windows-msvc -fms-compatibility-version=19.52 -c /std:c++20 /O2 /EHsc /GS- /Zc:threadSafeInit- /X /MD /Zp8 /Zl /DKIT_PROGRAM \
        /D_USE_STD_VECTOR_ALGORITHMS=0 "/I$cpp/headers" "/I$cpp/upstream/stl/inc" "/I$cpp/upstream/stl/src" -Wno-everything "/Fo$work/$(basename "$file" .cpp).obj" -- "$file"
done
"$lld/lld-link" "/machine:$machine" /entry:start /subsystem:console /nodefaultlib "$more" "/out:$out" "$work"/*.obj "$cpp/build/$size"/{msvcp140,kernel32,ucrtbase,vcruntime140}.lib
