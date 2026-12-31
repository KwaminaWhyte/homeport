# Unity's Mono runtime for converted Unity games

Unity games that use the Mono scripting backend carry Unity's fork of Mono. `convert/bridge64/bridge64_mono.cpp`
answers the engine's `mono_*` imports with calls into a Mono runtime built for the Mac, and `convert/unity/gen_icalls.py`
writes per-game internal-call thunks. The runtime is LGPL 2.1 with parts under MIT and BSD; its texts are in `out/`.

## Source and patches

Homeport carries two runtimes in `out/` by Unity year:

| Unity | Branch | Commit | Patch | File |
| --- | --- | --- | --- | --- |
| 2021.3 | `unity-2021.3-mbe` | `327211d7` | `patches/unity-2021.3-mbe.patch` | `out/2021.3/libmonoboehm-2.0.1.dylib` |
| 6000.0 | `unity-6000.0-mbe` | `e3f5e86f` | `patches/unity-6000.0-mbe.patch` | `out/6000.0/libmonoboehm-2.0.1.dylib` |

The 2021.3 patch builds on current macOS clang:

- `mono_gc_clear_domain` callback cast in `boehm-gc.c`;
- `ICALL_SIG_TYPE__Bool` alias for `ICALL_SIG_TYPE_bool` in `icall.c`;
- `getsectiondata` instead of the removed `getsectbynamefromheader_64` on macOS;
- `uintptr_t` casts for `__darwin_arm_thread_state64_set_pc_fptr` in `mono-sigcontext.h`;
- `super.super_class` for modern Objective-C in `mono-threads-mach-helper.c`.

The 6000.0 patch has the first four, plus casts for the Burst debugger function pointers in `debugger-agent.c` that clang 17 and later refuse.

## Build

```sh
brew install autoconf automake libtool
bash kit/third_party/mono/fetch.sh && bash kit/third_party/mono/build.sh
```

For one Unity year alone, name it: `fetch.sh 6000.0`. The source of one year is about 1 GB.

The second and third line of options are Unity's own, from its `external/buildscripts/build.pl`. They matter: the engine manages the
threads that the collector knows, and with thread-local allocation left on, every Mono thread that ended gave its free lists back
twice, which crashed Silksong a minute into a new game. Mono's configure clones all its submodules, LLVM too, when the source is
a git folder, so `fetch.sh` gets the three that are used and takes the `.git` away. `otool -l` must name macOS 15.0 as the oldest system.
The prefix, the map and `strip` keep the paths of this Mac out of the library; `app/build.sh` stops when it finds one.
`out/` is ignored by git, like DXVK's and the D3D12 library's outputs. `app/parts.sh` copies both years into Homeport.

## Using it

`KIT_MONO_LIB=/path/to/libmonoboehm-2.0.1.dylib` selects the runtime. Without it the bridge tries
`@rpath/libmonoboehm-2.0.1.dylib` and the plain library name. `coreclr` and Unity's IL2CPP backend do not use these
imports and are not covered.

The generated internal-call files are compiled into the game's library; the bridge has weak fallbacks so the same
64-bit runner also works for programs that never open Mono. See `docs/unity-mono.md` for the conversion steps and
what still has to move into Homeport.
