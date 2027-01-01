#!/usr/bin/env bash
# Builds our msvcp140.dll in out/32 and out/64, and msvcp71.dll, msvcp90.dll and vcomp90.dll in out/32, for the converter to take along with a program. Run fetch.sh first.
# Needs Homebrew's llvm@22 and lld@22: the sources ask for at least that clang. No headers or libraries of Microsoft's compiler are used.
set -euo pipefail
cd "$(dirname "$0")"
llvm="$(brew --prefix llvm@22)/bin"
lld="$(brew --prefix lld@22)/bin"

# The library's own files, as stl/CMakeLists.txt lists them for msvcp140.dll, but for the old experimental filesystem and the Concurrency
# Runtime. The files of its other libraries (format, filesystem, regex and so on) lie in the programs themselves.
files=(StlCompareStringA StlCompareStringW StlLCMapStringA StlLCMapStringW _tolower _toupper atomic cerr cin clog cond cout cthread dllmain
    excptptr fiopen future instances iomanip ios iosptrs iostream locale locale0 multprec mutex raisehan stdhndlr stdthrow syserror thread0
    uncaught_exception uncaught_exceptions ushcerr ushcin ushclog ushcout ushiostr wcerr wcin wclog wcout winapinls wiostrea wlocale xalloc xcosh
    xdateord xdtest xexp xgetwctype xlgamma xlocale xlock xmbtowc xmtx xnotify xonce xrngabort xrngdev xsinh xstod xstof xstol xstoll xstoul
    xstoull xstrcoll xstrxfrm xthrow xtime xtowlower xtowupper xvalues xwcscoll xwcsxfrm xwctomb xwstod xwstof)

for size in 32 64; do
    case $size in
    32) target=i686 machine=x86 kind=i386 more=(/safeseh:no) ;;
    64) target=x86_64 machine=x64 kind=i386:x86-64 more=(/nologo) ;;
    esac
    made=build/$size
    mkdir -p "$made" "out/$size"
    sources=("${files[@]/#/upstream/stl/src/}")
    # CRTDLL2: it is the DLL, whose names are exported. Zp8 and the version are what programs were built with. Zl: no libraries by themselves.
    printf '%s\n' "${sources[@]/%/.cpp}" src/start.cpp src/stack.cpp | xargs -P "${HOMEPORT_JOBS:-3}" -I{} sh -c '"$0" "$@" "/Fo'"$made"'/$(basename "{}" .cpp).obj" -- "{}"' \
        "$llvm/clang-cl" --target=$target-pc-windows-msvc -fms-compatibility-version=19.52 -c /std:c++latest /O2 /EHsc /GS- /Zc:threadSafeInit- /X /MD /Zp8 /Zl \
        /DCRTDLL2 /D_CRTBLD /D_HAS_OLD_IOSTREAMS_MEMBERS=1 /Iheaders /Iupstream/stl/inc /Iupstream/stl/src -Wno-everything
    libraries=()
    for def in imports/*.def; do
        library=$(basename "$def" .def)
        # The number after the @ is the bytes of a 32-bit call's arguments. 64-bit names have none.
        if [ $size = 64 ]; then sed 's/@[0-9]*$//' "$def" > "$made/$library.def"; else cp "$def" "$made/$library.def"; fi
        "$llvm/llvm-dlltool" -m $kind $([ $size = 32 ] && echo -k) -d "$made/$library.def" -l "$made/$library.lib"
        libraries+=("$made/$library.lib")
    done
    "$llvm/llvm-rc" /no-preprocess /FO "$made/version.res" -- src/version.rc
    objects=("${files[@]/#/$made/}")
    "$lld/lld-link" /nologo "/machine:$machine" /dll /entry:start_dll /nodefaultlib /opt:ref /opt:noicf /Brepro "${more[@]}" "/out:out/$size/msvcp140.dll" "/implib:$made/msvcp140.lib" \
        "${objects[@]/%/.obj}" "$made/start.obj" "$made/stack.obj" "$made/version.res" "${libraries[@]}"
done

# Older versions, for 32-bit programs, written here. msvcp71.dll is Visual C++ 2003's and msvcp90.dll Visual C++ 2008's. Each asks for its own C library.
made=build/old
mkdir -p "$made"
for file in msvcp71 msvcp90 mfc71 mfc71_window start; do
    "$llvm/clang-cl" --target=i686-pc-windows-msvc -fms-compatibility-version=19.52 -c /std:c++20 /O2 /EHsc /GS- /Zc:threadSafeInit- /X /Zl "/Fo$made/$file.obj" -- old/$file.cpp
done
for def in old/{msvcr71,msvcr90,kernel32,user32,advapi32}.def imports/vcruntime140.def; do "$llvm/llvm-dlltool" -m i386 -k -d $def -l "$made/$(basename $def .def).lib"; done
"$llvm/llvm-rc" /no-preprocess /FO "$made/msvcp71.res" -- old/version.rc
"$llvm/llvm-rc" /no-preprocess /FO "$made/msvcp90.res" -- old/msvcp90.rc
for year in 71 90; do
    "$lld/lld-link" /nologo /machine:x86 /dll /entry:start_dll /nodefaultlib /opt:ref /opt:noicf /Brepro /safeseh:no /out:out/32/msvcp$year.dll "/implib:$made/msvcp$year.lib" \
        "$made"/{msvcp$year,start}.obj "$made/msvcp$year.res" "$made"/{msvcr$year,kernel32,vcruntime140}.lib
done
# MFC of Visual C++ 2003. Programs ask for its functions by number, so the numbers come from a list.
"$llvm/llvm-rc" /no-preprocess /FO "$made/mfc71.res" -- old/mfc71.rc
"$lld/lld-link" /nologo /machine:x86 /dll /entry:start_dll /nodefaultlib /opt:ref /opt:noicf /Brepro /safeseh:no /def:old/mfc71.def /out:out/32/mfc71.dll "/implib:$made/mfc71.lib" \
    "$made"/{mfc71,mfc71_window,start}.obj "$made/mfc71.res" "$made"/{msvcr71,kernel32,user32,advapi32,vcruntime140}.lib
# OpenMP of Visual C++ 2008. It asks for kernel32 alone.
"$llvm/clang-cl" --target=i686-pc-windows-msvc -fms-compatibility-version=19.52 -c /std:c++20 /O2 /GS- /X /Zl -fno-builtin "/Fo$made/vcomp90.obj" -- old/vcomp90.cpp
"$llvm/llvm-rc" /no-preprocess /FO "$made/vcomp90.res" -- old/vcomp90.rc
"$lld/lld-link" /nologo /machine:x86 /dll /entry:start_dll /nodefaultlib /opt:ref /opt:noicf /Brepro /safeseh:no /out:out/32/vcomp90.dll "/implib:$made/vcomp90.lib" \
    "$made"/vcomp90.{obj,res} "$made/kernel32.lib"
cp upstream/LICENSE.txt upstream/NOTICE.txt out/   # both go with the library wherever it goes: app/licences.py
ls -l out/32 out/64
