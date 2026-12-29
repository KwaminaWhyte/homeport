# Homeport recipes

Each file in `app/games/<name>.json` describes one game that Homeport can make into a Mac app. `app/make_game.py` (Python) and `app/window/Library.swift` (Swift) check the same schema; a broken recipe is reported in Homeport and in the make log, never silently hidden.

## Recipe fields

- `id` (required): lowercase `[a-z0-9][a-z0-9_-]*`. Also the app's program name and its `~/Library/Application Support/<id>` folder.
- `title`, `maker`, `about` (required): non-empty strings for the library and the app name (`<title>.app`).
- `year` (required): whole number, 1970-2100.
- `known` (required): string, may be empty. Shown as a note on the game's page.
- `tint` (optional): 6 hex digits (`RRGGBB`).
- `program` (required): object with:
  - `path`: relative path of the game's `.exe` inside the game folder, no `..` or leading `/`.
  - `sha256`: 64 lowercase hex digits of the `.exe`.
  - `version`: non-empty string shown as "Made from".
- `files` (list of patterns, optional, default `[]`): files and folders to copy from the game folder into the app. Paths are relative and use `/`; matching ignores case. `*` and `?` are shell-style, `**` means any depth, and a directory pattern such as `Data-*/**` or `EN_US*/**` also carries the directory's top-level glob (the old literal first component was a bug).
- `may_lack` (list of patterns, optional): `files` or `modules` patterns that may match nothing (for example `bin/murk.sav`).
- `start_in` (optional): relative folder inside the copied game to make the game start in.
- `starts` (optional): list of `0x...` addresses passed to the converter as `--start`. For a 64-bit program they count from the start of its image, as in the converter's log.
- `args` (optional): list of extra non-empty words passed to `convert_alone.py`/`convert.py` as converter options.
- `modules` (optional): list of relative DLL path patterns (for example `plugins/*.dll` or `d3dx9_*.dll`). Every matched file is copied into the app and passed to the converter as `--module <path>`, so child and subfolder DLLs work. Missing matches fail unless listed in `may_lack`.
- `download` (optional, or `null`): object for a game Homeport may fetch itself:
  - `url`: `http` or `https` URL. The download keeps the URL's extension (`.exe`, `.zip`, `.7z`, ...; `.tar.gz` as a whole), falling back to `.zip` only when the URL has none.
  - `site`: non-empty string.
  - `size`: display string, may be empty.
  - `sha256` (optional): 64 lowercase hex digits. When present, Homeport checks the downloaded file's SHA-256 and refuses a mismatch.
  - A recipe with no `download` is valid and needs the player's own copy.
- `keys` (required): list of `[keys, action]` pairs of strings.
- `picture` (optional, or `null`): preview taken after building:
  - `at`: non-negative whole milliseconds to wait before the shot.
  - `options` (optional, default `[]`): runner arguments (for example `["--press", "1500:Down"]`).
  - `timeout` (optional): positive seconds, default 60.
  - `required` (optional, default `true`): when `true`, a failed start, missing picture or empty (single-colour) picture stops the build. When `false` it becomes a warning and the app is made without `picture.png`.
  - `mode` (optional): `"required"` (default) or `"warn"`, an alias for `required: false`.
  - `exit_codes` (required when `picture` is present): list of integers the preview may exit with (usually `[0]`).
  - Omitting `picture` (or setting it to `null`) is allowed: no preview is taken and a warning is recorded. All four registered recipes set a required picture, so their empty-preview and failed-start checks stay mandatory.

## Programs for 32 and for 64 bits

A recipe does not say which kind a program is: `make_game.py` reads it from the header. Both go the same way, through `convert.py`, and share everything but the runner:

- `runner` is for 32-bit programs, `runner64` for 64-bit ones. `app/CMakeLists.txt` builds each from its own files in `convert/`, chosen as `kit_convert_game` does: those for 64 bits have 64 in their names. `runner64` links Direct3D 9 and 11, the versions that its bridge has.
- The game's code is `libgame.dylib`, which calls back into the runner. `runner/no_game.c` and `runner/no_game64.c` stand in for it when the runners are linked. For 64 bits the library also holds the table of where each module lies (`GUEST_APART`), because converted code reads it all the time.
- `parts.sh` ships the converter's 64-bit files, the headers that the generated C includes (`guest64.h`, `flow64.h`, `runtime64.h`), and in `convert/calls.json` the names of the Windows calls that each bridge has. The runners and these headers must come from the same build.

`build_code.py` runs the compilers: the largest files first, on all processor cores but two, and no more at once than fit in half of this Mac's memory. `HOMEPORT_JOBS` sets a lower number. OpenTTD, with 3 million instructions, is 245 files of C.

What the 64-bit bridge lacks is in `LIBRARIES_64` of `convert/survey.py`, and Check a game says it.

## Validation

Both checkers reject unknown fields, wrong types, absolute or `..` paths, malformed SHA-256 values, bad hex `starts`, bad `picture.mode`, non-http download URLs and duplicate `id`s. Python exposes `load_recipes(folder)` / `validate_recipe(recipe)`; Swift builds `Library.games` and `Library.problems`, and the Library screen shows a warning banner for any problem.

## Tools and safety

`make_game.py` runs with the minimal environment `PATH=/usr/bin:/bin`, `LANG=en_US.UTF-8`, `TMPDIR`; it never uses the player's whole `PATH`. External tools (`codesign`, `sips`, `cp`) are found in this order:

1. `HOMEPORT_TOOL_<NAME>` (or `HOMEPORT_<NAME>`) set to an executable path.
2. Folders in `HOMEPORT_TOOLS` (colon separated).
3. Homeport's bundled `tools/` and `bin/` folders.
4. Standard macOS `/usr/bin` and `/bin`.

A missing tool gives a message naming it and how to fix it, instead of a generic failure; its line has `"mac": true`, and so do a full disk and a part missing from Homeport, and the window then offers Check my Mac. `Maker.swift` forwards `HOMEPORT_TOOLS`, `HOMEPORT_TOOL_*` and `HOMEPORT_JOBS` into the Python process.

## Check my Mac

Help > Check My Mac, and the same without a window: `Homeport.app/Contents/MacOS/Homeport --check-mac [--json]`, which ends with 1 when something is missing. `window/MacCheck.swift` looks, `window/CheckMacView.swift` shows it. It looks at macOS (against `Info.plist`), the chip, macOS's `codesign`, `sips` and `cp` in the order above, the parts from `parts.sh` (there, and Python, clang and the linker start), free disk space, memory and controllers. It changes nothing: each button only opens a settings page or the releases page. A new part in `parts.sh` or `tools.sh` that making a game needs goes in its lists too.

Homeport needs neither Xcode nor Apple's command line tools: it brings its own compiler and linker, and `codesign` and `sips` are part of macOS. Only building Homeport itself needs Xcode.

## A game that does not answer

Every game with the kit writes to `~/Library/Application Support/<id>/kit-log.txt` when it shows no picture and takes no message for ten seconds: where its main thread is and, for a converted game, what each of its threads waits for (`kit/src/window/quiet.c`, `convert/waits.cpp`). `window/Freezes.swift` reads it for Activity, under While playing. It may be a long load, so it is not called a fault; an entry also says when the game went on. The log is not one of the game's saves. Games made before this have to be made again.

## How does it run?

On a game's page: four answers and a note, which open a filled-in GitHub form in the browser (`window/HowItRuns.swift`, `.github/ISSUE_TEMPLATE/how-it-runs.yml`). Homeport sends nothing; the player reads the form and submits it. It holds the game's name, the first 16 digits of its program's SHA-256, the chip, memory, the versions of macOS and Homeport, and the note without the places of files.

`tools/games_list/build.py <issues.jsonl> <folder>` makes `games.json` and `index.html` from those issues, and `known.json` holds the games that we tested ourselves: only games that are free to download. A maintainer hides a report by closing its issue as not planned or with the label `hidden`. `site/publish.sh` puts the list on GitHub Pages with the site; `.github/workflows/games-list.yml` does the same when started by hand. The builder, its tests and the form are based on NivoVK (Apache-2.0): see `tools/games_list/NOTICE`.

## Diagnostics and cleanup

The converter's one-line report and its untranslated-instruction list (`<code>.log`) are sent to the window as diagnostics, shown in Activity's expandable details; preview warnings go there too, and diagnostics are included with failures.

`make_game.py` runs child processes in a tracked process group and handles `SIGTERM`/`SIGINT` by stopping them and unwinding temporary folders. `Maker.swift` starts it as its own process group (`HOMEPORT_PROCESS_GROUP=1`) and stops the whole group (SIGTERM, then SIGKILL after a short grace) on Stop/quit. Download and `.making-` staging folders are removed on every error and stop path.

## Re-making and saves

Before an existing app is replaced, `make_game.py` refreshes `~/Library/Application Support/<id>/game` (or the `--support` folder Homeport passes) from the new app's `Contents/Resources/game`. Files that differ from or are absent in the old app's copy are treated as saves and kept; unchanged old game files are updated to the new version, new game files are added, and stale old files are removed. Files outside `game/` (registry, `kit-settings.txt`, saves) are untouched. The kit's `rr95_host_prepare_game_folder()` still copies the app's folder on first run and leaves an existing one alone.

Every made app records the original game files (relative path, size, SHA-256) in `Contents/Resources/game-manifest.json`; the same list is written beside the player's copy as Application Support `<id>/.homeport-game.json` at make time. If the old app was deleted before a re-make, the support manifest still tells old originals from saves, so stale originals are removed and updated originals are replaced while saves survive. Apps made before manifests existed, and missing or malformed manifests, fall back to the conservative rule above (differing or extra files are kept as saves). Saves does not list `.homeport-game.json`.

## Repack recognition and guidance

`check_game.py` (used by `make_game.py check` and the unknown-copy report) runs no repack binaries and never unpacks an archive. It reads ZIP central directories, folder listings, file headers and small readme/password text only. It recognises store-only outer ZIP wrappers, RAR and RAR5, 7z and 7z SFX, Advanced Installer `ADVINSTSFX`, MSI (OLE, including renamed `.bin` files), Inno Setup (`Inno Setup`, `JR.Inno.Setup`), NSIS, Setup Factory, ISO/UDF (`CD001`/`BEA01` at `0x8000`), FreeArc (`ArC\x01`, `.catalyst`/`.bin`), scripts renamed to other extensions, and decoy/Defender/setup binaries. A `.bin` is classified by magic, never by name.

Reports keep the `listed`, `version`, `maybe`, `work`, `unpack`, `never` and `nothing` verdicts and the existing advice lines for plain archives, discs and installers. They gain `layers` (`name`, `format`, `tool`, `how`), `steps` (step-by-step guidance) and `tools` (free tools needed: `7z`, `unar/lsar`, `innoextract`, `msiextract`, `sfextract`, `unshield`, `go-unarc`). Wrapper, setup, decoy and Defender binaries are never surveyed or offered as the game. Password notes from `Password.txt`/readme are shown as guidance.

## Unpacking repacks, installers and disc images

`runtimes.py` takes Microsoft's Visual C++ 2005 to 2010 libraries out of a `vcredist_x86.exe`, or a `vcredist_x64.exe` for a 64-bit game, in the game's folder or beside it, when the game asks for them and has none. Nothing in the package is run.

`peel.py` opens the layers one by one until the game is loose, in a temporary folder; `peel_formats.py` holds its readers. `make` uses it when a copy has layers and no loose game. By hand, for a game that is not on the list:

    make_game.py peel <repack, installer or disc image> <new folder> [--note <text file with its password>]

Nothing from a package is run, and the copy that was given is only read.

| Layer | Opened by |
| --- | --- |
| `.zip`, Advanced Installer (`ADVINSTSFX`) | Homeport itself |
| 7z and its self-extracting form, MSI, cabinets, NSIS, ISO/UDF, a `.zip` with a password | `7z` or `7zz`, else `unar`; an MSI's real file names come from its own tables |
| RAR, RAR5 and its self-extracting form, InstallShield | `unar` and `lsar`, else `7z` |
| Inno Setup | `innoextract` |
| InstallShield discs (`data1.cab`, version 6 to 16) | `unshield`; the header says which folder each group of files goes to, and which files lie on the disc outside the cabinets. One language is taken: English, else the first |
| Setup Factory | `sfextract` |
| FreeArc | `go-unarc`, or `unarc` |

The tools come with Homeport (`app/tools.sh` puts them and their libraries into its `tools/`), so a player installs nothing. When it is run from the source instead, they come from Homebrew, pipx and Go; a missing one is named with the command that gets it. They are looked for in `HOMEPORT_TOOL_<NAME>` (such as `HOMEPORT_TOOL_GO_UNARC`), then `HOMEPORT_TOOLS`, Homeport's `tools/`, `/opt/homebrew/bin`, `/usr/local/bin` and `/opt/local/bin`. `HOMEPORT_PEEL_TOOLS` (folders, colon separated) replaces all of these but the first; the tests use it.

`app/licences.py`, run by `parts.sh`, writes `licences/`: the texts of all that the app carries, and `Source-code.txt` with the exact source of each GPL and LGPL program. It goes through the parts themselves, and the build stops when a program, library or package has no entry in its table, or when a text is missing or empty. So something new in the app needs an entry there. Texts that no package on the build Mac brings along are in `app/licences/`. The check has a limit: it cannot see what is linked inside a program, such as SQLite in Python or WavPack in unar. Those were looked for by hand, and the list may lack one. Look again whenever a version changes. The archives themselves go beside each release.

What is opened next depends on the shape of the files, never on a game's name:

- A loose program that is not a setup, helper or decoy ends the chain. FreeArc archives beside it are unpacked into a copy of it.
- An installer or disc image goes before an archive. Of numbered steps (`Step 2 - ...`) the last archive counts. Decoys, runtime installers and unpackers are passed over. With several packages left, it stops and names them.
- FreeArc archives beside an Inno Setup installer go into the folders that the installer's script names, in the script's order. When the script is not clear about a folder, it stops.
- A plain program under a data file's name gets the name in its version block, or the one in a one-line text file beside it.

A password is used only when `Password.txt` or a readme beside the archive has it, the installer's script holds it, or `--note` gives it. One password is used per archive, never a list. A line `<archive name>: <password>` in `Password.txt` settles it when there are several. Passwords are left out of step lines, errors and diagnostics. `innoextract` reads its password from its input and `go-unarc` from its environment. `7z`, `unar` and FreeArc's own `unarc` take theirs as an option, which other programs of the same user can see while they run.

The tools read files that nobody has checked, so `confined.py` runs each of them without a shell and shut in by macOS's `sandbox-exec`. Everything is forbidden but this: reading the package, the plain files directly beside it (further volumes and cabinets), the tool with its libraries and macOS's own; writing into the tool's new folder. There is no network, and no way to start a program, to reach the Finder or the clipboard, or to send Apple events. Where the sandbox does not work, no tool is run and Homeport says so; `.zip` files still open, as Homeport reads them itself. `tests/test_peel.py` tries all of this from inside.

Names, links, file count, size (100,000 files and 64 GB a layer) and free disk space are checked before unpacking and again on what was written. A tool that takes too long, or more than 2 GB of memory, is stopped. `innoextract` goes on after some errors and ends as if all were well: what it lists must be there afterwards, and its warnings about checksums and encryption count as failures. When the chain stops, the report says why, what was opened before, and what to do.
