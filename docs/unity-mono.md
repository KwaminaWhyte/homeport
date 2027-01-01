# Unity Mono games

Started 2026-12-31. Homeport builds Unity Mono games into Mac apps. Geographical Adventures (Unity 2021.3.2f1, 64-bit
Mono) draws its main menu with the blurred 3D background. Hollow Knight: Silksong (Unity 6000.0.61f1, 64-bit Mono) runs
from an unpacked copy and from the FitGirl repack. In hidden runs it starts a new game, shows its opening film, plays the first
rooms, saves over an older save, loads it again and quits from its menu. Five free games run too, four of them into play, see below.

## How it fits

- `convert/bridge64/bridge64_mono.cpp` and `mono_api.inc`: the converted engine asks `LoadLibrary` and `GetProcAddress`
  for `mono-2.0-bdwgc.dll`. The bridge answers with `MONO_BASE + 16 * index` stub addresses that run `mono_call` for the
  309 exported `mono_*` and `unity_mono_*` functions. Calls forward to Unity's Mono runtime built for the Mac (see
  `kit/third_party/mono/NOTES.md`). Paths passed by the engine are translated to native paths; `mono_add_internal_call`
  registers generated stubs; `mono_unity_liveness_*` callbacks return to converted code. `mono_dl_fallback_register` also
  answers `steam_api64` with an offline Steam stub.
- `convert/unity/icall_model.py` reads .NET metadata with `dnfile` (MIT) and computes value-type layouts, including HFA
  and composite sizes. `convert/unity/gen_icalls.py <Managed folder> <UnityPlayer.dll> <out folder>` writes
  `mono_icalls.c` and `mono_icalls.s`: 8,443 stubs for Geographical Adventures and 9,752 for Silksong. Nested classes
  keep their enclosing type name (`UnityEngine.ParticleSystem/MainModule::...`).
- The stubs collect arguments in the arm64 registers and stack. Stack arguments on arm64 are packed by natural
  alignment, not eight-byte slots; the dispatcher reads the byte offsets the generator computes, lays them out as
  Windows x64 argument words, calls the converted engine function through `guest_callback64`, and writes results back
  to arm64 registers and `q` registers. The C file defines `kit_mono_icall_lookup`, `kit_mono_icall_stub`,
  `kit_mono_icall_guests` and `kit_mono_icall_dispatch`; the assembly defines one entry per icall and the table.
- **Threads** (`convert/shared/own_threads.h`). The bridge runs a program's threads one at a time. Without Mono they take turns
  on one thread of the Mac. Mono finds its thread by the Mac's own thread, so beside it each thread of the program has one of
  its own, and the turn is handed from one to the next. A thread that calls Mono goes away and takes its turn again when it
  comes back, so managed code runs side by side with converted code. Threads that Mono makes are taken in when they call the
  engine, and forgotten when they have ended. The collector gets every stack and its registers. While the engine has stopped
  the world for it, the thread that did so keeps its turn. When it has to wait, only threads that are not stopped get one: Silksong hung
  now and then when a stopped one did, as it left a game for its menu. `KIT_OWN_THREADS=1` turns this on for any program, for the tests.
- **Windows calls of managed code** (`convert/bridge64/bridge64_managed.cpp`): Mono looks up `kernel32.dll`, `ntdll.dll` and the
  others through `mono_dl_fallback_register`. The bridge gives a small entry for each function, which calls it as converted
  code would, so the same functions answer both. The game's own converted DLLs are found the same way.
- **Pointers to converted code** (`convert/bridge64/managed_shapes64.cpp`, `convert/runtime64/faults64.cpp`). Burst gives managed code
  the address of a compiled function, and managed code jumps there. That is x86 code, so the jump is a fault. Our handler stands in
  front of Mono's, which would write a crash report, and leads the call into the converted function. The Mac and Windows put
  arguments into different places: Mono is asked which wrapper calls, and its signature says where each number, structure and answer
  is. Each such call costs a signal, a few microseconds. Plug-in functions go by the same signatures, without a signal.
- **Digits of numbers** (`convert/bridge64/managed_digits64.cpp`). The `mscorlib.dll` of a Windows game gets the digits of every float and
  double from its runtime's `_ecvt_s`, which is empty in Mono on a Mac: every such number was written as 0, on the screen and in
  saves that are text. The bridge puts its own call in its place when Mono starts.
- **Films**: Unity reads H.264 films with Media Foundation, from a stream of its own over its data files. `kit/src/mf` has the
  source resolver, the source reader and the types; macOS decodes, and the pictures go to the engine as NV12. The engine finds
  no Direct3D video device and uploads them itself. A stream is copied to a temporary file first, because macOS reads films from
  files.
- The game's Managed assemblies and `MonoBleedingEdge` stay unchanged. The engine loads them from the native path. The
  kit puts a `Z:` link beside the game folder so Mono's own file calls can open Windows drive paths.
- Four Mono runtimes are built by `kit/third_party/mono/NOTES.md`, for Unity 2020.3, 2021.3, 2022.3 and 6000.0. `app/unity.py` reads the
  Unity version from `UnityPlayer.dll` and takes the oldest runtime that is as new as the engine (2020.3 also for 2021.1); Homeport copies it into the app,
  and `app/parts.sh` carries all four. The game's own Windows build of Mono is never converted. Homeport runs the icall generator during `make_game.py` and links its output into
  `libgame.dylib`. The runner resolves the generated table weakly, so the same runner runs other 64-bit games.
- Quitting skips `mono_unity_jit_cleanup` in the bridge. Tearing the runtime down there made a Mono GC thread exit fault;
  the process now exits with code 0.

## Games

All by scripts in hidden runs, made by Homeport's own path. No person has played any of them yet.

| Game | Unity | What was seen | Not tried, or broken |
|---|---|---|---|
| Hollow Knight: Silksong | 6000.0.61f1 | Opening film, new game, first rooms, saving, loading, quitting, a controller made of numbers | Later parts |
| [Lo-Fi Room](https://bearmask.itch.io/lofi-room) | 6000.0.58f2 | The room, the first song, a hidden instrument, its notes, sound | Later songs |
| [Tiny Kingdom](https://neltile.itch.io/tiny-kingdom) 0.4.10 | 2022.3.36f1 | Menu, a new kingdom, cards for land and houses, sound. Its path finding runs in Burst code | A whole game |
| [Untitled Hook Game](https://bonionline.itch.io/untitled-hook-game) 1.0.3.2 | 2021.3.16f1 | Typing a name, menus, the first level: walking, jumping, the hook, dying, starting over, sound | The list of best times, on its maker's server |
| [Die to Play](https://mrkvinter.itch.io/die-to-play) 0.3.0a | 6000.1.4f1 | The walk to the computer, its start, the first fight up to choosing whom to attack, sound | Later fights |
| [10 Second Mixtape](https://scottts.itch.io/10-second-mixtape) (Jam Version) | 2021.3.28f1 | The title screen | The game itself, which is on its makers' server |
| Hollow Knight | 2020.2.2f1 | Languages, menus, a new game, the opening film, the first room: walking, jumping, striking; music in the menus. Made without a recipe | Saving, which the game does at benches; later parts |
| Geographical Adventures | 2021.3.2f1 | Main menu | Playing |

What they found, each fixed for every game: the game's own Mono was converted when its name stood behind an unlucky byte; Burst's
functions called by pointer; numbers written as 0; `WinHttpGetIEProxyConfigForCurrentUser`, which Unity asks before its first web request;
and a jump table that is read through a table of bytes with its two registers the other way round, which left part of a switch to the slow path.

## Running a converted game today

For Silksong, `make_game.py make <unpacked copy> <folder>` uses `app/games/silksong.json` and does all of this. The
preview uses `--clock real` because virtual time advances while asset loading waits and can outrun the first picture; the
trial gives the game a short home folder because its Addressables paths exceed Windows' 260-character limit under a long
temporary path. A converted tree by hand still works as follows:

```sh
.venv/bin/python convert/unity/gen_icalls.py \
  "build/geo/Geographical Adventures/Geographical Adventures_Data/Managed" \
  "build/geo/Geographical Adventures/UnityPlayer.dll" build/icalls
clang -c -arch arm64 -o build/icalls/mono_icalls.o build/icalls/mono_icalls.s
```

Build the game with `convert64` and the kit's 64-bit support, add `mono_icalls.c` and `mono_icalls.o` to its sources,
and link the D3D11/DXGI kit. Run with `KIT_MONO_LIB=<path>/libmonoboehm-2.0.1.dylib` and the usual hidden-run options.
`KIT_MONO_TRACE=1` names Mono calls; `KIT_MONO_ICALL_TRACE` is gone from generated code to keep release stubs quiet.

## FitGirl repacks and fogg

Homeport carries `farc` (Enn3Developer/farc, MIT/Apache-2.0), a pure-Rust FreeArc unpacker that knows FitGirl's modified
CRC-32 and codec chains (`srep`, `magic2` and others). Its `fogg` codec is Homeport's own `cls-fogg.dylib`, loaded by
`farc` in process as a FreeArc CLS plug-in (`app/fogg/`). The plug-in decodes the outer fogg stream (literals, escape
records and BALR2 blocks, including the dedup cache), expanding Vorbis blocks with balrogg 1.5 (GPL-3.0, fetched and
patched by `app/tools.sh` for memory output), then restores the tagged Ogg streams through their `FSB5_RT_V1` (FBR1) or
`WWISE_RT_V1` (WWR1) round-trip recipes. Nothing from a repack is run. The full Silksong `fg-01.bin` volume unpacks to
9,776,364,600 bytes in a hidden Homeport run, within its 2 GB tool memory limit: `farc` gets `--ram-limit-mb 16`, its
LOLZ loop reuses one chunk buffer at a time (`app/farc/farc-low-memory.patch`), and the fogg cache spills past 16 MB.

## DXVK on MoltenVK

The first frame hung the GPU whenever a pixel shader loop called the `spvFMul` / `spvFAdd` helpers. Those helpers are
emitted by SPIRV-Cross for `NoContraction` decorations, marked `[[clang::optnone]]`, and the Metal compiler produced a
command buffer that timed out. Forcing explicit LOD or stopping the loop count did not help. `dxbc-spirv` now gets a
`disableNoContraction` option; DXVK sets it on MoltenVK (`patches/0011-no-contraction-on-moltenvk.patch`). With that
patch Geographical Adventures renders its menu and keeps rendering.

## What is still open

- Which engines have a runtime was found by comparing what each engine asks for: 6000.1, 6000.2 and 6000.4 ask for nothing that the
  6000.0 runtime lacks, 6000.3 for one function more, 6000.5 for another, 6000.6 and later for about ten. Of these only 6000.1 was run, and
  no game older than Unity 2020.2. The runtime compiles managed code while the
  game runs, and that stays so: it needs 34 microseconds a method (1.4 seconds for all 40,973 of Silksong's `Assembly-CSharp.dll`), so
  code made beforehand would save nothing that a player sees. `mono-boehm --aot` does make it, should it ever be needed.
- Unity 2017 and older make calls inside Mono that the runtime of 2020.3 lacks. Homeport refuses them before it builds anything (`too_old` in `app/unity.py`).
- A game of Unity 2022.3 that is sold through Steam converts and runs its own code until it asks for Steam, and then ends by itself. There is no
  Steam client in the kit, and it does not pretend to be one. Copies that are sold without Steam may do without.
- Silksong was played by scripts only: the first rooms, not the rest of the game. No real controller and no long play by a person.
  The early unpacked test copy's audio spans were zeroed, which the game reports as FMOD load errors. An official native Mac
  build exists on Steam.
- The plug-ins in `Plugins/x86_64` that managed code names are converted with the game, and `lib_burst_generated.dll` too (`app/unity.py`). One that
  the game stops in is left out. Silksong has `InControlNative.dll`, `XInputInterface64.dll` and Burst's. Unity itself finds controllers in the
  list of raw input devices by `IG_` in their names, then asks XInput; `kit/src/window/raw_pads.c` puts them there.
- Media Foundation only reads (`convert/bridge/bridge_mf.cpp` for 32 bits, `convert/bridge64/bridge64_mf.cpp` for 64): no media session, no capture, no writing of films, and
  no WMV, VC-1 or VP8, which macOS does not decode.
- The Direct3D 11 swap chain's frame-latency event now comes from the kit (`patches/0012-real-win32-sync-and-handles.patch`).
