# The C++ library

`msvcp140.dll` holds the compiled part of C++'s own library for every program made with Visual Studio 2015 to 2022: `std::cout` and the other streams, locales, threads, kept exceptions. Games bring Microsoft's build of it, whose terms do not allow to take it apart, so Homeport does not convert that one. This folder builds our own from the source that Microsoft publishes, and the converter takes it along with the game, as it does with any DLL.

`fetch.sh` takes the commit by its number and checks what came. `build.sh` gives `out/32/msvcp140.dll`, `out/64/msvcp140.dll` and the two licence texts. `app/parts.sh` packs all four into Homeport, so a player's Mac needs neither the source nor a download.

| Part | Version | Licence |
| --- | --- | --- |
| Microsoft's STL, `stl/src` and `stl/inc` | commit 7581ffdf | Apache 2.0 with LLVM exception |

The binary form is that of the source: names, class layouts, and tables of virtual functions are what the games were built against. clang and lld make the DLLs.

## What is ours
- `headers/`: the headers of the C library, of the compiler's run-time library and the few Windows declarations that the source includes. They are not in Microsoft's repository. These are written from the C and C++ standards and from Microsoft's documentation, with only what the source uses. Nothing here comes from Visual Studio, a Windows SDK or mingw-w64. `ehdata.h` describes what a compiler writes for a thrown exception, as LLVM's `MicrosoftCXXABI.cpp` writes it.
- `src/start.cpp`: starting and ending of the DLL, `new` and `delete`, 64-bit division in 32-bit code. `src/stack.cpp`: the stack probe.
- `imports/`: what the library asks of kernel32, ucrtbase and vcruntime140. The kit's bridges answer all of it.

## Patches
- `0001-streams-in-order`: each of `cout`, `cin`, `cerr` and `clog` is set up by an object that stands after it in its file. clang writes the start-up entry of an exported object into a section of its own, which the linker puts behind the rest of the file, so that the setting up came first and read an object that did not exist yet. The later objects now have a later section.
- `0002-specialised-as-the-standard-wants`: clang asks for `template <>` where one member of a template is defined for one type.

## Limits
- The old `<experimental/filesystem>` and the Concurrency Runtime (`std::async`, parallel algorithms) are left out, and so are the libraries beside this one: `msvcp140_1`, `msvcp140_2`, `msvcp140_atomic_wait`, `msvcp140_codecvt_ids`.
- Languages: the kit's C library has the locale "C" and, for a program of another code page than 1252, that program's own. `std::locale("")` and `std::locale("C")` always work. `std::locale("German")` or `std::locale("en_US.UTF-8")` throw "bad locale name", as on a Windows without that language, though Windows 10 has both. A game that does not catch it ends there. Dates, numbers and money are written as in "C".
- Its name is the one that programs ask for. `src/version.rc` gives it a version record that names Homeport as its maker and says that it is not Microsoft's build.
