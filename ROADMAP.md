# Roadmap

The aim: old Windows games run on a Mac from the copy you own, as Mac apps, and keep running when Rosetta is gone. What one game needs goes into the kit or the converter, so the next game has it too.

Want to take one? Say so in its issue, or open one.

## Now

- [ ] A download, signed and notarised, so nobody has to build Homeport first
- [x] Any Windows game without a recipe: Homeport makes it and keeps it in the library (`app/own_games.py`)
- [ ] More free games with recipes
- [x] Recipes for games that come with DLLs of their own: `modules`, `args`, directory globs and a validated schema, described in [`app/README.md`](app/README.md)
- [x] Recorded sound through `waveOut`, and MCI waveaudio, with `MCI_NOTIFY`
- [x] Films through MCI (AVI or digital video)
- [ ] Recording through `waveIn` with a real microphone
- [x] Keep a Direct3D picture's shape when the game fills the screen
- [x] Open archives, installers and disc images, layer by layer, without running anything in them
- [x] A builder for a public list of how games run, from reports that players send ([`tools/games_list/`](tools/games_list))
- [ ] Put that list online
- [x] "Check my Mac": what is missing to make a game, in plain words
- [x] When a game shows nothing for ten seconds, write down what each of its threads waits for
- [ ] More repack shapes recognised: Inno compiled code, Advanced Installer payload tables, multi-part layouts

## Next

- [x] Direct3D 3 to 7, for 3D games from about 1996 to 2000
- [ ] Try more games with Direct3D 3 to 7, in a window and full screen. One Direct3D 6 game plays; none with Direct3D 7 was tried
- [x] OpenGL, up to 2.1 with all older functions or 4.1 without them ([`docs/opengl.md`](docs/opengl.md))
- [ ] An OpenGL game in a real window
- [x] Effects of Direct3D 9, and shaders for Direct3D 10 to 12
- [x] Meshes and animation of D3DX9
- [ ] A real game that uses them; effects of Direct3D 10
- [x] Films through DirectShow
- [x] XAudio2 2.0 to 2.9, its effects and X3DAudio
- [ ] Try a real game with XAudio2; Bink and Miles audio callbacks
- [x] 64-bit programs: the converter, the runner and the first game, OpenTTD ([`docs/64-bit.md`](docs/64-bit.md))
- [x] Chocolate Doom, with SDL2, and AVX for 64-bit programs
- [x] Direct3D 10 and 12 and the shader compilers for 64-bit programs
- [x] A 64-bit game with Direct3D 11: Hollow Knight: Silksong, in hidden runs
- [ ] More 64-bit games with Direct3D 12: one played a round. Geometry shaders and ray tracing
- [x] Vulkan for 64-bit programs
- [ ] Try more than one game with it, in a window
- [x] Unity games with Mono, for Unity 2021.3, 2022.3, 6000.0 and 6000.1 ([`docs/unity-mono.md`](docs/unity-mono.md))
- [x] Unity 2018.1 to 2021.1, run with one game of 2020.2
- [ ] Other versions of Unity: 2017 and older, 6000.3, 6000.5 and later
- [ ] The Mono runtimes for Unity 2021.3, 2022.3 and 6000.0 give a game a wrong list of its process's modules ([why](kit/third_party/mono/NOTES.md))
- [x] Fibers, hooks, vectored exception handlers and memory protection
- [x] Thread pools, timer queues and process lists
- [x] A window that compiles for macOS 14
- [x] A compiler and unpackers built for older versions of macOS
- [x] Homeport started and tried on macOS 15 ([#8](https://github.com/KwaminaWhyte/homeport/issues/8)): 0.1.4 made SkiFree on macOS 15.6.1, in a virtual Mac
- [ ] Our own versions of more of Microsoft's libraries: `msvcp140.dll`, `msvcp71.dll` and `vcomp90.dll` are there, `msvcp90.dll` and `mfc71.dll` in part; `mfc80.dll`, `mfc90.dll` and other years are not
- [x] Pipelines of Direct3D 8 to 11 built before they are drawn, for fewer pauses
- [ ] Measure that in a real game
- [x] A panel over a game: times of pictures, processor, graphics chip, memory, disk, and what Direct3D draws
- [ ] Look at the panel over real games while they are played, in a window and in full screen, also on an M1
- [ ] Pipes between programs
- [x] Second programs that a game starts only later, and setup programs that have to run first
- [x] Raw mouse and keyboard input, for shooters from about 2003 on
- [x] Wheels: each pedal on its own axis, and effects that push back
- [x] The old joystick calls of winmm, and DirectInput action mapping
- [ ] Try real controllers and wheels: so far their code has only met simulated ones
- [x] Rest while a game waits in a loop, so that it does not keep a core busy
- [x] A fuzzer that compares converted instructions with Rosetta
- [x] The same for state saves and NaN payloads
- [ ] x87 rounding modes and exception bits
- [ ] Run the programs in `tests/windows/` on a real Windows PC and compare each line

## Later

- [ ] Try [KosmicKrisp](https://docs.mesa3d.org/drivers/kosmickrisp.html) beside MoltenVK
- [ ] Geometry shaders, which Metal does not have
- [ ] Threads that use more than one core
- [ ] x87 sums in 80 bits
- [ ] Linux. Parts of the kit already have a Linux side; nobody has built it lately

## Not planned

- Getting round copy protection or anti-cheat
- Running the Windows program itself, or any Windows file from Microsoft
