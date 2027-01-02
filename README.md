<div align="center">

<img src="docs/images/logo.png" width="148" alt="Homeport's logo: a black cat looking out of a porthole">

# Homeport

**Turn your own copy of an old Windows game into a real Mac app.**<br>
No Wine, no emulator, no Rosetta, no virtual machine. Bring your own copy: there are no games here.

[![Licence: AGPL-3.0](https://img.shields.io/badge/licence-AGPL--3.0-7a1fd1)](LICENSE)
![Apple Silicon](https://img.shields.io/badge/Mac-Apple%20Silicon-ff2d55)
[![Contributions welcome](https://img.shields.io/badge/contributions-welcome-ff7a30)](CONTRIBUTING.md)

**[Website](https://kwaminawhyte.github.io/homeport/)** · [What works](#what-works) · [Try it](#try-it) · [How it works](docs/how-it-works.md) · [Contribute](CONTRIBUTING.md) · [Roadmap](ROADMAP.md)

<img src="docs/images/game.webp" width="860" alt="Homeport showing Cave Story, ready to play, with its keys">

</div>

Homeport reads a Windows `.exe`, translates its machine code to C, and compiles that for Apple Silicon. The Windows calls the game makes go to a Windows layer written for the Mac. What comes out is an ordinary app in your Applications folder.

Apple has said that macOS 27 is the last version with all of Rosetta 2. Wine-based tools on Apple Silicon run Windows games through it. The apps Homeport makes run no Intel code, so they do not need it.

> [!NOTE]
> Homeport is young. Give it any Windows game you own: it makes an app if it can, and says what is missing if it can't. Expect many games not to run yet. Twelve were tried before and come with their keys and notes, and four of those download with one click. If you like old games, compilers or graphics, this is a good time to join in.

## What works

| Game | Made from | Uses |
| --- | --- | --- |
| [Cave Story](games/cavestory/NOTES.md), only the beginning tested | its `.exe` (the source was never published) | DirectDraw, DirectSound, DirectInput |
| [SkiFree](games/skifree/NOTES.md) | its `.exe`, and from source | GDI |
| [Murk](games/murk/NOTES.md) | its `.exe`, and from source | DirectDraw, DirectSound, MFC |
| [Allegiance](games/allegiance/NOTES.md) | source, about 240,000 lines | Direct3D 9, DirectInput 8, 3D sound |
| [TUMIKI Fighters](http://www.asahi-net.or.jp/~cs8k-cyu/windows/tf_e.html), only the start tested | its `.exe` | OpenGL, SDL |
| [OpenTTD](https://www.openttd.org) | its 64-bit `.exe` | GDI |
| [Chocolate Doom](https://www.chocolate-doom.org), its first level tested | its 64-bit `.exe` | SDL2 |
| [Hollow Knight: Silksong](#hollow-knight-silksong), its first rooms tested | its 64-bit Unity files | Direct3D 11, Unity's Mono |
| Hollow Knight, its first room tested ([`docs/unity-mono.md`](docs/unity-mono.md)) | its 64-bit Unity files, without a recipe | Direct3D 11, Unity's Mono |
| Lo-Fi Room, Tiny Kingdom, Untitled Hook Game, Die to Play: the first minutes of each; 10 Second Mixtape: its title screen ([`docs/unity-mono.md`](docs/unity-mono.md)) | their 64-bit Unity files | Direct3D 11, Unity's Mono |
| [Tetris](games/tetris/NOTES.md), [Duel](games/duel/NOTES.md), [Soccer](games/soccer/NOTES.md), [Crate](games/crate/NOTES.md), [Platformer](games/platformer/NOTES.md), [Space Invaders 3D](games/space-invaders-3d/NOTES.md) | source | GDI |

More games, and how far each one got: [`docs/games-tried.md`](docs/games-tried.md).

For SkiFree and Murk, a test plays the converted `.exe` and the source build with the same input and compares the pictures.

| | State |
| --- | --- |
| x86 code: integer, x87, MMX, SSE to SSE4.2, AES, SHA, AVX, AVX2, FMA | Works; checked with random numbers against Rosetta |
| Windows, dialogs, menus, GDI, files, registry, shell, threads, fibers, hooks, exceptions, memory protection, COM | Works, with gaps |
| DLLs shipped with a game, Miles sound plug-ins | Works |
| Microsoft's own libraries beside a game | Not converted, as their terms do not allow it. The C libraries, `msvcp71.dll`, `msvcp140.dll` and `vcomp90.dll` have our own versions, `msvcp90.dll` and `mfc71.dll` in part; the other years of C++ and MFC not yet |
| Archives, installers and disc images | Homeport opens many kinds itself, and runs nothing from them |
| DirectSound, WASAPI, MIDI, waveOut, waveIn, MCI, DirectMusic (32-bit), Winsock | Works; microphone capture untested |
| DirectInput, XInput, raw mouse and keyboard input, old joystick calls | Works in tests; real controllers not tried yet. DualShock 4 and DualSense buttons follow Windows' order in DirectInput and the old joystick calls |
| Steering wheels and force feedback | Works in tests with made-up wheels. Have a real one? [Tell us how it goes](https://github.com/KwaminaWhyte/homeport/issues/new?template=game.yml) |
| A panel over a game | Command-Shift-F shows the frame rate, then a panel with picture times, processor, graphics chip, memory, disk and what Direct3D draws. Tried in hidden runs and in a window off the screen; no person has looked at it while playing |
| DirectShow | Plays films; no filters of a game's own |
| DirectDraw | Works for 2D |
| Direct3D 8, 9, 10, 11 | Works in tests and some games (no game with 10 yet), through [DXVK](https://github.com/doitsujin/dxvk) and [MoltenVK](https://github.com/KhronosGroup/MoltenVK) |
| Direct3D 9 extras: D3DX9 maths, shaders, effects, textures, sprites, text | Works in tests, with meshes, animation and `.x` files; no real game with those tried yet |
| Direct3D 12 | Early, on a layer of our own: one game played a round. No geometry shaders or ray tracing |
| Vulkan | New, for 64-bit games: one game ran, without a visible window |
| Direct3D 3 to 7 | New: works in tests and one shipped Direct3D 6 game, through [D7VK](https://github.com/WinterSnowfall/d7vk) |
| XAudio2 and X3DAudio | New: works in tests, no real game tried yet; no xWMA or XMA sounds |
| OpenGL | New: up to 2.1 with all older functions, or 4.1 without them; tried without a visible window ([`docs/opengl.md`](docs/opengl.md)) |
| 64-bit games | New: OpenTTD 16.0 and Chocolate Doom 3.1.1 play, tried without a visible window or real sound; see [`docs/64-bit.md`](docs/64-bit.md) |
| Unity games with Mono | New: 64-bit games of Unity 2021.3, 2022.3, 6000.0 and 6000.1, tried without a visible window ([`docs/unity-mono.md`](docs/unity-mono.md)). Unity games with IL2CPP: not tried |
| Copy protection and anti-cheat | Never. Homeport does not get round them |

## Try it

**[Download the preview](https://github.com/KwaminaWhyte/homeport/releases)**, or look at [its website](https://kwaminawhyte.github.io/homeport/) first. You need an Apple Silicon Mac with macOS 15 or later, and nothing else. Homeport 0.1.4 also ran on macOS 15.6.1 in a virtual Mac; the later versions and the games they made have been tried on macOS 27 only. [What changed in each version](CHANGELOG.md)

The preview is not signed with an Apple developer certificate, so macOS stops it the first time. Open it once, then go to System Settings > Privacy & Security and click Open Anyway.

### Build it yourself

You need Xcode and [Homebrew](https://brew.sh).

```sh
brew install cmake ninja meson glslang pkgconf sdl3 fluid-synth xz zstd uv llvm@22 lld@22
brew install go rust autoconf automake libtool sevenzip   # for Homeport: what opens installers and archives, and Unity's Mono
git clone https://github.com/KwaminaWhyte/homeport && cd homeport
python3 -m venv .venv && .venv/bin/pip install -r convert/requirements.txt

# Once: the Direct3D libraries, the C++ library and Unity's Mono
bash kit/third_party/dxvk/fetch.sh && bash kit/third_party/dxvk/build.sh
bash kit/third_party/d7vk/fetch.sh && bash kit/third_party/d7vk/build.sh
bash kit/third_party/d3d12/fetch.sh && bash kit/third_party/d3d12/build.sh
bash kit/third_party/cpp/fetch.sh && bash kit/third_party/cpp/build.sh
bash kit/third_party/mono/fetch.sh && bash kit/third_party/mono/build.sh   # for Unity games

mkdir -p build && app/build.sh build .venv/bin/python
open build/Homeport.app
```

<p align="center">
<img src="docs/images/library.webp" width="49%" alt="The library, with Cave Story, Murk and SkiFree">
<img src="docs/images/making.webp" width="49%" alt="Homeport making Murk; the porthole shows how far it is">
</p>

Then pick a game and let Homeport download it, or drop in the copy you have. Cave Story, SkiFree, Murk and TUMIKI Fighters are given away by their makers or publishers.

Only want one game from the command line, without the app or Direct3D?

```sh
export PKG_CONFIG_PATH=/opt/homebrew/opt/readline/lib/pkgconfig
bash games/cavestory/fetch.sh
cmake -G Ninja -B build -DKIT_CONVERT_PYTHON=$PWD/.venv/bin/python && ninja -C build cavestory
build/bin/cavestory/cavestory
```

More in [docs/building.md](docs/building.md).

## Will my game work?

Add it, and Homeport tries. To know first, drop it on **Check a game**. Homeport reads it without running it and says what it needs and what is missing. If the game is still inside archives, an installer or a disc image, press **Unpack and add it**: Homeport opens many of them by itself. A game with copy protection is reported as locked. The same from the command line:

```sh
.venv/bin/python convert/survey.py path/to/game.exe
```

<img src="docs/images/check.webp" width="760" alt="Check a game: what a program needs, and what Homeport has">

Then press **Copy report** and [tell us about it](https://github.com/KwaminaWhyte/homeport/issues/new?template=game.yml). Those reports decide what gets built next.

Not sure your Mac has what Homeport needs? **Check my Mac** says so in plain words. And once a game is made, **How does it run?** fills in a report for others, which you read and send yourself.

## Hollow Knight: Silksong

![The title menu of Hollow Knight: Silksong, made by Homeport](docs/silksong.png)

Homeport makes a Mac app of your Windows copy (Unity 6000.0.61f1, 64-bit): of its folder, or of a FitGirl repack, whose archives it opens without running anything in them. In hidden test runs the game shows its opening film with sound, starts a new game, plays the first rooms with keys or a scripted controller, saves, loads and quits. Later parts, a real controller and long play by a person are not tested yet.

The game has a Mac version of its own, which is the better choice if you only want to play it. Homeport uses it to learn how to run games made with Unity.

## How it fits together

| Folder | What it is |
| --- | --- |
| [`convert/`](convert) | Translates a Windows `.exe` to C, and passes its Windows calls on |
| [`kit/`](kit) | The Windows layer: windows, drawing, sound, input, files, threads, Direct3D |
| [`app/`](app) | Homeport, the Mac app, in SwiftUI |
| [`games/`](games) | Games it is tested with: where to fetch each one, and what it needed. No game files |
| [`tests/`](tests) | Tests, among them Windows programs that are converted and run like games |

Fixes go in the kit or the converter, never in a game, and the kit never checks which game is running. So each game that works helps the next one. The longer story is in [docs/how-it-works.md](docs/how-it-works.md).

## Similar projects

Homeport is one approach among several. If you want to play a certain game today, one of these may be the better choice.

| Project | How it runs a game |
| --- | --- |
| [CrossOver](https://www.codeweavers.com/crossover), [Sikarugir](https://github.com/Sikarugir-App/Sikarugir), [Porting Kit](https://www.portingkit.com) | Wine. Runs far more games than Homeport |
| [retrowin32](https://github.com/evmar/retrowin32) | Emulates Windows and its processor |
| [Recomp-Framework](https://github.com/NightSightProductions/Recomp-Framework) | Recompiles 64-bit and 32-bit Windows games, a project for each game. For developers |
| [N64Recomp](https://github.com/N64Recomp/N64Recomp) | The same idea as Homeport, for Nintendo 64 games |
| [pcrecomp](https://github.com/sp00nznet/pcrecomp), [XRC](https://github.com/ps4star/XRC) | Recompile PC programs, as toolkits for developers |

## Contributing

You do not need to know x86 to help. Trying a game, writing down what happened, or fixing one missing Windows call are all useful. Start with [CONTRIBUTING.md](CONTRIBUTING.md) and the [good first issues](https://github.com/KwaminaWhyte/homeport/labels/good%20first%20issue).

## Games and the law

- Bring your own copy. This repository holds no games, and please never add or link to one that is not given away by its owner.
- A converted game is still the owner's work. Keep it for yourself; do not share the app or the generated code.
- Homeport does not remove copy protection.
- Game names belong to their owners, who have nothing to do with this project.

## Credits

The Windows layer began as the one in [rr95](https://github.com/xzyxzy/rr95), a source port of Road Rash, and has been changed a great deal since. Homeport also stands on [DXVK](https://github.com/doitsujin/dxvk), [MoltenVK](https://github.com/KhronosGroup/MoltenVK), [dxil-spirv](https://github.com/HansKristian-Work/dxil-spirv), [SDL](https://github.com/libsdl-org/SDL), [FluidSynth](https://github.com/FluidSynth/fluidsynth), [Capstone](https://github.com/capstone-engine/capstone), [pefile](https://github.com/erocarrera/pefile), [LLVM](https://llvm.org) and the [Liberation fonts](https://github.com/liberationfonts/liberation-fonts).

Code also comes from:

- [D7VK](https://github.com/WinterSnowfall/d7vk) (zlib): draws Direct3D 3 to 7. It is fetched and changed by the patches in [`kit/third_party/d7vk/`](kit/third_party/d7vk), and its licence is in every app made with it.
- [Microsoft's STL](https://github.com/microsoft/STL) (Apache-2.0 with LLVM exception): the source of the C++ library `msvcp140.dll`, which Homeport builds itself. It is fetched and changed by the patches in [`kit/third_party/cpp/`](kit/third_party/cpp).
- [Unity's Mono](https://github.com/Unity-Technologies/mono) (LGPL-2.1, with parts under MIT and BSD): runs the managed code of Unity games. It is fetched and changed by the patches in [`kit/third_party/mono/`](kit/third_party/mono).
- [farc](https://github.com/Enn3Developer/farc) (MIT or Apache-2.0), [go-unarc](https://github.com/n0madic/go-unarc) (GPL-2.0) and [balrogg](https://github.com/iczelia/balrogg) (GPL-3.0): open FreeArc packages. Our changes are in [`app/farc/`](app/farc), [`app/prec/`](app/prec) and [`app/fogg/`](app/fogg).
- [NivoVK](https://github.com/nivogli/nivovk) (Apache-2.0): the builder of the list of how games run, in [`tools/games_list/`](tools/games_list) with its licence and notice.
- [InputConfig](https://github.com/ryleighnewman/InputConfig) (MIT): which bytes hold the pedals of old Logitech wheels, in [`kit/src/dinput/old_pedals.h`](kit/src/dinput/old_pedals.h) with its licence.

Ideas, but no code, come from [Recomp-Framework](https://github.com/NightSightProductions/Recomp-Framework) (checking the converter against a real processor, leaving out unread flags), [PS4Recomp](https://github.com/computerguy526/PS4Recomp) (writing down what a stopped game waits for, resting while a game waits), [nps5launcher](https://github.com/computerguy526/nps5launcher) (Check my Mac), [MojoShader](https://github.com/icculus/mojoshader) (how a compiled Direct3D 9 effect is laid out), [BPRecomp](https://github.com/miloshimself/BPRecomp) (which tables hold no pointers, names of threads), [IndianaJones-TGC-Recomp](https://github.com/yoshisuga/IndianaJones-TGC-Recomp) (large blocks of memory begin as zeros), [tt-decomp](https://github.com/OZORDI/tt-decomp) (the same depth from every shader) and [coretrigger](https://github.com/ghostwireUS/coretrigger) (what macOS wants to be told about a device).

## Licence

[AGPL-3.0](LICENSE), like rr95. If you share a changed Homeport, share its source too. The Liberation fonts have [their own licence](kit/assets/FONTS/LICENSE-Liberation.txt).
