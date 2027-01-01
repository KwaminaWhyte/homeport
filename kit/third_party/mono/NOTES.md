# Unity's Mono runtime for converted Unity games

Unity games that use the Mono scripting backend carry Unity's fork of Mono. `convert/bridge64/bridge64_mono.cpp`
answers the engine's `mono_*` imports with calls into a Mono runtime built for the Mac, and `convert/unity/gen_icalls.py`
writes per-game internal-call thunks. The runtime is LGPL 2.1 with parts under MIT and BSD; its texts are in `out/`.

## Source and patches

Homeport carries four runtimes in `out/` by Unity year:

| Unity | Branch | Commit | Patch | File |
| --- | --- | --- | --- | --- |
| 2020.3 | `unity-2020.3-mbe` | `cd43bde1` | `patches/unity-2020.3-mbe.patch` | `out/2020.3/libmonoboehm-2.0.1.dylib` |
| 2021.3 | `unity-2021.3-mbe` | `327211d7` | `patches/unity-2021.3-mbe.patch` | `out/2021.3/libmonoboehm-2.0.1.dylib` |
| 2022.3 | `unity-2022.3-mbe` | `867b7106` | `patches/unity-2022.3-mbe.patch` | `out/2022.3/libmonoboehm-2.0.1.dylib` |
| 6000.0 | `unity-6000.0-mbe` | `e3f5e86f` | `patches/unity-6000.0-mbe.patch` | `out/6000.0/libmonoboehm-2.0.1.dylib` |

The 2021.3 patch builds on current macOS clang:

- `mono_gc_clear_domain` callback cast in `boehm-gc.c`;
- `ICALL_SIG_TYPE__Bool` alias for `ICALL_SIG_TYPE_bool` in `icall.c`;
- `getsectiondata` instead of the removed `getsectbynamefromheader_64` on macOS;
- `uintptr_t` casts for `__darwin_arm_thread_state64_set_pc_fptr` in `mono-sigcontext.h`;
- `super.super_class` for modern Objective-C in `mono-threads-mach-helper.c`.

The 2022.3 and 6000.0 patches have the first four, plus casts for the Burst debugger function pointers in `debugger-agent.c` that clang 17 and later refuse.
The 2022.3 patch also has a `uintptr_t` cast in `exceptions-arm64.c`.

The 2020.3 patch has only the last one. That source is Mono 5.11, where the later ones are 6.13. `build.sh` names the Mac the way Unity does
(`aarch64-apple-darwinmacos`; else it builds for an iPhone), leaves out the old collector in `libgc/`, and lets two kinds of conversion be warnings,
as they were for the compilers of its time. Its library is called `libmonobdwgc`, and gets the name of the others in `out/`.

`getsectiondata` gives the data and not its header, so the lines after it read a wrong place and size for `Process.Modules`. The deprecated call
still compiles: that change is to be taken out of the three newer patches (`ROADMAP.md`).

## Which runtime a Unity version gets

`app/unity.py` takes the oldest runtime that is as new as the engine. Read on 2026-12-31 from the functions that four real engines name and from
Unity's headers (`unity-utils.h`, `unity-memory-info.h`, `gc-internals.h`) in each branch:

| Unity | Runtime | What the engine's year has that the runtime lacks |
| --- | --- | --- |
| 2017 and older | none | Nine calls inside Mono of 2017.4's class library, and 219 of 2017.1's. Homeport refuses these games |
| 2018.1 to 2021.1 | 2020.3 | Nothing: compared on 2027-01-01 by the branches' lists of internal calls, and by every function that a 2020.2.2 engine names |
| 2021.2, 2021.3 | 2021.3 | nothing in 2021.3 |
| 2022.1 to 2022.3 | 2022.3 | nothing in 2022.3. The runtime of 2021.3 lacks `mono_gchandle_is_in_domain_v2`, `mono_unity_class_get_checked` and `mono_unity_get_method_checked`, which a 2022.3.36f1 engine asks for |
| 2023.1, 2023.2 | 6000.0 | the two functions of the memory snapshot, for Unity's profiler |
| 6000.0, 6000.1, 6000.2, 6000.4 | 6000.0 | nothing |
| 6000.3 | 6000.0 | `mono_unity_embedding_host_name_is_set` |
| 6000.5 | 6000.0 | `mono_unity_gc_is_heap_ptr` |
| 6000.6, 6000.7 | 6000.0 | that and about ten more, for attributes and generic classes: they may need a runtime of their own |

The version of the core library (`MONO_CORLIB_VERSION`) is the same from 2021.2 on, and so are the internal calls that `mscorlib.dll` asks for.
That a list fits does not show that a game runs: `docs/unity-mono.md` says which versions were played.

## Build

```sh
brew install autoconf automake libtool
bash kit/third_party/mono/fetch.sh && bash kit/third_party/mono/build.sh
```

For one Unity year alone, name it: `fetch.sh 2022.3`. The source of one year is about 1 GB.

The second and third line of options are Unity's own, from its `external/buildscripts/build.pl`. They matter: the engine manages the
threads that the collector knows, and with thread-local allocation left on, every Mono thread that ended gave its free lists back
twice, which crashed Silksong a minute into a new game. Mono's configure clones all its submodules, LLVM too, when the source is
a git folder, so `fetch.sh` gets the three that are used and takes the `.git` away. `otool -l` must name macOS 15.0 as the oldest system.
The prefix, the map and `strip` keep the paths of this Mac out of the library; `app/build.sh` stops when it finds one.
`out/` is ignored by git, like DXVK's and the D3D12 library's outputs. `app/parts.sh` copies every year into Homeport.

## Using it

`KIT_MONO_LIB=/path/to/libmonoboehm-2.0.1.dylib` selects the runtime. Without it the bridge tries
`@rpath/libmonoboehm-2.0.1.dylib` and the plain library name. `coreclr` and Unity's IL2CPP backend do not use these
imports and are not covered.

The generated internal-call files are compiled into the game's library; the bridge has weak fallbacks so the same
64-bit runner also works for programs that never open Mono. See `docs/unity-mono.md` for the conversion steps and
what still has to move into Homeport.
