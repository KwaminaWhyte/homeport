# The C++ library

`msvcp140.dll` holds the compiled part of C++'s own library for every program made with Visual Studio 2015 to 2022: `std::cout` and the other streams, locales, threads, kept exceptions. Games bring Microsoft's build of it, whose terms do not allow to take it apart, so Homeport does not convert that one. This folder builds our own from the source that Microsoft publishes, and the converter takes it along with the game, as it does with any DLL.

`fetch.sh` takes the commit by its number and checks what came. `build.sh` gives `out/32/msvcp140.dll`, `out/64/msvcp140.dll`, the two written here (below) and the two licence texts. `app/parts.sh` packs them into Homeport, so a player's Mac needs neither the source nor a download.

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
- It has the 54 names that this game imports and 14 more that a commercial game of 2003 does (`tests/cpp/old71_names.txt`), and the rest of `std::string` for `char` but for what works with iterators.
- Not there, as no program at hand shows how they are laid out: `std::wstring`, string streams, numbers into and out of streams, `seekg` and its like, locales. The converter's report names what a game asks for beyond the library.
- `msvcp80`, `msvcp100`, `msvcp110` and `msvcp120` differ again. No program at hand that may be read asks for one.

## msvcp90.dll
The library of Visual C++ 2008, for 32-bit programs, as far as a game needs it that brings a stream buffer of its own: `old/msvcp90.cpp` and `old/streams90.h`, Homeport's own work and under its licence.
- `std::string` is the one of `msvcp71.dll`: the size is the same, and the text lies in the same place.
- The sizes of the stream classes and the order of their virtual functions come from FreeCAD 0.13 (LGPL), whose own classes are built on them: members begin 60 bytes into a stream buffer, `basic_ios` is 52 bytes, and the state lies right behind the stream. Microsoft's file was not looked at, though FreeCAD's installer has one.
- It has the 62 names that one game imports (`tests/cpp/old90_names.txt`), and the rest of `std::string` for `char` but for what works with iterators.
- For later, from the same program: an `ofstream` is 84 bytes and an `ifstream` 88, each with 52 more for the state, and a `stringstream` is 136. The file buffer in them is 80 bytes and the string buffer 72.
- Not there: string and file streams, `cout`, numbers into and out of streams, locales, and everything for `wchar_t` but its allocator. FreeCAD asks for 404 names, and this has 110 of them. The converter's report names what a game asks for beyond the library.

## mfc71.dll
MFC of Visual C++ 2003 (the one for `char`), as far as a game needs it that has its start window, its settings and its main window from there: `old/mfc71.h`, `old/mfc71.cpp` (text, objects, exceptions, threads, the application) and `old/mfc71_window.cpp` (windows, dialogs, controls). Homeport's own work and under its licence.
- What it does comes from Microsoft's documentation of MFC. Sizes, places inside the objects, the order of the virtual functions and the numbers of the kinds of messages come from WinMerge 2.8.6 (GPL), a program built on the same library: from its source and its own code. Microsoft's `mfc71.dll` and the source of MFC were not looked at.
- Programs ask for its functions by number. Which function has which number is from the list `mfc71.exports` of Ghidra (Apache 2.0): `old/mfc71.def`.
- It has the 206 functions that one game of 2003 asks for (`tests/cpp/mfc71_names.txt`), and 16 more that came along. Microsoft's has 6443. The converter's report names what a game asks for beyond the library, by number.
- Not there: documents and views, frames with tool bars, lists, files and archives (`CArchive` stops the program and says so), printing, OLE, sockets, and DLLs that extend MFC (`AfxInitExtensionModule`). A kind of message or command that `OnWndMsg` and `OnCmdMsg` do not know stops the program and says so.
- `mfc71u.dll`, for `wchar_t`, and the MFC of other years are laid out differently. No program at hand that may be read asks for one.
- `tests/cpp/mfc.cpp` is a program of this kind, with an application, a window, dialogs from resources, settings and a thread. It must not be called `mfc71`: the converter takes a program of that name for the library.

## vcomp90.dll
OpenMP for 32-bit programs of Visual C++ 2008: `old/vcomp90.cpp`, Homeport's own work and under its licence. It asks for kernel32 alone.
- A team has one worker, which OpenMP leaves to the library. Threads of a 32-bit program take turns on one Mac thread, so more workers would only lose time. `omp_get_max_threads` and `omp_get_num_procs` say 1, also after `omp_set_num_threads`.
- The functions of `omp.h` follow OpenMP 2.0. What the compiler's own calls are given was read in GraphicsMagick 1.3.36 (MIT), whose converted copy turns, blurs and shrinks pictures rightly with this library. Microsoft's file was not looked at.
- Not there, as no program at hand shows how they are called: `sections`, `ordered`, `master`, `copyprivate`, reductions, loops counted in 64 bits, and atomic sums but for 32-bit whole numbers. The converter's report names what a game asks for beyond the library.
- A program that splits its work by the number it asked for, and not by `omp_get_num_threads`, would do a part of it. A dynamic loop of another kind than those that count up in GraphicsMagick runs once when it is empty.
- `vcomp100` and later are other files, and no program at hand asks for one.

## Patches
- `0001-streams-in-order`: each of `cout`, `cin`, `cerr` and `clog` is set up by an object that stands after it in its file. clang writes the start-up entry of an exported object into a section of its own, which the linker puts behind the rest of the file, so that the setting up came first and read an object that did not exist yet. The later objects now have a later section.
- `0002-specialised-as-the-standard-wants`: clang asks for `template <>` where one member of a template is defined for one type.

## Limits
- The old `<experimental/filesystem>` and the Concurrency Runtime (`std::async`, parallel algorithms) are left out, and so are the libraries beside this one: `msvcp140_1`, `msvcp140_2`, `msvcp140_atomic_wait`, `msvcp140_codecvt_ids`.
- Languages: the kit's C library has the locale "C" and, for a program of another code page than 1252, that program's own. `std::locale("")` and `std::locale("C")` always work. `std::locale("German")` or `std::locale("en_US.UTF-8")` throw "bad locale name", as on a Windows without that language, though Windows 10 has both. A game that does not catch it ends there. Dates, numbers and money are written as in "C".
- Its name is the one that programs ask for. `src/version.rc` gives it a version record that names Homeport as its maker and says that it is not Microsoft's build.
