# Murk

Win32, DirectDraw, DirectSound, DirectPlay and a little MFC, C++, about 20,000 lines. Source edits: none.

Game-only setting: `__MAPIWIN_H__` is defined, because the source includes its own copy of mapiwin.h, never uses it, and that file declares `DWORD` as `unsigned long`, which is 64 bits on a Mac.

Behaviour of the game itself, the same on Windows:

- Thin black seams between some floor tiles: the tiles in `dungeon2.bmp` stop a few rows short.
- Escape does not close Configure: its Cancel button has its own number instead of `IDCANCEL`.
- Sound is off until it is ticked in Configure.
- `save_game` and `load_game` move 4 bytes through `advanceattrib`, a 1-byte variable. AddressSanitizer stops there; use `ASAN_OPTIONS=halt_on_error=0`.
- Saved games go to `bin/murk.sav` beside the program. The source comes with one, so building again puts that one back.

Multiplayer needs DirectPlay, which the kit reports as unavailable; the game says so and carries on. The MIDI code is never called.
- With Joystick ticked and none plugged in, the hero can wander: `check_joystick` ignores the error from `joyGetPos` and uses a variable it never set. The two builds below differ there and nowhere else found.

## From the .exe

`murk-exe` is made from the repository's own `bin/Murk.exe`, with no source. That file was built from the same source, so the two can be compared: `tests/python/compare_runs.py` with `play.py` gives identical pictures. 1,399 of its 725,000 instructions are not translated: most are `int3` padding, the rest sit in library code for newer processors, which the program does not choose because the runtime reports only SSE2.
