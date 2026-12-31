# Where things are

| Folder | What is in it |
| --- | --- |
| `kit/src/` | Windows for the Mac, one folder for each part: files and threads (`platform/posix`), windows, drawing (`compat`), sound, input, each Direct3D |
| `kit/cmake/` | How a game is added (`kit_add_game`), a program converted (`kit_convert_game`), and a Direct3D switched on |
| `kit/third_party/` | DXVK, D7VK, the shader translator, the C++ library, the compiler and Unity's Mono runtime: how each is fetched, patched and built |
| `convert/` | Turns a Windows program into C and gives it its Windows calls, see below |
| `app/` | Homeport: `window/` (Swift), the Python that makes a game's app, `games/` (recipes), `runner/`, `tests/`, `fogg/` (the fogg CLS plug-in for farc), and what is packed (`parts.sh`) |
| `games/` | Free games as tests: how the source is fetched, built and played. The source itself is never committed |
| `tests/` | See below |
| `app/release.sh` | Checks, builds and publishes a release of Homeport: [`releasing.md`](releasing.md) |
| `site/` | The website. `publish.sh` tests it, writes the newest release into it and puts it on GitHub Pages |
| `tools/` | The public list of games, and the damage test of installers |
| `docs/` | How the larger parts work |

## `convert/`

At the top is what a person calls: `convert.py`, `convert64.py` (called by the first for 64-bit programs) and `survey.py`.

| Folder | What is in it | Compiled for |
| --- | --- | --- |
| `translate/` | The Python modules behind those three: reading programs, x86 to C | |
| `runtime/` | The 32-bit machine: memory, processor, interpreter with the script that writes its lists, threads, exceptions | 32 bits |
| `runtime64/` | The same for 64 bits | 64 bits |
| `bridge/` | Windows calls of 32-bit programs, handed to the kit | 32 bits |
| `bridge64/` | The same for 64 bits, with its lists (`*.inc`) and the two scripts that write them | 64 bits |
| `shaders/` | Compilers for HLSL, effects and shader assembly | 32 bits |
| `unity/` | Reads .NET metadata and writes the per-game icalls of Unity Mono games | |
| `shared/` | What both sizes compile or read | both |

- The folder decides for which size a `.c` or `.cpp` file is compiled (`kit_convert_support` in `kit/cmake/kit_add_game.cmake`).
  No list has to be changed for a new file.
- 64-bit programs get the files of `shaders/`, and a few of the 32-bit ones, through a file of theirs that includes them, such as
  `bridge64/hlsl_shared64.cpp`.
- Files include each other by their plain name, so no two headers in these folders may have the same name, nor that of a Windows header.
- The names of 64-bit files keep their 64: it tells them apart in messages and in the debugger.
- Homeport carries the Python and the few headers that the generated C needs in one flat folder (`app/parts.sh`).

## `tests/`

| Folder | What is in it |
| --- | --- |
| `kit/` | C and C++ programs built on the kit. Each `.c` or `.cpp` file is one test, found by itself |
| `graphics/` | Pixel tests of Direct3D 7 to 12, one folder each |
| `windows/` | Windows programs for 32 bits, built with llvm and converted. `imports/` has the calls of each DLL, `modules/` a program with many DLLs |
| `windows64/` | The same for 64 bits |
| `cpp/` | Windows programs in both sizes that use our own C++ library (`kit/third_party/cpp`) |
| `python/` | Tests of the converter and of Homeport's Python. Two files there are tools and no tests: `compare_runs.py` plays two builds of a game and compares the pictures, `same_code.py` compares the C of two versions of the converter |

A new Python test is added to `CMakeLists.txt`, a new Windows program to the one in its folder.
