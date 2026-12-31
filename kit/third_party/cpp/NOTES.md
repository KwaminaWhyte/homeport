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

## msvcp71.dll
The library of Visual C++ 2003 has other class layouts than that source, and Microsoft never published its own. `old/` holds one written here, for 32-bit programs, and `build.sh` makes `out/32/msvcp71.dll` of it. It is Homeport's own work, under Homeport's licence.
- What it does comes from the C++ standard of 1998 and Microsoft's documentation. Where things lie in an object comes from the code of an open source program that reads them: Advanced Strategic Command 1.16.4 (GPL 2). Microsoft's file was not looked at.
- It has the 54 names that this game imports (`tests/cpp/old71_names.txt`), and the rest of `std::string` for `char` but for what works with iterators.
- Not there, as no program at hand shows how they are laid out: `std::wstring`, string streams, numbers into and out of streams, `seekg` and its like, locales. The converter's report names what a game asks for beyond the library.
- `msvcp80`, `msvcp90`, `msvcp100`, `msvcp110` and `msvcp120` differ again from both. No program that may be read asks for one.

## Patches
- `0001-streams-in-order`: each of `cout`, `cin`, `cerr` and `clog` is set up by an object that stands after it in its file. clang writes the start-up entry of an exported object into a section of its own, which the linker puts behind the rest of the file, so that the setting up came first and read an object that did not exist yet. The later objects now have a later section.
- `0002-specialised-as-the-standard-wants`: clang asks for `template <>` where one member of a template is defined for one type.

## Limits
- The old `<experimental/filesystem>` and the Concurrency Runtime (`std::async`, parallel algorithms) are left out, and so are the libraries beside this one: `msvcp140_1`, `msvcp140_2`, `msvcp140_atomic_wait`, `msvcp140_codecvt_ids`.
- Languages: the kit's C library has the locale "C" and, for a program of another code page than 1252, that program's own. `std::locale("")` and `std::locale("C")` always work. `std::locale("German")` or `std::locale("en_US.UTF-8")` throw "bad locale name", as on a Windows without that language, though Windows 10 has both. A game that does not catch it ends there. Dates, numbers and money are written as in "C".
- Its name is the one that programs ask for. `src/version.rc` gives it a version record that names Homeport as its maker and says that it is not Microsoft's build.
