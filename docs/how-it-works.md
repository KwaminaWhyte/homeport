# How it works

<img src="images/how-it-works.svg" width="860" alt="A Windows .exe is translated to C, compiled for Apple Silicon and joined with the kit, which makes a Mac app">

## 1. Translate

`convert/convert.py` reads the program with [pefile](https://github.com/erocarrera/pefile) and [Capstone](https://github.com/capstone-engine/capstone). It follows jumps and calls from the entry point, then from every address in the program that points into its code. Each x86 instruction becomes a little C.

This happens once, when the app is made. Nothing is translated while you play, which is the difference from an emulator or Rosetta's just-in-time work.

What cannot be found or translated is never skipped silently. The program stops there and names the address.

Every test run gives thousands of instructions random numbers, once on an x86 processor (through Rosetta) and once converted, and compares registers, flags and memory (`tests/windows/fuzz.py`).

## 2. Give it memory

A 32-bit program expects 32-bit pointers. `convert/runtime/runtime.c` sets aside 4 GB of the Mac's address space, and every address in the game is an offset into it. The game's own pointers cannot reach outside. A game can use nearly all of the 2 GB that Windows gives it, and up to 4 GB when its header says that it can.

Threads take turns on one Mac thread. They gain no speed from more cores, but old games that relied on how Windows orders memory stay correct, and a test run can be repeated exactly. When a thread only looks at memory again and again, waiting for another, the Mac rests between looks and the other threads get their turn. A critical section hands its lock to a waiting thread when its owner leaves it, as on Windows.

## 3. Pass on its Windows calls

When the game calls `CreateWindowExA` or `IDirectDraw::CreateSurface`, a bridge in `convert/bridge_*.cpp` turns its 32-bit arguments into the Mac's and calls the kit.

## 4. Answer them

`kit/` has the calls under their Windows names: windows and messages, drawing, sound, input, files, registry, threads and sockets. It uses [SDL](https://github.com/libsdl-org/SDL) for the window, sound and controllers.

| The game uses | It goes through |
| --- | --- |
| GDI, DirectDraw | the kit's own drawing |
| Direct3D 3, 5, 6, 7 | [D7VK](https://github.com/WinterSnowfall/d7vk) around the kit's own DirectDraw, then as below |
| Direct3D 8, 9, 10, 11 | [DXVK](https://github.com/doitsujin/dxvk) to Vulkan, [MoltenVK](https://github.com/KhronosGroup/MoltenVK) to Metal |
| DirectShow films | macOS's own decoders |
| Direct3D 12 | the kit's own layer to Vulkan, then MoltenVK |
| Vulkan (64-bit games) | MoltenVK |

A game with published source skips steps 1 to 3 and is built against the kit directly.

## 5. Make an app

Homeport carries a compiler, a Python and a runner that holds the kit, already built. On your Mac it only makes `libgame.dylib`, the game's own code. Any game will do: title, maker and year come from the game itself (`app/own_games.py`). The recipes in `app/games/` add what is known of some games, which it knows by their SHA-256. A game that is still packed is opened first by `app/peel.py`, with free tools in a sandbox that has no network; nothing from the package is run. Then it runs the game once out of sight to take a picture, and puts the app in `~/Applications`.

Saves are in `~/Library/Application Support/<game>/`. Removing the app leaves them there.

## Limits

- x86 only: 32-bit programs, and 64-bit ones as far as [64-bit.md](64-bit.md) says.
- Programs that unpack or change their own code cannot be translated ahead of time.
- x87 sums use 64 bits, not 80.
- Metal has no geometry shaders, so games that need them lose those effects.
- After a bad pointer, a game's exception handler sees the start of the function as the address, not the exact instruction.
- Direct3D 10 has met our own tests only, and Direct3D 12 lacks geometry shaders and ray tracing. Bink and Miles audio callbacks remain undone.
- An exception handler that reads the arithmetic flags may find zeros, and a loop that only reads the processor's clock (`rdtsc`) keeps a core busy.
- Wheels, force feedback and raw input have been tested with made-up devices only.
- Microphone capture through `waveIn` is implemented but untested with a real microphone.
