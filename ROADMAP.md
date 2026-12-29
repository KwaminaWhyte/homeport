# Roadmap

The aim: old Windows games run on a Mac from the copy you own, as Mac apps, and keep running when Rosetta is gone. What one game needs goes into the kit or the converter, so the next game has it too.

Want to take one? Say so in its issue, or open one.

## Now

- [ ] A download, signed and notarised, so nobody has to build Homeport first
- [ ] More free games in Homeport's list
- [x] Recipes for games that come with DLLs of their own: `modules`, `args`, directory globs and a validated schema, described in [`app/README.md`](app/README.md)
- [x] Recorded sound through `waveOut`, and MCI waveaudio, with `MCI_NOTIFY`
- [ ] Films through MCI (AVI or digital video) and recording through `waveIn` with a real microphone
- [ ] Keep a Direct3D picture's shape when the game fills the screen
- [x] Open archives, installers and disc images, layer by layer, without running anything in them
- [x] A builder for a public list of how games run, from reports that players send ([`tools/games_list/`](tools/games_list))
- [ ] Put that list online
- [x] "Check my Mac": what is missing to make a game, in plain words
- [x] When a game shows nothing for ten seconds, write down what each of its threads waits for
- [ ] More repack shapes recognised: Inno compiled code, Advanced Installer payload tables, multi-part layouts

## Next

- [x] Direct3D 3 to 7, for 3D games from about 1996 to 2000
- [ ] Try more games with Direct3D 3 to 7, in a window and full screen. One Direct3D 6 game plays; none with Direct3D 7 was tried
- [ ] OpenGL 1.x and 2.1
- [ ] The rest of D3DX9 (mesh, effects, animation), and effects and shaders for Direct3D 10
- [x] Films through DirectShow
- [x] XAudio2 2.0 to 2.9, its effects and X3DAudio
- [ ] Try a real game with XAudio2; Bink and Miles audio callbacks
- [x] 64-bit programs: the converter, the runner and the first game, OpenTTD ([`docs/64-bit.md`](docs/64-bit.md))
- [ ] More 64-bit games: SDL2 ones such as Chocolate Doom, then Direct3D 11
- [ ] AVX for 64-bit programs: it is translated and checked, but not offered to them yet
- [ ] The rest of the 64-bit bridge: Direct3D 3 to 8, 10 and 12, and the shader compilers
- [x] Fibers, hooks, vectored exception handlers and memory protection
- [ ] Thread pools, timer queues and process lists
- [ ] A compiler built for older versions, so that Homeport itself runs before macOS 27
- [x] Raw mouse and keyboard input, for shooters from about 2003 on
- [x] Wheels: each pedal on its own axis, and effects that push back
- [x] The old joystick calls of winmm, and DirectInput action mapping
- [ ] Try real controllers and wheels: so far their code has only met simulated ones
- [x] Rest while a game waits in a loop, so that it does not keep a core busy
- [x] A fuzzer that compares converted instructions with an x86 processor
- [ ] The same for x87 rounding modes, exception bits and state saves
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
