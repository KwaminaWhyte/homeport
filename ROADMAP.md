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
- [ ] Automatic peeling of repack installers: Homeport already names the layers and the free tool for each step
- [ ] More repack shapes recognised: Inno compiled code, Advanced Installer payload tables, multi-part layouts

## Next

- [ ] Direct3D 5 to 7, for 3D games from about 1997 to 2000
- [ ] OpenGL 1.x and 2.1
- [ ] The rest of D3DX9 (mesh, effects, animation), and effects and shaders for Direct3D 10
- [ ] XAudio 2, DirectShow, and Bink and Miles audio and video callbacks
- [ ] Launcher and process environment: fibres, thread pools, process lists, thread-pool TLS sharing
- [ ] Exception handling edges and memory protection
- [ ] A compiler built for older versions, so that Homeport itself runs before macOS 27
- [ ] Try controllers and wheels that push back: so far their code has only met simulated ones
- [ ] Run the programs in `tests/windows/` on a real Windows PC and compare each line

## Later

- [ ] 64-bit games
- [ ] Geometry shaders, which Metal does not have
- [ ] Threads that use more than one core
- [ ] x87 sums in 80 bits
- [ ] Linux. Parts of the kit already have a Linux side; nobody has built it lately

## Not planned

- Getting round copy protection or anti-cheat
- Running the Windows program itself, or any Windows file from Microsoft
