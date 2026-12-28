# Changelog

## Unreleased

- **Homeport**: a documented, validated recipe schema ([`app/README.md`](app/README.md)) with `modules`, `args`, `start_in`, `may_lack`, directory globs, optional download SHA-256 checks and optional or warning-only previews. Dropping a ZIP opens a ranked report of the executables inside; unlisted copies and repack installers are described layer by layer with the free tool for each step, without running or unpacking them. The converter's report and untranslated list appear as diagnostics. Stop kills the whole process group and cleans temporary folders. Re-making an app refreshes the game files in Application Support while keeping saves, even after the old app was deleted.
- **Converter**: wide registry and shell calls (`RegGetValueA/W` with RRF flags, `RegDeleteKeyEx`, `RegSetValueW`, `SHGetKnownFolderPath`), unicode file operations, long and short path names, `GetTempFileNameW`, `LockFile`/`UnlockFile`; silent stubs became real implementations or honest documented failures with `GUEST_TRACE` logging. COM safe arrays (including records), variants, DECIMAL, DATE and a small `CoCreateInstance` registry for DirectSound and DirectInput. Module PE semantics: forwarded exports, per-module TLS, `DllMain` notifications, `FreeLibrary`, `DisableThreadLibraryCalls`, subfolder DLL discovery and a bridge-first proxy policy. New bridge coverage for `waveOut`/`waveIn`, MCI waveaudio, `GetDIBits`/`StretchDIBits` and D3DX9.
- **Kit**: `waveOut` with multi-buffer loops, window/thread callbacks, WAVEFORMATEXTENSIBLE and float formats; a `waveIn` capture path; MCI waveaudio with `MCI_NOTIFY`; D3DX9 maths, cube and volume textures, `LockBox`, RLE BMP, PPM/PFM/HDR and DDS readers, BMP/PNG/DDS saving and normal maps; `D3DXCompileShader` includes, defines and constant tables; real `GetDIBits`/`StretchDIBits`.
- **Tests**: more converted Windows programs (`win32`, `audio`, `legacy`, `com`, `d3d9`, `stubs`, `modules`), Python tests for recipes, repack recognition, the converter and a bridge-stub audit.

## 0.1, December 2026

The first public version.

- **Homeport**, the Mac app: a library, Check a game, a queue, settings and saves for each game, and backups. It can make Cave Story, SkiFree and Murk.
- **Converter**: 32-bit x86 to C, with x87, MMX and SSE to SSSE3, threads, exceptions, and DLLs that come beside a program.
- **Kit**: windows, dialogs, menus, GDI, DirectDraw, DirectSound, MIDI, DirectInput, XInput, Winsock, files, registry and threads.
- **Direct3D** 8 to 11 through DXVK and MoltenVK, and an early Direct3D 12 on the kit's own layer.
- **Settings for each game**: full screen or window, smooth or sharp scaling, volume, changed keys and controller buttons.
- Games never draw faster than the display, and slow down when they are not in front.
- Ten games to test with, from SkiFree to Allegiance.
