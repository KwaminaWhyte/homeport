# 64-bit games: the design

Started 2026-12-29. Milestone 6 in `ROADMAP.md` has the steps. This file is the contract the parts share.
It runs our test programs and a few command-line programs, and OpenTTD 16.0 in runs without a visible window or real sound.

## The main idea

A 32-bit program lives in 4 GB of its own, and every structure, handle and object is translated at
the border (`convert/bridge_*.cpp`). A 64-bit program needs none of that:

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
  handler continues in a common entry that passes whole-number arguments. Tested: it works. It is
  slow, so each one is written to the log once and then given a wrapper.

## The machine (`convert/guest64.h`)

`Cpu64`: sixteen 64-bit registers, flags as in `guest.h`, sixteen `Xmm` (later 32-byte `Ymm`),
`mxcsr`, x87 as in `guest.h`, `rip` for unwinding, `teb`. Rules the translator keeps:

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
- AVX, AVX2, FMA and BMI convert, but `cpuid` does not offer AVX: it would also have to report
  `xsave`, which does not convert. `guest_offers_avx` in `processor64.c` is the switch.
- The bridge has no Direct3D 3 to 8, 10 or 12, shader compilers, D3DX meshes and fonts, OLE variants
  or thread pool waits, and little of Winsock. A missing call stops the program with its name.
- The app makes 64-bit games with a runner of their own, `runner64`: see `app/README.md`. Its converted code is a library, which
  holds the table of where each module lies (`GUEST_APART` in `runtime64.c`).

## Known limits

- The program's own COM objects are called through the fault handler, with whole numbers only.
- Wide windows get 8-bit text in `CREATESTRUCT`.
- Freeze reports cut the addresses of locks and events to 32 bits.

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
- A 32-bit program must convert to exactly the same C as before: `tests/same_code.py`.
