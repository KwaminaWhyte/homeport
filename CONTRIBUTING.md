# Contributing to Homeport

Thank you for looking. Questions and half-finished ideas are welcome in [Discussions](https://github.com/KwaminaWhyte/homeport/discussions).

## Ways to help

| You | Try this |
| --- | --- |
| have old games | Run **Check a game** on one and [send what it says](https://github.com/KwaminaWhyte/homeport/issues/new?template=game.yml) |
| know C or C++ | Add a missing Windows call: see [below](#adding-a-missing-windows-call) |
| know Swift | Work on the app in `app/window/` |
| know compilers | The translator, `convert/*_to_c.py`, or 64-bit support |
| know graphics | OpenGL, trying Direct3D 3 to 7 with real games, or what Metal lacks |
| write | Make these pages clearer |

Issues marked [good first issue](https://github.com/KwaminaWhyte/homeport/labels/good%20first%20issue) are small and say which files to open. For anything large, open an issue first so nobody does the work twice.

## Set up

Follow [docs/building.md](docs/building.md). For most work on the kit or the converter you can skip Direct3D and the app:

```sh
export PKG_CONFIG_PATH=/opt/homebrew/opt/readline/lib/pkgconfig
bash games/skifree/fetch.sh
cmake -G Ninja -B build -DKIT_CONVERT_PYTHON=$PWD/.venv/bin/python
ninja -C build && ctest --test-dir build --output-on-failure
```

## Rules

1. **Never edit a game's source.** What it needs from Windows goes in `kit/`, for every game. If it cannot build without an edit, put the smallest patch in `games/<name>/patches/` and explain it in its `NOTES.md`.
2. **The kit never checks which game is running.** A setting that only one game needs goes in that game's `CMakeLists.txt`, with a comment that says why.
3. **Follow Microsoft's public documentation.** Do not copy from Wine or ReactOS, whose licences differ from ours, and never use leaked Windows source. If you have read such code for the part you want to change, please say so.
4. **No game files.** Not in the repository, and not in issues or pull requests. That includes generated code and links to copies the owner does not give away.
5. **Test it.** A fix gets a test in `tests/` when it can be checked without a window.
6. **Keep files under 1,000 lines.** Add a new one beside a full one.

## Adding a missing Windows call

A converted game that uses a call we lack stops and names it. `GUEST_TRACE=1` prints every call it makes.

1. Read the call's page on [Microsoft Learn](https://learn.microsoft.com/windows/win32/api/).
2. Write it in `kit/src/`, beside its relatives, and declare it in `kit/src/platform/posix/include/`.
3. If converted games need it, add it to the bridge that fits in `convert/bridge_*.cpp`. Most are one `CALL(Name)`. A call with pointers inside a structure needs a few lines more: a game's pointers have 32 bits and the Mac's have 64.
4. Add a test in `tests/`, or in `tests/windows/` for a converted program.

## Adding a game

See [docs/adding-a-game.md](docs/adding-a-game.md).

## Sending a pull request

- One change in each. Say what was wrong, what you did, and how you checked it.
- Run `ninja -C build && ctest --test-dir build --output-on-failure`, then play the game you changed and one other.
- For `app/`, or for changes to `convert/` and `kit/` that converted games use, also run `app/build.sh build .venv/bin/python && app/tests/run.sh build/Homeport.app games/skifree/ski32.exe`.
- Commit messages look like `fix(kit): keep the brush when a dialog closes`.
- Used an AI tool? That is fine. You are still the author: read it, test it, and be ready to explain it.

Your contribution is shared under this project's licence, [AGPL-3.0](LICENSE).

Please also read the [code of conduct](CODE_OF_CONDUCT.md).
