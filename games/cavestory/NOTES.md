# Cave Story

The free Windows game by Studio Pixel (2004), version 1.0.0.6, in Aeon Genesis's English translation. Only the `.exe` was ever published, so `cavestory` is made from `Doukutsu.exe` by `convert/`. Game-only settings: none. `fetch.sh` downloads 1.1 MB and checks it.

It uses GDI, DirectDraw, DirectSound, DirectInput (controllers only), a timer thread for its music, and Microsoft's C library, built in. 1 of its 143,997 instructions is not translated.

## What was checked

With no source to compare with, these stand in:

- Pictures looked at: opening, title, story, first cave, inventory, saving, loading after a restart, all five display settings, the Quit and Version boxes.
- Six random one-minute plays (`play.py`) give the same pictures twice, and the same again with memory checks on, which found nothing. `ctest` repeats the first part.
- The title music was recorded and compared with the song inside the `.exe`: the right song, in tune. Sound effects play when keys are pressed.

Not checked: anything after the first cave, a real controller, and the ending.

## Behaviour of the game itself

- It ends with exit code 1.
- It saves to `Profile.dat` beside the program.
- Its music has a constant offset, because one of its instruments has one (0.25 of full loudness). It cannot be heard.
- The Volume menu looks for Windows' own volume program and does nothing without it.
- `DoConfig.exe`, which changes keys, window size and font, is not converted: it needs `GetWindowLongA` passed on. The display setting is byte 0x6c of `Config.dat`: 0, 3 and 4 are full screen, 1 and 2 are windows of 320 and 640 points.
- Courier New is replaced by Liberation Mono, which has the same widths.

## What it added for every game

- Converter: jump tables whose index never is 0 or counts up to -1. Microsoft's old `memcpy` and `memmove` have them; SkiFree had them too, unnoticed.
- Converter: DirectInput, and 30 more Windows calls.
- Kit: DirectInput 3 to 7, `LoadImage` for bitmaps (it gave out a false handle before), `StretchBlt`, `GetPixel`, `SetPixel`, `SetWindowPos` for dialogs, `DeleteMenu`, `GetWindowPlacement`, `OpenMutex`.
- Kit: `GetWindowRect` counts the main window's border and title, as Windows does. Opening a dialog no longer wipes the picture behind it.
