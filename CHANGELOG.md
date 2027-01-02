# Changelog

## 0.1.5, 2 January 2027

Convert a game again for the parts that concern it. Most of this was tried with test programs and in hidden runs, and not by a person.

### Homeport

- **A panel over the game** with more than its frame rate: the time of each picture with a graph and the slowest 1% and 0.1%, the processor by core and the busiest thread, the graphics chip, memory, heat, what the disk does, and for Direct3D 8 to 12 draw calls, passes and pipelines. A tag says what holds the game back, and nothing when that is not clear. Command-Shift-F goes from nothing to the number to the panel, and a game's settings can start with it.
- FreeArc archives with the step `lz4` open, and those with one more kind of checksum.
- A game whose program and folder bear one name is called that, and not after its engine ([#10](https://github.com/KwaminaWhyte/homeport/issues/10)).

### Windows layer

- **More memory for 32-bit games**: nearly all of their 2 GB of addresses, and nearly 4 GB when their header says that they can use them. Before it was one part of 992 MB for both, and a large game could stop when that was full. Found by [@mingistech](https://github.com/mingistech) ([#10](https://github.com/KwaminaWhyte/homeport/issues/10)).
- What happens to a window is told only to the thread that made it. Another thread that waited for messages, such as the sound thread of OpenAL Soft, could run the game's window code, and a game could stop there. Also found by [@mingistech](https://github.com/mingistech) ([#10](https://github.com/KwaminaWhyte/homeport/issues/10)).
- DualShock 4 and DualSense pads have their buttons in the order of Windows for games that use DirectInput or the old joystick calls: square, cross, circle, triangle, and so on. L2 and R2 are buttons too, as well as axes. Tried with made-up pads; games that use XInput are not concerned.
- A dialog that a game opens while Direct3D 8 to 11 draws shows above the picture. Before it was not seen, and the game waited for its answer for ever.
- The window that Direct3D draws on is the one you see, also when a small title picture was still there. The game's picture was squeezed into the size of that one.
- A thread that takes the same lock again and again lets the others have it in between, as Windows does.
- Memory that a 32-bit game gives back and asks for again reads as zeros.
- 32-bit games find 36 more Windows calls: the user's folder and language, what a disk and a screen are, a place as an item list, and semaphores with rights. Rights of files, names of volumes and written AVI files are answered with "not here", as they are for 64-bit games ([#10](https://github.com/KwaminaWhyte/homeport/issues/10)).
- `mciSendCommand` looks at the window in a parameter block only with `MCI_NOTIFY`, as documented. Programs made with Delphi leave anything there, and a converted one was ended for it.
- `PREFETCH` instructions on a register, which some compilers use as padding, are converted as the nothing that they do.
- `GUEST_TRACE=1` tells the registers and the top of the stack when a 32-bit game faults ([#10](https://github.com/KwaminaWhyte/homeport/issues/10)).

### For those who build it

- `app/release.sh publish` goes on where a broken connection stopped it, and a release is public only when every file has arrived whole.
- DXVK has two more patches, `0022` and `0023`: run `kit/third_party/dxvk/fetch.sh` and `build.sh` again.

## 0.1.4, 1 January 2027

Convert a game again for the parts that concern it. Most of this was tried with test programs and in hidden runs, and not by a person.

### Homeport

- "Full sharpness" in a game's settings: off, the game draws fewer pixels than a sharp display has, for games that are too slow with all of them.
- DLLs that a game loads only while it runs are converted after its trial run again. In 0.1.2 and 0.1.3 they were missed, so some games stopped at a message of their own.
- Code that the converter missed in a game runs step by step, which is slow. The game now writes down where it is, and the trial run or "Convert again" converts it.
- Of two programs of the same size in one folder, the game is the one that your copy is called after, and not its bonus game.
- When a game ends because it wants Steam, its page says so also when the game only asked whether Steam runs.

### Windows layer

- **Games draw at the screen's real size.** Every program was told of a screen of 1280 x 800. Hollow Knight: Silksong now draws 3024 x 1890 on a 14-inch MacBook Pro, at 63 pictures a second in a hidden run, and its pointer is no longer a black square.
- Three more of Microsoft's libraries have a replacement of our own, for 32-bit programs, as far as the programs we tried ask for them: `vcomp90.dll` (OpenMP, Visual C++ 2008), `msvcp90.dll` (Visual C++ 2008) and `mfc71.dll` (MFC, Visual C++ 2003). `msvcp71.dll` has more functions. File streams, `cout` and locales of `msvcp90.dll` are missing, and so are documents, tool bars and lists of `mfc71.dll`.
- `steam_api.dll` and `steam_api64.dll` are never converted. The kit answers in their place that there is no Steam here. A game that insists on Steam ends, and that check is left alone.
- A dialog larger than the one it was opened from is no longer cut off, and a dialog's ground has the color that the program names.
- Direct3D starts on a window that is not shown yet, and a program that listens for new windows no longer stops at a dialog's icon.
- 64-bit programs with a `setjmp` of their own, as Unity's, come back into converted code when they jump.
- `CharToOemW` and `OemToCharW` go between wide letters and letters of one byte, as documented.
- 64-bit programs can use Vulkan, through MoltenVK. Fish Folk: Jumpy ran with it in a hidden run; no other game was tried.
- Direct3D 12 has hull and domain shaders, occlusion queries, timestamps and `ExecuteIndirect` with a count. Two Direct3D 11 devices of a program can share pictures.
- Direct3D 8 to 11: a game's pipelines are kept and built at its next start, before they are needed, for fewer pauses. In a test a first picture with a small shader takes 0.26 ms instead of 1.1. In hidden runs of two games the longest pause was shorter at the second start: 115 ms instead of 155 in Need for Speed: Most Wanted, 133 instead of 364 in Silksong. macOS keeps things between runs too, so not all of that is ours.
- 32-bit programs can read films with Media Foundation. `GetGlyphOutline` gives whole outlines.
- More of what large games ask at their start: named events and semaphores, disk space, processor speed, `VerifyVersionInfoW`, `D3DPERF_*`, keyboard layouts and `WIN.INI` in wide letters, `SHDeleteKey`, and printf with its arguments by number in 32-bit programs.
- A 32-bit program can load `advapi32`, `shell32`, `oleaut32`, `shlwapi` and five more by name when it does not import them, as on Windows.

## 0.1.3, 1 January 2027

Real games were played by scripts, in hidden runs. A person has not played them yet.

### Homeport

- **Any Windows game can be added, not only those on a list.** Title, maker and year come from the game itself (`app/own_games.py`). Its page says what the trial run showed, and it stays in the library until you remove it. What cannot run is still refused, with the reason. Another version of a game we know keeps that game's page and saves.
- Unity games from 2018.1 to 2021.1 have a Mono runtime of their own. Hollow Knight (Unity 2020.2) was played into its first room; it is the only game of those years that was run. Games of Unity 2017 and older are refused before anything is built.
- Opening a game's page no longer stops the window. On an M1 Max the longest stop was 390 to 590 ms, and 2 seconds the first time; now it is about 130 ms the first time and under 105 ms later. `app/tests/speed.sh` measures it.
- The settings stay in front of other windows.
- Packages that hold a file and a difference beside it (HDiffPatch's HDIFF13) are unpacked to their end. Before, such a game could come out without its sounds and nothing said so.
- Unpacking may use a quarter of the Mac's memory by itself, at least 4 GB. It was 2 GB, too little for some large packages. A limit that you set stays.
- When a game ends because it wants Steam, its page says so.
- When a trial shows that another DLL is needed, only the C that changed is compiled again: for Silksong one file of 537. The engine calls of a Unity game are listed in 2 to 10 seconds instead of 8 to 61.

### Windows layer

- A key held down in a game no longer opens macOS's menu of accented letters. Convert a game again for it.
- In Unity games before 2021.2, Mono finds the game's plug-ins, and can go on writing code after it looked for one of their functions.

## 0.1.2, third preview, 31 December 2026

Most of this was tried in hidden runs: no visible window, no real sound. Where a real game was looked at, it is named.

### Homeport

- The version stands at the end of the settings. A build that is no release says so, with its commit. How versions and releases are made: [`docs/releasing.md`](docs/releasing.md).
- The licences name the source of balrogg, the GPL program that Homeport's own `fogg` step is made with.
- **Hollow Knight: Silksong** is on the list and needs your copy. In hidden runs it plays its opening film and first rooms, saves, loads and quits, at the display's speed. A person has not played it yet.
- Games made with Unity and Mono are converted, for Unity 2021.3, 2022.3, 6000.0 and 6000.1 ([`docs/unity-mono.md`](docs/unity-mono.md)). Lo-Fi Room, Tiny Kingdom, Untitled Hook Game, Die to Play and 10 Second Mixtape are on the list and need your copy, which is free. The first four play their first minutes in hidden runs; the last shows its title, as the rest is on its makers' server.
- FreeArc packages of FitGirl repacks open, with `farc` and a decoder of our own for the `fogg` step (`app/fogg/`), and so do those with the `prec` step. No program of a package is run.
- A game's setup program is converted with it and gets a "Set up" button, and so are the programs that the game names. Rigs of Rods is set up and reaches its menu with nothing done by hand.
- What an installer puts into Documents or the settings folders comes along and is copied at the first start.
- Making a game again takes along the programs and DLLs it lacked while played.
- Before a game is made, Homeport says that it may use the network, and can keep it off. macOS holds the game to that. Apps made earlier must be converted again for the switch.
- The plug-ins that a Unity game's managed code names are converted with it, and Burst's compiled code.
- Preferences has "Making games": how much memory an unpacking tool may take, and how many processor cores build a game.
- A bonus archive that Homeport cannot open, such as a soundtrack, no longer costs the game.
- The terms of a package are shown before it is opened, and only the player agrees to them.
- Games of up to 64 GB. Copies take no extra room where the disk allows it, and what was unpacked is kept for the next time.
- The Saves tab finds what games keep in Documents, Saved Games and AppData.
- DOS games, arcade files, emulators, Installer VISE and old InstallShield are named in plain words.
- An action for Shortcuts that opens a game. Not tried with macOS yet.
- Homeport has its own `msvcp71.dll`, for games of Visual C++ 2003. Advanced Strategic Command plays its first mission with it.
- **TUMIKI Fighters** and **Chocolate Doom** are on the list. TUMIKI Fighters downloads with one click; Chocolate Doom needs your copy of it and the levels of Freedoom.
- "Convert again" for a game that an earlier Homeport made. The saves are backed up first, and after a failure everything is as it was.
- Time played shows all games together: the total, sessions, days in a row, the longest session and the last 14 days. Games still to add can be drawn in black and white.
- Copies of saves in a folder of your choice, playtime, the frame rate over the game, a limit of pictures a second, and the last games in the menu bar. The last three are off at first.
- After a game ended badly, its page says why in a sentence.
- "Check a game" no longer reports 148 mathematical functions of D3DX as missing for 32-bit games. They were there all along.
- Homeport asks for macOS 15 now, as the games do that it makes. It has only been started on macOS 27 so far; if you try it on an older version, [tell us](https://github.com/KwaminaWhyte/homeport/issues/8). The compiler and the programs that open installers are built from source for it (`kit/third_party/llvm`, `app/unpackers.sh`).
- The app is about a quarter smaller.
- Check a game offers to unpack a copy that is still packed, looks into the DLLs, and refuses what cannot run (.NET, encrypted programs) before anything is built.
- Installers of Inno Setup up to 7.1 open, with an innoextract that Homeport builds itself, and those with a password for each archive.
- DLLs that a game loads by name are found and converted. A game may have a setup program beside it.
- A second program that a game starts in its trial, such as a chess engine or a server, is found and converted too, and so are plug-ins that import from the game's own program.
- The trial of a new game follows a launcher to the game that it starts, and has a temporary folder of its own.
- **Microsoft's own libraries are no longer converted**, because their terms do not allow it. `msvcp140.dll` is replaced by one built from Microsoft's open source. A game that needs another one is told so by name.
- The window compiles for macOS 14, with a plain material where the glass is missing.

### Windows calls

- Menus work by keyboard, open further menus and let a program draw its own lines. The clipboard is shared with the Mac, and edit fields cut, copy, paste and undo.
- Text in the code pages 932, 936, 949, 950, 1250 and 1251. Registry text is kept in Unicode. 8.3 names, and `FormatMessage` with its inserts.
- Palettes and bitmaps of every depth. GDI+ for pictures in 32-bit programs, not yet for lines, shapes or text. `SHFileOperation` for 64-bit programs.
- A program can open a console; its text goes to standard output.
- Threads that wait by spinning no longer hold up those that work.
- Media Foundation reads films for 64-bit programs.
- MCI plays films, MIDI, music files and CD audio, and records and saves. MIDI output is heard.
- GSM 6.10, A-law, mu-law and MP3 sounds through ACM; recording through DirectSound, not tried with a real microphone.
- DirectMusic plays MIDI and wave files for 32-bit programs. DirectInput has effects on a button and effect files.
- Controllers are in the list of raw input devices, with news when one comes or goes. Unity games look there first, and saw none before.
- One thread pool, timer queues, completion ports, and waits that calls can interrupt, for 32-bit and 64-bit games. Programs can be started suspended, and a DLL that is unloaded lets go of the DLLs it needed.
- Crash reporters get function names, call stacks, and lists of modules, threads and the game's own programs.
- Direct3D games keep the shape of their picture in full screen, and games are told the size of the screen below a notch.
- Semaphores, events and the times of pictures work for Direct3D 11, and shader loops with precise sums no longer stop the graphics chip.
- 64-bit programs have the seldom used C library calls: `_mbs*`, `_strdate`, `_searchenv`, `_chdrive`, `fenv.h`, and `_controlfp` with rounding.
- For converted games: `WindowFromPoint`, `DrawFocusRect` ([#1](https://github.com/KwaminaWhyte/homeport/issues/1)), the drawing modes of GDI ([#2](https://github.com/KwaminaWhyte/homeport/issues/2)), `InvertRect`, `SetPixelV`, `PtInRegion` ([#3](https://github.com/KwaminaWhyte/homeport/issues/3)), `ExtFloodFill` and `FloodFill` ([#4](https://github.com/KwaminaWhyte/homeport/issues/4)), `GetDateFormatW` and `GetTimeFormatW` ([#5](https://github.com/KwaminaWhyte/homeport/issues/5)).
- WASAPI, the way Windows Vista and later play sound. Recording is refused.
- The windows for choosing a file, a folder, a color and a font. List views with pictures, tree views with tick boxes, status bars and tool bars.
- Shared memory (`CreateFileMapping` without a file, and by name), and views of files that are the file itself instead of a copy.
- A window that asks for a paint with `RDW_INTERNALPAINT` gets it, which the loop of games made with winit (Rust) waits for. `WS_MAXIMIZE` opens a window maximized.
- 64-bit programs use the kit's own window calls in 35 places that had stand-ins: windows inside windows, brushes with patterns, pointers made by the program, dates.
- `_get_osfhandle` works for every open file. With this and the shared memory, Rigs of Rods reaches its menu.
- Microsoft's old C library (`msvcrt.dll`) and the new one (`ucrtbase.dll`) for 32-bit games.
- A message sent to a window of another thread is handled by that thread, as on Windows, and each thread has a message queue of its own. Before, a thread that never looked at its messages could keep every key and click from the program.
- Pipes and standard handles for a program that a game starts. Arasan, a chess program with its engine in a second program, answers moves.
- Programs that show a web page in their own window work: the page's text is shown, without pictures, links or scripts.
- The Windows Imaging Component reads and writes pictures. Of a file with several pictures it reads the first.
- A launcher shows again after its Direct3D game has closed, and a DLL that is loaded again starts with fresh variables. With these, Orbiter 2024 (32-bit and 64-bit) starts a simulation, goes back to its launch pad and starts another. The 32-bit one flies a ship over the Moon.
- 32-bit games made with MinGW no longer end at the first number they print. OpenArena plays a match.
- 32-bit programs can look for devices, and programs that carry Microsoft's C library in themselves can change their folder. StepMania plays a song.
- A program's DLLs hear that it ends while the kit is still there, which could make a 64-bit game fault as it closed.
- 64-bit programs can ask for a folder and change menus.
- 64-bit games made with SDL keep their window's title. It could show question marks.
- D3DXOF reads and writes the `.x` model files of DirectX. SCP: Containment Breach starts a new game; only its first room was tried.
- Films reach a program's own DirectShow filter, and MPEG-4 films in AVI files play.

### Drawing

- D3DX 9: meshes, skins, `.x` files, frame hierarchies and animation; pictures, shaders and effects from resources; volumes and cubes in files. Tested with programs of our own, no real game yet.
- OpenGL: GLU's tessellator, and letters as solid shapes. DirectDraw: YUV surfaces for films, copies between RGB formats, `DuplicateSurface`.
- **OpenGL** for 32-bit and 64-bit programs ([`docs/opengl.md`](docs/opengl.md)): 2.1 with all older functions, or up to 4.1 without them. TUMIKI Fighters plays with it.
- Direct3D 9 effects, compiled and as text, with sprites, text and lines of D3DX.
- `D3DCompile` for shader models 2 to 5.1, but no geometry, hull or domain shaders. Jumpy, a 64-bit game in Rust with Direct3D 12, plays a round against an AI player with it.
- Direct3D 10 and 12 for 64-bit programs. Direct3D 12 also draws with numbers that lie in a buffer.

### The converter

- 32-bit programs can use SSE4.2, AES, SHA, PCLMULQDQ, BMI, AVX, AVX2 and FMA.
- A 64-bit program that cannot move in memory always starts. macOS sometimes puts something of its own in the place; then the program starts itself over. Visual Pinball X is such a program: with the table that ships with it, balls roll and the flippers follow the keys.
- AVX, AVX2 and FMA for 64-bit programs. Programs made with GCC, Clang, Rust, Go and Delphi are converted, and those packed with UPX. AAAAXY, written in Go, shows its first room.
- Small pieces of code that a program writes while it runs work.
- `convert/` and `tests/` have folders now: [`docs/structure.md`](docs/structure.md) says what is where.

## 0.1.1, second preview, 29 December 2026

Whoever has the first preview should take this one: it mends how installers and archives are opened.

### Safer opening of packages

- The tools that open archives and installers are shut in tighter (`app/confined.py`): they read only the package and the files beside it, start no other program, reach neither the network nor the Finder, and are stopped above 2 GB of memory. Where macOS's sandbox does not work, Homeport refuses to run them. The first preview ran them without it.
- `innoextract` 1.9 can write outside its memory when an installer describes files in GOG's own way. Homeport now tells it to leave that part out.
- An Inno Setup installer no longer gives a game with missing files: `innoextract` 1.9 passes over locked files without a word. Homeport lists the files first and looks for each one afterwards. The installer's password is no longer in the command, where other programs could see it.

### Licences

- Homeport carries the licence texts that the first preview lacked: of Boost, Go, OpenSSL, SQLite, bzip2 and other code inside Python, of cereal inside MoltenVK, and of parts inside LLVM, SDL and unar. The build stops when one is missing (`app/licences.py`).
- Under Preferences, Licences, "Source code" names the exact source of the GPL and LGPL programs in Homeport: go-unarc, unar, 7-Zip and FluidSynth.

### Privacy

- Two parts of the first preview, `unarc` and FluidSynth, held folder names of the Mac that built them. They no longer do, and the app's tests look for such paths in every file.

### The first preview to download

- Homeport carries the licence texts of LLVM, zstd, Capstone, pefile and Python, and no paths of the Mac that built it.

### 64-bit games

- **OpenTTD 16.0 is the first 64-bit game that plays**: its menus, a new map and its saved games. It is on Homeport's list. Put OpenGFX in its `baseset` folder first. So far it was tried without a visible window and without real sound.
- The converter takes 64-bit Windows programs and Homeport makes apps from them, with a runner of their own. Check a game says which Windows calls they still lack.
- Windows, files, threads, DLLs, C++ exceptions, the C library, sockets, DirectDraw, Direct3D 9 and Direct3D 11 work in our own 64-bit test programs. How it is built, and what is missing: [`docs/64-bit.md`](docs/64-bit.md).
- Every 64-bit instruction form that Rosetta knows, AVX2 and FMA included, is checked with random input against it (`tests/windows64/fuzz.py`).

### Sound, films and drawing

- **XAudio2 2.0 to 2.9**, its effects and X3DAudio, for games built from source and for converted 32-bit and 64-bit ones. Tried with our own test programs only. xWMA and XMA sounds are refused, because macOS has no decoder for them.
- Films that a game reads through DirectShow's multimedia streaming draw into its own surface, and sound in MS and IMA ADPCM is unpacked.
- `BitBlt` is 3 to 13 times faster between the usual formats.
- Text in 16-bit pictures has soft edges.

### Windows and the converter

- Property sheets, tabs, sliders, menus that open anywhere, and accelerator tables made by the program.
- A dialog shows above Direct3D's picture, and the game goes on below it when it closes.
- A game that starts DirectDraw again whenever it loses the keyboard no longer goes round for ever.
- 32-bit programs can use SSE4.1, and see that there is `cpuid`.
- Functions that stand right behind a jump table are no longer taken for a part of it (`tests/python/test_tables.py`).
- Homeport no longer calls a program that it failed to read "not a Windows program", nor Explorer's `Thumbs.db` and old documents an installer.

### Direct3D 3 to 7

- 3D games from about 1996 to 2000, which draw through DirectDraw, can now be converted or built from source. This works in our own test programs, which check the pixels, and in one shipped Direct3D 6 game. Reports about others are welcome.
- [D7VK](https://github.com/WinterSnowfall/d7vk) does the drawing, around the kit's own DirectDraw. Our patches add 8-bit textures with palettes and fix colour keys, depth fills and transparent compressed textures.
- DirectDraw has every version of its interfaces, with depth buffers, mipmaps, cube maps and compressed textures.
- 2D games start nothing new: Direct3D comes on only when a game's own files ask for it.

### Fixed for many games

- **Settings are kept.** Programs made with Microsoft's MFC lost every setting, because `HKEY_CURRENT_USER\Software` was not there. It always is now, as on Windows.
- **Keys are heard.** Keyboard, mouse and message hooks are called; they were accepted before and never ran. A key tapped between two slow pictures is no longer missed.
- **Faster.** x87 sums stay in variables, Direct3D memory that a game maps is shared instead of copied, and calls through pointers find their function sooner.
- **Looking around does not stop** at the edge of the screen in games that read the mouse through raw input and hide the cursor. They get the mouse's own movement, without the Mac's acceleration.
- **The Mac rests while a game waits.** Loops that go round and round no longer keep a whole core busy.
- **Seven kinds of wrong translation fixed**, among them 16-bit pushes and pops, rotates in memory, and the precision of sines and logarithms.
- **No crash on the way out** when a game quits just as a sound finishes.
- Converted games have about 10% less machine code and compile 10 to 13% faster.
- Make a game's app again to get these.

### New

- **Steering wheels**: steering, gas, brake and clutch each have an axis of their own, and force feedback pushes the wheel. Tried with made-up wheels only so far. The pedal table comes from InputConfig (MIT).
- **Raw mouse and keyboard input**, mouse buttons 4 and 5, the sideways wheel, the old joystick calls of winmm, and DirectInput action mapping.
- **Check my Mac** says in plain words what Homeport needs and whether this Mac has it. In the Terminal: `Homeport --check-mac [--json]`.
- **Games that stop answering** write down what each of their threads waits for. Activity shows it.
- **How does it run?** Rate a game you made. Homeport opens a filled-in form on GitHub, which you read and send. Homeport sends nothing itself. `tools/games_list/` makes a page from those reports; it is based on NivoVK (Apache-2.0) and is not online yet.
- **For developers**: every test run compares thousands of converted instructions with Rosetta (`tests/windows/fuzz.py`), and `tests/python/same_code.py` says whether a converter change alters the C of the free games. The method comes from Recomp-Framework and PS4Recomp.
- **Films** through DirectShow, decoded by macOS and drawn in the game's window.
- **Homeport opens packages**: archives, installers and disc images, layer by layer, with free tools that come inside the app. They run in a sandbox without a network where macOS allows it, and nothing from a package is run. A password is used only when the package's own text or you give it.
- **Microsoft's Visual C++ 2005 to 2010 libraries** are taken out of a `vcredist_x86.exe` beside a game that came without them.
- **Converter**: fibers and fiber-local storage, Windows memory pages with their protection, guard pages and stack overflow, vectored exception handlers, a CONTEXT that handlers can change, COM objects that a game wrote itself, Miles sound plug-ins, `fnsave` and `frstor`, `ToAscii`, `GetMapMode`.
- **Check a game** counts only what a game cannot do without, names what locks a game, and says which steps lead to it.
- The cat has three new moods.
- `--clock virtual` counts a sixtieth of a second for each Direct3D picture, and a loop that waits for another thread without a wait ends.

### Earlier, since 0.1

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
