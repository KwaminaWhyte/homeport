# Adding a game

Homeport makes games without this. A recipe keeps what was learned about one, such as its keys and how far it was tried, and makes it a test for everyone.

Pick a game that its owner gives away: freeware, or open source. Others can then test it too. Games you bought are fine to try on your own Mac, but they cannot be tests here.

## 1. See what it needs

```sh
.venv/bin/python convert/survey.py path/to/game.exe
.venv/bin/python convert/survey.py --calls path/to/game.exe    # each missing call
```

The list of missing calls looks worse than it is. Microsoft's libraries mention many more than a game uses.

## 2. Make its folder

`games/<name>/` holds:

- `fetch.sh`: gets the game at a fixed version from its owner, and checks its hash. What it gets is never committed.
- `CMakeLists.txt`: how to build it. From an `.exe` this can be one line:

  ```cmake
  kit_convert_game(cavestory upstream/CaveStory/Doukutsu.exe DATA data)
  ```

  and from source:

  ```cmake
  kit_add_game(crate SOURCES upstream/3DCrate/crate.c FILES upstream/3DCrate/crate.bmp)
  ```

- `NOTES.md`: what it is, its licence, what it needed from the kit, and what does not work.

Every option is explained at the top of `kit/cmake/kit_add_game.cmake`.

## 3. Get it running

Build it, run it, and fix what stops it in `kit/` or `convert/`, so that the next game has it too. [CONTRIBUTING.md](../CONTRIBUTING.md#adding-a-missing-windows-call) explains how to add a Windows call.

If code that is only reached through a computed address was missed, the program stops and prints the address. Give it to the converter as a `START` address.

## 4. Put it in Homeport

Add `app/games/<name>.json`. Copy [`app/games/cavestory.json`](../app/games/cavestory.json) and change it:

| Field | What it is |
| --- | --- |
| `program` | the `.exe`, its SHA-256 and version. Homeport knows the game by this |
| `files` | what else to copy into the app: file or folder patterns (`*`, `**`) |
| `modules` | DLLs beside the program or in subfolders to convert with it, as path patterns |
| `args`, `start_in`, `starts`, `may_lack` | extra converter options, start folder, computed code addresses, optional files |
| `download` | only if the owner gives the game away at that address; `sha256` is checked when present |
| `keys`, `known` | what the player sees: the keys, and what does not work |
| `picture` | when to take the picture, what to press first, and whether a failed preview is fatal or a warning |

The full schema, validation rules and preview modes are in [`app/README.md`](../app/README.md). A broken recipe is shown in Homeport and in the build log, never skipped silently.

Then run `app/build.sh` and make the game with the app.

Before you send it, play for ten minutes, save, quit and load. Say in the pull request how far you got.
