# Building

You need an Apple Silicon Mac, Xcode, and [Homebrew](https://brew.sh).

```sh
brew install cmake ninja meson glslang pkgconf sdl3 fluid-synth xz zstd uv llvm@22 lld@22
python3 -m venv .venv && .venv/bin/pip install -r convert/requirements.txt
```

## The kit, the converter and the games

```sh
export PKG_CONFIG_PATH=/opt/homebrew/opt/readline/lib/pkgconfig   # FluidSynth asks for readline
bash games/skifree/fetch.sh                                       # any game you want, from games/
cmake -G Ninja -B build -DKIT_CONVERT_PYTHON=$PWD/.venv/bin/python
ninja -C build
ctest --test-dir build --output-on-failure
build/bin/skifree/skifree
```

A game whose source is not fetched is skipped. After fetching another one, run the `cmake` line again.

## Direct3D

Needed for Direct3D games and for Homeport. Without it, those tests are left out. The last line needs `brew install autoconf automake libtool`.

```sh
bash kit/third_party/dxvk/fetch.sh  && bash kit/third_party/dxvk/build.sh    # Direct3D 8 to 11
bash kit/third_party/d7vk/fetch.sh  && bash kit/third_party/d7vk/build.sh    # Direct3D 3 to 7, after the line above
bash kit/third_party/d3d12/fetch.sh && bash kit/third_party/d3d12/build.sh   # Direct3D 12, after the first line
bash kit/third_party/cpp/fetch.sh && bash kit/third_party/cpp/build.sh       # the C++ libraries msvcp140.dll and msvcp71.dll
bash kit/third_party/mono/fetch.sh && bash kit/third_party/mono/build.sh     # Unity's Mono, for Homeport and Unity games
```

Then run the `cmake` line again.

## Homeport

This needs Direct3D from above and a current Xcode. The programs that open installers and archives are fetched and built by the script, but for 7-Zip.

```sh
brew install go rust sevenzip
mkdir -p build && app/build.sh build .venv/bin/python
app/tests/run.sh build/Homeport.app games/skifree/ski32.exe
open build/Homeport.app
```

The app is signed for your own Mac only. It carries Homebrew's compiler, which runs on the macOS that Homebrew built it for, and says so to macOS. For an app that runs on macOS 15 and later, build the compiler first. It takes most of an hour and about 3 GB of disk:

```sh
bash kit/third_party/llvm/fetch.sh && bash kit/third_party/llvm/build.sh
```

## Running a game without a window

Every game takes these options, so it can be tested by a script:

```sh
SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy HOME=$(mktemp -d) build/bin/skifree/skifree \
    --hold 1000:Down:2000 --shot 3000:picture.png --quit 4000
```

| Option | What it does |
| --- | --- |
| `--press <ms>:<key>` | Press a key |
| `--hold <ms>:<key>:<duration>` | Hold a key |
| `--mouse <ms>:<x>,<y>` | Move the mouse; the key `Mouse` is its left button |
| `--wheel <ms>:<notches>` | Turn the wheel |
| `--size <ms>:<w>,<h>` | Change the window's size |
| `--shot <ms>:<file.png>` | Save a picture |
| `--quit <ms>` | Quit |
| `--clock virtual` | Time moves only while the game waits, so the same input gives the same pictures |

All of them are in `kit/src/window/kit.h`.

## Finding a problem

| Tool | What it shows |
| --- | --- |
| `GUEST_TRACE=1` | every Windows call a converted game makes, and at a fault in a 32-bit one the registers and the top of the stack. In a made app: `GUEST_TRACE=1 "The Game.app/Contents/MacOS/<the program in there>" 2> trace.txt` |
| `KIT_TRACE=/tmp/game.log` | keys, slow frames and sound |
| `convert/survey.py game.exe` | what a program needs, without running it |
| `tests/python/compare_runs.py` | whether two builds of a game draw the same pictures |
| `tests/python/same_code.py` | whether a converter change alters the C of the free games |
| `kit-log.txt`, beside a game's saves | what each thread waited for when a game showed nothing for ten seconds |
| `-DKIT_SANITIZE=address,undefined`, in a second build folder | memory errors |
