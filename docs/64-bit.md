# 64-bit games: the design

Started 2026-12-29. Milestone 6 in `ROADMAP.md` has the steps. This file is the contract the parts share.
It runs our test programs and two free games as their makers built them: OpenTTD 16.0, and Chocolate Doom 3.1.1 with SDL2,
SDL3 and its other DLLs converted beside it.

## The main idea

A 32-bit program lives in 4 GB of its own, and every structure, handle and object is translated at
the border (`convert/bridge/bridge_*.cpp`). A 64-bit program needs none of that:

- **Its addresses are the Mac's addresses.** `M32(a)` is a plain read at `a`. Pointers go to the kit
  as they are, in arguments and inside structures.
- **The kit's structures already have 64-bit Windows' layout.** Measured: `MSG` 48, `WNDCLASSA` 72,
  `WNDCLASSEXA` 80, `CREATESTRUCTA` 80, `PAINTSTRUCT` 72, `STARTUPINFOA` 104, `CRITICAL_SECTION` 40,
  `OPENFILENAMEA` 152, `long` types 4, `WCHAR` 2.
- **Handles and COM objects are the kit's own pointers.** The program reads their tables itself.

So the 64-bit bridge is mostly made by templates from the kit's own declarations. What it gives up is
the private 4 GB: a wild pointer in a 64-bit game can reach the whole process, as on Windows.

## Memory

- The image is mapped at the address its header asks for. `0x140000000` and `0x7ff700000000` are free
  in our programs; when a place is taken, the image moves and its relocations are applied, so a
  converted function must never hold an address of the image as a number. It uses `IMAGE + rva`.
- Section protection as in the 32-bit runtime. Mac pages are 16 KB, so sections that share one get
  the looser protection.
- Stacks come from the runtime, with a guard below. `gs:` is the thread's TEB, made by the runtime:
  `0x08`/`0x10` stack limits, `0x30` itself, `0x40`/`0x48` ids, `0x58` TLS array, `0x60` PEB,
  `0x68` last error, `0x1480` TLS slots.

## Calls out of the program

A call ends at an address. Three cases, in `call_guest64(c, target)`:

1. Inside a converted image: the table of functions, or a stop that names the address.
2. A known address of the kit: a wrapper made from its declaration. It takes the first four arguments
   from `rcx rdx r8 r9` or `xmm0` to `xmm3` by their position, the rest from the stack at
   `rsp+0x28`, and calls with the Mac's convention. `CALL64(Name)` makes one for a function.
3. A method of a COM object: also a kit address. When a wrapped call gives the program an object of a
   known interface, every entry of its table is registered with a wrapper from the interface's
   declaration. An address that nobody registered stops the program and says so. It is never guessed:
   floats, and more than eight arguments, need the declaration.

Results go to `rax` or `xmm0`. A structure of up to 8 bytes comes back in `rax`; a larger one through
a hidden first argument, second for methods.

## Calls into the program

The kit gets a real Mac function for each function of the program that it may call: window
procedures, thread starts, timers, hooks, comparisons, methods of the program's own COM objects.

- Wrappers turn a function pointer argument into one of a pool of ready-made entries that knows its
  type. The same program function always gets the same entry, and the program is given its own
  address back when it asks (`GetWindowLongPtr`).
- Safety net: the program's code is never executable, so a direct jump to it faults. The fault
  handler continues in a common entry that passes whole-number arguments. When the program gave its
  object to a call that names a known interface, the entry also knows the methods with floats or more
  than eight arguments, from the interface's declaration (`shape` in `bridge64.h`). It is slow, so each
  one is written to the log once.

## The machine (`convert/runtime64/guest64.h`)

`Cpu64`: sixteen 64-bit registers, flags as in `guest.h`, sixteen `Xmm` (later 32-byte `Ymm`),
`mxcsr`, x87 as in `guest.h`, `rip` for unwinding, `teb`. `cpuid` offers AVX, AVX2, FMA, BMI, SHA and `rdrand`, and `xsave`
keeps x87, SSE and AVX; `guest_offers_avx = 0` in `processor64.c` makes it a processor of 2010. Rules the translator keeps:

- Writing a 32-bit register clears its upper half; 8 and 16-bit writes keep the rest.
- `rip`-relative addresses are resolved when converting, to `IMAGE + rva`.
- Generated files include `guest64.h` instead of `guest.h`. SSE text from `sse_to_c.py` is shared.

## Finding the functions

`.pdata` lists nearly every function with its start and end. Leaf functions that keep no stack are not
in it: they are found by following calls, relocations and exports, as before. Chained entries belong
to their parent. Jump tables hold 32-bit distances from the image base, read by
`mov r32, [base + index*4 + rva]` and `add`.

## Later steps

- Threads take turns, as in the 32-bit runtime (`turns.h`). Later real Mac threads, with x86's memory
  order kept by the processor's own mode where it can be switched on, or by barriers.
- Direct3D 12 is the kit's own layer (`kit/src/d3d12`), with what that has: feature level 11_0 without geometry shaders and stream output, the device to `ID3D12Device4` and the first version of the other interfaces. Level 12_0 also asks for tiled resources, minimum and maximum filters and logic operations, which MoltenVK does not have; for a program that asks for the level without using them there is a setting. The table is in `kit/third_party/d3d12/NOTES.md`.
  A program that can draw with Direct3D 11 as well gets 12 if it asks for that first, as on Windows. Before, 12 was refused and it
  fell back to 11: a game that got worse is to be looked at with this in mind.
- Vulkan is MoltenVK (`convert/bridge64/bridge64_vulkan.cpp`, `kit/src/vulkan`). Khronos' structures are laid out alike on both systems, so
  `vulkan64.py` writes the list of calls from Khronos' header and the library, with only what each argument weighs. By hand: the window's surface,
  the swap chain's size (that of the window, as on Windows, and out of date when that changes), messages to the program, and waits for the GPU,
  during which other threads of the program run. The program's own memory functions are not called. A game built without
  MoltenVK finds no `vulkan-1.dll`. A program that tries Vulkan before Direct3D now gets it: a game that got worse is to be looked at with this in mind.
- `D3DCompile` makes vertex, pixel and compute shaders of models 2 to 5.1, with register spaces and arrays of textures and
  buffers that a number picks from in 5.1; geometry, hull and domain shaders and `double` are refused by name. An array without a
  size has as many as the root signature says; when that has no end either, the kit's Direct3D 12 refuses the pipeline. No game has used models 4 and 5 this way yet. Of D3DX 9
  it has what 32-bit programs get: maths, textures, pictures from files, small shaders, constants by their names, sprites, text,
  lines, boxes and spheres around points, hits on triangles, and compiled effects (`kit/src/d3dx/effect*.cpp`) with their pools, parameter blocks and state managers. An effect as
  text is compiled first (`convert/shaders/effect_text.cpp`), with its macros and includes, and lights, materials, transforms and shader constants as states of a pass. Meshes, `.x` files, animation, resources and volumes are there too. The rest (`convert/shared/bridge64_d3dx_missing.inc`: the effect compiler and the helper for gutters)
  fails with a line that names the call.
  A missing call stops the program with its name.
- The app makes 64-bit games with a runner of their own, `runner64`: see `app/README.md`. Its converted code is a library, which
  holds the table of where each module lies (`GUEST_APART` in `runtime64.c`).

## Left out on purpose

Direct3D 8 and older, DirectDraw 6 and older and DirectInput 7 and older: Windows never had them for 64-bit programs. Microsoft
says so under "Deprecated APIs" in [64-bit programming for Game Developers](https://learn.microsoft.com/en-us/windows/win32/dxtecharts/sixty-four-bit-programming-for-game-developers).

## Known limits

- The program's own COM objects are called through the fault handler. Methods with floats or more than eight arguments work
  only when a call that names the interface gave the kit the object.
- A window hears text in the kind that its procedure was registered with. Dialog procedures, and procedures in code that the
  program wrote at run time (the thunks of ATL), always get 8-bit text. `WM_NOTIFYFORMAT` answers 8-bit for every window, so
  common controls send notifications with 8-bit text.

## Where things are

`program64.py` and `unwind64.py` read the program, `x64_to_c.py`, `avx_to_c.py` and `vectors_to_c.py`
translate, `convert64.py` writes the C. `runtime64.c`, `mapped64.c`, `faults64.cpp`, `threads64.cpp`,
`exceptions64.cpp` and `cpp_exceptions64.cpp` run it. `bridge64_*.cpp` are the Windows calls;
`calls64.py` and `interfaces64.py` write the `.inc` lists from the kit's headers.

## Tests

- `tests/windows64/`: programs built with Homebrew's llvm for `x86_64-pc-windows-msvc`, no Microsoft
  files, converted and run as in `tests/windows/`.
- `tests/windows64/fuzz.py`: every instruction with random input, on x86-64 through Rosetta and
  converted, compared.
- `tests/python/same_code.py` says whether our own 32-bit programs still convert to the same C.
