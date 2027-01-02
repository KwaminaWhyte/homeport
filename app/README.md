# Homeport recipes

Homeport makes any Windows game that it can unpack and convert. A recipe only adds what is known of a game: its keys, how far it was tried, where it can be downloaded.

A game without one gets its recipe from `own_games.py`, with `"own": true`:

- Title, maker and year come from Unity's `app.info`, then the program's version resource, then the names of the program and the copy. A year that is not known is left out.
- The id is `win-` and the title. All files of the game's folder are taken along; a program from a folder such as Downloads is taken alone.
- It is written to `Application Support/Homeport/Games/<id>.json`, where the window finds it, and into the app as `Contents/Resources/homeport-game.json`, so it comes back with the app from the Trash.
- A failed trial picture is a warning there, and the game's page says what the trial showed.
- When the trial ends because the game asked for Steam, the page says that. Homeport has no Steam client and does not pretend to be one.
- Another version of a game with a recipe keeps that recipe's id, title, keys and saves. What names places in the program (`starts`, `modules`, `args`) is left out.

Each file in `app/games/<name>.json` holds what is known of one game. `app/make_game.py` (Python) and `app/window/Library.swift` (Swift) check the same schema; a broken recipe is reported in Homeport and in the make log, never silently hidden.

## Recipe fields

- `id` (required): lowercase `[a-z0-9][a-z0-9_-]*`. Also the app's program name and its `~/Library/Application Support/<id>` folder.
- `title`, `maker`, `about` (required): non-empty strings for the library and the app name (`<title>.app`).
- `year` (optional): whole number, 1970-2100.
- `known` (required): string, may be empty. Shown as a note on the game's page.
- `tint` (optional): 6 hex digits (`RRGGBB`).
- `program` (required): object with:
  - `path`: relative path of the game's `.exe` inside the game folder, no `..` or leading `/`.
  - `sha256`: 64 lowercase hex digits of the `.exe`.
  - `version`: non-empty string shown as "Made from".
- `programs` (optional): the game's other programs, at most 8, such as `[{"path": "tools/Setup.exe", "sha256": "...", "role": "setup", "title": "Set up"}]`. See "Several programs in one app".
- `files` (list of patterns, optional, default `[]`): files and folders to copy from the game folder into the app. Paths are relative and use `/`; matching ignores case. `*` and `?` are shell-style and stay inside one name. `**` means any depth, none too: `Data-*/**` is everything below those folders, `**/*.dat` every .dat file wherever it is, and `**` alone the whole folder.
- `may_lack` (list of patterns, optional): `files` or `modules` patterns that may match nothing (for example `bin/murk.sav`).
- `start_in` (optional): relative folder inside the copied game to make the game start in.
- `starts` (optional): list of `0x...` addresses passed to the converter as `--start`. For a 64-bit program they count from the start of its image, as in the converter's log.
- `higher_level_device` (optional, default `false`): Direct3D 12 gives the program a device although it asks for a higher feature level than the kit's layer has, up to 12_1. For a program that asks for the level and does not use what is new in it. What it uses all the same fails where it is used, and the log names it.
- `args` (optional): list of extra non-empty words passed to `convert_alone.py`/`convert.py` as converter options.
  `["--code-page", "932"]` tells the page of the program's 8-bit letters (Japanese 932, Chinese 936 or 950, Korean 949, Russian and others 1251). It is rarely needed: the converter takes the page from the language in the program's version resource, then from the one language that all its resources have, and else 1252 (`convert/translate/code_page.py`). The report says which page was taken and why: `code page 932: by its version resource: language 0411`.
- `modules` (optional): list of relative DLL path patterns (for example `plugins/*.dll` or `d3dx9_*.dll`). Every matched file is copied into the app and passed to the converter as `--module <path>`, so child and subfolder DLLs work. Missing matches fail unless listed in `may_lack`. A DLL that cannot be converted, or that Windows would not load either because an export is missing, is left out: the converter says `left out: name: why`, `LoadLibrary` fails for it, and the game goes on. When the program needs it from the start, the build stops with that reason (`convert/translate/left_out.py`).
  A recipe rarely needs `modules`. The converter also takes each DLL in the game's folder that the program or a DLL of it names (`--look`, `convert/translate/named.py`), and each that imports from the program itself, as a plug-in does. The whole name may stand in it, or what a name is put together from: `%s_mp_x86.dll`, or `_mp_x86.dll` alone. Such a part needs four letters besides `.dll`, so `%s.dll` brings in nothing. One that the program unpacks itself, or names in another way, turns up when the new app is tried: the kit loads none that was not converted, but keeps a copy and a line about it in `not converted` in the game's folder in Application Support. Homeport converts it and tries again, at most three times (`found_modules.py`). The kit then knows such a DLL by its contents, whatever it is called. One that turns up only later in the game stays in that folder and is taken in when the game is converted again. A DLL that nothing imports and that has packed or encrypted code in it, as an anti-cheat does, is left out, and the game goes on without. So is one in which the game stops when it is tried, unless the program imports it or the recipe names it.
- `download` (optional, or `null`): object for a game Homeport may fetch itself:
  - `url`: `http` or `https` URL. The download keeps the URL's extension (`.exe`, `.zip`, `.7z`, ...; `.tar.gz` as a whole), falling back to `.zip` only when the URL has none.
  - `site`: non-empty string.
  - `size`: display string, may be empty.
  - `sha256` (optional): 64 lowercase hex digits. When present, Homeport checks the downloaded file's SHA-256 and refuses a mismatch.
  - A recipe with no `download` is valid and needs the player's own copy.
- `keys` (required): list of `[keys, action]` pairs of strings.
- `picture` (optional, or `null`): preview taken after building:
  - `at`: non-negative whole milliseconds to wait before the shot.
  - `options` (optional, default `[]`): runner arguments (for example `["--press", "1500:Down"]`). `["--answer", "0:M.U.G.E.N=Yes"]` presses a button of a message box, by the title of the box; an answer without a title is refused. A box that asks something, or comes before the first key, ends the trial, and Homeport shows its text: "... asks something first". It may be an agreement, so a recipe answers only a box that somebody has read. `["--clock", "real"]` switches the trial from the virtual clock to real time for a game that loads past it.
  - `timeout` (optional): positive seconds, default 60.
  - `required` (optional, default `true`): when `true`, a failed start, missing picture or empty (single-colour) picture stops the build. When `false` it becomes a warning and the app is made without `picture.png`.
  - `mode` (optional): `"required"` (default) or `"warn"`, an alias for `required: false`.
  - `exit_codes` (required when `picture` is present): list of integers the preview may exit with (usually `[0]`).
  - Omitting `picture` (or setting it to `null`) is allowed: no preview is taken and a warning is recorded. The registered recipes set a required picture, so their empty-preview and failed-start checks stay mandatory.

## Programs for 32 and for 64 bits

A recipe does not say which kind a program is: `make_game.py` reads it from the header. Both go the same way, through `convert.py`, and share everything but the runner:

- `runner` is for 32-bit programs, `runner64` for 64-bit ones. `app/CMakeLists.txt` builds each from its own files in `convert/`, chosen by folder as `kit_convert_game` does. `runner64` links Direct3D 9 to 12, the versions that its bridge has.
- The game's code is `libgame.dylib`, which calls back into the runner. `runner/no_game.c` and `runner/no_game64.c` stand in for it when the runners are linked. For 64 bits the library also holds the table of where each module lies (`GUEST_APART`), because converted code reads it all the time.
- `parts.sh` puts the converter's files side by side into one folder, `convert/`. It ships the 64-bit files, the headers that the generated C includes (`guest64.h`, `flow64.h`, `runtime64.h`), and in `convert/calls.json` the names of the Windows calls that each bridge has. The runners and these headers must come from the same build. Both sides carry a number made from those headers (`layout` in `build_code.py`), and a runner beside code with another number, or none, ends at the start and says that the game must be converted again. An app keeps the runner it was made with, so a new Homeport changes nothing in it: to get what is new, make the game again.

`build_code.py` runs the compilers: the largest files first, on all processor cores but two, and no more at once than fit in half of this Mac's memory. `HOMEPORT_JOBS`, or the player's setting, sets another number, up to all cores. OpenTTD, with 3 million instructions, is 245 files of C.

What the 64-bit bridge lacks is read from its own tables by `convert/survey.py` (`parts.sh` puts the lists into `convert/calls.json`), and Check a game says it.

## Several programs in one app

Each entry of `programs` becomes a Mac program of its own in the app, `Contents/MacOS/<id>-<number>`, with its own `libgam<number>.dylib` (`more_programs.py`). `Resources/programs.txt` tells the kit which is which, and `CreateProcess`, `WinExec`, `ShellExecute` and `_spawn`/`_exec` start them. A 64-bit game may have a 32-bit setup.

A recipe without `programs` gets the ones that Homeport finds beside the game by their names (config, setup, settings, options) or because the game names or asks for them (`nearby_programs.py`). A recipe that has `programs` turns that search off.

What an Inno Setup installer puts into Documents or a settings folder is in `Contents/Resources/player/{Documents,AppData,LocalAppData}` (`player_files.py`). The kit copies it once, never over a file that is there, and marks that with `player files copied` in the game's folder in Application Support.

A game rarely needs this. When it tries to start a program of its folder in the trial, the kit writes that down
(`not converted/programs.txt`), and Homeport converts that one too and tries again: as a `helper` when it was given a pipe to listen to,
and as a `part` otherwise. What Homeport would refuse as a game, and Microsoft's own programs, are left alone. A program that starts
only later, by a menu for example, still needs an entry.

- `path` and `sha256`: as in `program`. The build stops when one is missing or another version.
- `role`: `setup` is for the player to start, with `title` as its name; `helper` has nothing to do without the others and ends a few seconds after the last of them; `part` is anything else.
- `modules` (optional): paths of DLLs that this program needs, without patterns. The DLLs that it names are found as for the main program.

They share the game's folder, the saves and the registry, and see each other's end and exit code. They do not share named events and mutexes, memory, named pipes and windows. One can give the next its standard handles, files or ends of pipes, as a chess program does with its engine. A program can start itself again without an entry. One that is not in the app is not started: `CreateProcess` fails with `ERROR_NOT_SUPPORTED`, and the log says which it was. When programs start each other more than 20 times in a row within a minute, or 16 run at once, the next start fails.

## Validation

Both checkers reject unknown fields, wrong types, absolute or `..` paths, malformed SHA-256 values, bad hex `starts`, bad `picture.mode`, non-http download URLs and duplicate `id`s. Python exposes `load_recipes(folder)` / `validate_recipe(recipe)`; Swift builds `Library.games` and `Library.problems`, and the Library screen shows a warning banner for any problem.

## Tools and safety

`make_game.py` runs with the minimal environment `PATH=/usr/bin:/bin`, `LANG=en_US.UTF-8`, `TMPDIR`; it never uses the player's whole `PATH`. External tools (`codesign`, `sips`, `cp`) are found in this order:

1. `HOMEPORT_TOOL_<NAME>` (or `HOMEPORT_<NAME>`) set to an executable path.
2. Folders in `HOMEPORT_TOOLS` (colon separated).
3. Homeport's bundled `tools/` and `bin/` folders.
4. Standard macOS `/usr/bin` and `/bin`.

A missing tool gives a message naming it and how to fix it, instead of a generic failure; its line has `"mac": true`, and so do a full disk and a part missing from Homeport, and the window then offers Check my Mac. `Maker.swift` forwards `HOMEPORT_TOOLS`, `HOMEPORT_TOOL_*`, `HOMEPORT_PEEL_TOOLS`, `HOMEPORT_PEEL_MEMORY` and `HOMEPORT_JOBS`, and the two settings under "Making games" (`Workload.swift`), into the Python process.

## What cannot run

Making an app asks the check first (`refusal` in `check_game.py`). A program that is made with .NET or non-Unity Mono, is packed, or is for another processor is refused before anything is built. A Unity Mono game is built: Homeport carries a Mac Mono runtime for Unity 2021.3, 2022.3 and 6000.0, reads the Unity version from `UnityPlayer.dll`, and generates its internal-call table during the build (`app/unity.py`, `convert/unity/`). A game that needs a way to draw that Homeport lacks is refused too, but its line has `"anyway": true`: the window then offers Try anyway, which calls `make` again with `--anyway`. When the converter itself refuses, `convert_alone.py` ends with 3 and its last line is `<path>: <why>`; the player sees that sentence.

Games for DOS and 16-bit Windows, arcade machine files and emulators are told as what they are (`other_machines.py`), with the reason in one sentence. A game of RPG Maker 2000 or 2003 whose `RPG_RT.ini` does not say `FullPackageFlag=1` may need the shared files of RPG Maker, and the report says where they come from (`rpg_maker.py`); Homeport does not bring them.

## Terms

`terms.py` finds the terms of an installer or a game before it is opened: in the header of Inno Setup up to 6.4 or of NSIS, in a dialog of an MSI, or in a file called licence, EULA or terms. `make_game.py` prints `{"terms": {"id", "name", "text"}}` and waits for the line `agreed <id>` on its input; anything else ends it, and nothing was opened. The window shows the text (`window/TermsView.swift`). Only a person agrees: by hand that is `--agreed <id>`, after reading. What was agreed to is kept by its checksum in `~/Library/Application Support/Homeport/agreed-terms.txt`, so the same text is not asked for twice and a changed one is. Free licences such as the GPL ask for no agreement and are not shown.

## No network for a game

`trial.py` looks whether a game asks for the network. If so, the player is told before it is made, and can switch it off there or later in the game's settings (`window/NetworkChoice.swift`). `network 0` in `kit-settings.txt` makes the kit put the whole process into macOS's own sandbox at its start, with a rule that forbids the network (`kit/src/platform/posix/network.c`): no signature is needed, the game cannot undo it, and programs that it starts have it too. The Mac's own address stays open, because games talk to themselves over it. The tests connect to a real socket on this Mac with and without it. An app made before reads no such line (`HomeportSettings` below 4) and has to be converted again.

## Large games

`room.py` clones files instead of copying them where the disk can, works out how much room is needed before anything is written, and keeps what was unpacked in `~/Library/Application Support/Homeport/Unpacked` for the next making. The player can switch that off and empty it in Homeport's settings. The limits are 100,000 files and 64 GB.

## Siri and Shortcuts

`window/Shortcuts.swift` has one action, Play a Game. `intents.sh` compiles the window and makes `Metadata.appintents` from it with Apple's `appintentsmetadataprocessor`, as Xcode does. The flow tests run the action with a stand-in for opening the game. Whether macOS offers it from an app without a developer's signature was not tried.

## Check my Mac

Help > Check My Mac, and the same without a window: `Homeport.app/Contents/MacOS/Homeport --check-mac [--json]`, which ends with 1 when something is missing. `window/MacCheck.swift` looks, `window/CheckMacView.swift` shows it. It looks at macOS (against `Info.plist`), the chip, macOS's `codesign`, `sips` and `cp` in the order above, the parts from `parts.sh` (there, and Python, clang and the linker start), free disk space, memory and controllers. It changes nothing: each button only opens a settings page or the releases page. A new part in `parts.sh` or `tools.sh` that making a game needs goes in its lists too.

Homeport needs neither Xcode nor Apple's command line tools: it brings its own compiler and linker, and `codesign` and `sips` are part of macOS. Only building Homeport itself needs Xcode.

## A game that does not answer

Every game with the kit writes to `~/Library/Application Support/<id>/kit-log.txt` when it shows no picture and takes no message for ten seconds: where its main thread is and, for a converted game, what each of its threads waits for (`kit/src/window/quiet.c`, `convert/shared/waits.cpp`). `window/Freezes.swift` reads it for Activity, under While playing. It may be a long load, so it is not called a fault; an entry also says when the game went on. The log is not one of the game's saves. Games made before this have to be made again.

## How does it run?

On a game's page: four answers and a note, which open a filled-in GitHub form in the browser (`window/HowItRuns.swift`, `.github/ISSUE_TEMPLATE/how-it-runs.yml`). Homeport sends nothing; the player reads the form and submits it. It holds the game's name, the first 16 digits of its program's SHA-256, the chip, memory, the versions of macOS and Homeport, and the note without the places of files.

`tools/games_list/build.py <issues.jsonl> <folder>` makes `games.json` and `index.html` from those issues, and `known.json` holds the games that we tested ourselves: only games that are free to download. A maintainer hides a report by closing its issue as not planned or with the label `hidden`. `site/publish.sh` puts the list on GitHub Pages with the site; `.github/workflows/games-list.yml` does the same when started by hand. The builder, its tests and the form are based on NivoVK (Apache-2.0): see `tools/games_list/NOTICE`.

## Diagnostics and cleanup

The converter's one-line report and its untranslated-instruction list (`<code>.log`) are sent to the window as diagnostics, shown in Activity's expandable details; preview warnings go there too, and diagnostics are included with failures.

`make_game.py` runs child processes in a tracked process group and handles `SIGTERM`/`SIGINT` by stopping them and unwinding temporary folders. `Maker.swift` starts it as its own process group (`HOMEPORT_PROCESS_GROUP=1`) and stops the whole group (SIGTERM, then SIGKILL after a short grace) on Stop/quit. Download and `.making-` staging folders are removed on every error and stop path.

## Re-making and saves

When an existing app is replaced, `make_game.py` refreshes `~/Library/Application Support/<id>/game` (or the `--support` folder Homeport passes) from the new app's `Contents/Resources/game`. Files that differ from or are absent in the old app's copy are treated as saves and kept; unchanged old game files are updated to the new version, new game files are added, and stale old files are removed. Files outside `game/` (registry, `kit-settings.txt`, saves) are untouched. The kit's `rr95_host_prepare_game_folder()` still copies the app's folder on first run and leaves an existing one alone.

Every made app records the original game files (relative path, size, SHA-256) in `Contents/Resources/game-manifest.json`; the same list is written beside the player's copy as Application Support `<id>/.homeport-game.json` at make time. If the old app was deleted before a re-make, the support manifest still tells old originals from saves, so stale originals are removed and updated originals are replaced while saves survive. Apps made before manifests existed, and missing or malformed manifests, fall back to the conservative rule above (differing or extra files are kept as saves). Saves does not list `.homeport-game.json`.

### Convert again

An app has its own runner and the code that belongs to it, so a newer Homeport changes nothing in an app that is there. `parts.sh` writes `version`, a date and a checksum of the runners, the libraries and the converter, and `make_game.py` puts it into each app's Info.plist as `HomeportParts`. A game whose mark is older, or that has none, gets a note on its page with the button Convert again (`window/Renewal.swift`, `window/RenewalView.swift`). It is the usual `make`, from the folder that `diary.json` remembers, from the download, or from a copy that the player is asked for when the folder is gone.

When a game that is there already is made again from its page, `Works` looks first whether it is open and backs up its saves. A copy that is dropped on Homeport without naming its game is only recognised while it is made, so it gets no backup first. In both cases `replacing.py` refuses an open game and does the change: the new app is copied beside the old one, the player's files are brought up to date in a copy, and then both change places in one step each. A failure before or between puts everything back.

## Copies of saves elsewhere

`window/Copies.swift` copies a game's saves to `<picked folder>/Homeport Saves/<id>/<date>`, in the layout of the backups in Homeport's own folder: `files/` and a list, here `homeport-copy.json` with each file's path, size and SHA-256. The list is written after the files, and the folder gets its name after that. A folder whose list is missing or whose files do not have the listed sizes is not a copy: it is not offered, not counted, and removes nothing. Files that are only names until iCloud fetches them pass this look, so going back to a copy first copies each file into Homeport's own folder and checks its checksum there. Then the present saves are backed up and changed.

After a new whole copy, whole ones over the limit of 20 are removed file by file from their lists, unless something else lies in them. The picked folder is never created again when it is gone. `Keeper` holds the folder and the switch for all games, copies one game after the other, and says on the Saves page why a copy failed. After a play it runs while Homeport is open; at its start Homeport catches up.

## Playtime

The kit writes `~/Library/Application Support/<id>/kit-played.txt` (`kit/src/window/played.c`): a line `<from> <to>` in seconds since 1970 for each span in which the game had the keyboard and the Mac was awake. The end is put forward in place every five seconds by a thread of its own, so a crash loses at most that and adds nothing. Hidden runs, runs with test options and the trial while an app is made write nothing. `window/Playtime.swift` joins spans that lie over each other, because one game may be several programs at a time, and works out the week by the Mac's calendar. The number of `HomeportSettings` in a game's Info.plist is 2 since games count; games with a lower one say that they were made before.

## How fast the window is

`tests/speed.sh <Homeport.app> [most ms]` opens games, goes to the next one and back to the library, and prints for each step how long the window's main thread was held at most and how many pictures came late. With a number it fails when a step takes longer. Run it on a Mac that has nothing else to do, twice: other programs change the figures. `SAMPLE=<file>` also writes what the thread did.

What keeps it fast: `window/GamePictures.swift` reads pictures beside the main thread, small ones for lists; `library.refresh()` is the only place that looks at the disk; the library and the shelf stay there but hidden (`shown` in `window/Look.swift`), and they are not animated; of the games' pages only the one on show and, after a rest, its neighbours exist (`Flow` in `window/Backdrop.swift`); a page fades in, and only its picture grows, because macOS lays out every button and text again for each step of a page that changes its size.

## Settings that the game reads

`HomeportSettings` in an app's Info.plist says which lines of `kit-settings.txt` its runner reads: 1 for the first ones, 2 also `awake` and `rate`, 3 also `limit`, 4 also `network`, 5 also `sharp`, 6 also `rate 2`, which `make_game.py` writes now. The settings panel offers a line only to games that read it. Lines that Homeport does not know stay in the file as they are.

`awake 0` in `kit-settings.txt` lets the display go dark while the game is open. Without it SDL holds a `PreventUserIdleDisplaySleep` assertion, as `pmset -g assertions` shows.

`sharp 0` keeps a game to the display's size in window units. Without it, a game whose manifest or code says that it knows about sharp displays is told of every pixel, as on Windows (`kit/src/window/screen.c`): 3024 x 1890 and not 1512 x 945 on a 14-inch MacBook Pro. Other games are always told the smaller size.

`rate 1` shows the pictures a second over the game, as Command-Shift-F does while playing (`kit/src/window/rate.c`). They are counted in `kit_pace_frame`, where every way of drawing comes through, so GDI, DirectDraw, Direct3D and OpenGL are all counted. A game that only draws when something changes shows a low number or 0. The label is a view above the game's, never part of its picture.

`rate 2` shows a panel instead (`kit/src/window/panel_darwin.m`); Command-Shift-F goes from nothing to the number to the panel. In a window too small for it the number is shown. What its figures are:

- Pictures: how long each took, over the last 30 seconds. "1% low" is the rate over the slowest hundredth of them, and needs 100 pictures before it says anything; "0.1% low" needs 1000.
- GPU ms: for each picture, how long the graphics chip worked for the game, by the start and end that Metal keeps of each command buffer (`graphics_time_darwin.m`). Every way of drawing ends there. When another program draws much at the same time, the game's work takes longer, and this shows it.
- Draw calls, passes and pipelines: only for Direct3D 8 to 12. DXVK gives them through patch `0022`, and the kit's own Direct3D 12 counts them itself.
- The tag beside the time says what holds the game back. It is left out when the figures do not decide it.

There are no temperatures, watts or fan speeds, because macOS gives those only to an administrator.

## The menu bar

`window/MenuBar.swift` lists up to eight games, the last played first. It is off until the player switches it on in Homeport's settings. While it is on, closing the window does not quit Homeport.

## What Homeport cannot do

Help > What Homeport Cannot Do is `window/LimitsView.swift`. Its lines come from this file, the main README and `docs/`: change them together.

## How a game ended last time

The kit keeps what it tells about a run in `~/Library/Application Support/<id>/kit-last.txt` (`kit/src/window/last_time.c`), only for the last run and only on this Mac. The first line is `== <process> <seconds since 1970>`, then the lines that `reasons.py` knows from the trial. A good end removes the file. `window/LastTime.swift` makes one sentence of it for the game's page. A file with nothing below its first line is a crash or a forced quit, unless the process still runs, the Mac was started again since, or the player forced it to quit from Homeport.

## Repack recognition and guidance

`check_game.py` (used by `make_game.py check` and the unknown-copy report) runs no repack binaries and never unpacks an archive. It reads ZIP central directories, folder listings, file headers and small readme/password text only. It recognises store-only outer ZIP wrappers, RAR and RAR5, 7z and 7z SFX, Advanced Installer `ADVINSTSFX`, MSI (OLE, including renamed `.bin` files), Inno Setup (`Inno Setup`, `JR.Inno.Setup`), NSIS, Setup Factory, ISO/UDF (`CD001`/`BEA01` at `0x8000`), FreeArc (`ArC\x01`, `.catalyst`/`.bin`), LHA, Clickteam installers, scripts renamed to other extensions, and decoy/Defender/setup binaries. A `.bin` is classified by magic, never by name.

A DLL is never an installer, and an archive's first bytes count only in a program's resources or behind its end. Clickteam, Installer VISE and InstallShield 3 are recognised, but no tool here opens them, and the report says so. A game that lies loose is judged by its `.exe`: a script beside it makes a repack only when it switches off Defender or the firewall, or when most of the copy is packed.

`in_order` puts the game before its helpers, an Unreal game's `Binaries/Win64` program before the small one at the top, and a program before a small one of the same name that starts it. After the survey, a program that only starts a much larger one below it comes second (`starts`).

`missing` is what the game cannot do without; `optional` is what it asks for and may do without: a call that is only imported, a second way to draw, a part of Windows such as `pdh.dll`. The DLLs that the program imports are looked into as the converter would: one that it needs and that cannot be converted is `missing`, and the Windows calls that they lack are listed. Programs and DLLs packed with UPX are unpacked first (`convert/translate/upx.py`); one that was changed so that UPX refuses it counts as protected. Libraries that are not beside the program (`lost` in the findings) are the copy's gap and not Homeport's.

Reports keep the `listed`, `version`, `maybe`, `work`, `unpack`, `never` and `nothing` verdicts and the existing advice lines for plain archives, discs and installers. They gain `layers` (`name`, `format`, `tool`, `how`), `steps` (step-by-step guidance) and `tools` (free tools needed: `7z`, `unar/lsar`, `innoextract`, `msiextract`, `sfextract`, `unshield`, `go-unarc`). Wrapper, setup, decoy and Defender binaries are never surveyed or offered as the game. Password notes from `Password.txt`/readme are shown as guidance.

## Microsoft's libraries

Homeport does not convert Microsoft's own libraries (`msvcp100.dll`, `mfc80.dll`, `d3dx9_43.dll`, `dbghelp.dll` and the like): their terms do not allow it. A copy beside the game is left alone, and nothing is taken out of a `vcredist` package. `convert/translate/microsoft.py` knows them by name and by the version record inside the file (`CompanyName`), so that a game's own DLL with a similar name is still converted.

What the kit answers itself works without them: `is_bridged_library` in `convert/convert.py` and `is_bridged` in `convert/convert64.py`. Where the kit has none of its own yet, `runtimes.py` names what is lacking before anything is built, and no app is made:

    This game needs Microsoft's mfc80.dll. Its terms do not allow Homeport to convert it, and Homeport has no library of its own for it yet.

That counts what the program needs at its start, what its DLLs need in turn, and the DLLs that a recipe names. A plug-in that only a pattern found is left out, and the game goes on without it. Apps that were made before stay as they are. A C or C++ library that was linked into a program when it was made is part of that program: this rule is about Microsoft's own files, and does not reach it.

## Unpacking repacks, installers and disc images

`peel.py` opens the layers one by one until the game is loose, in a temporary folder; `peel_formats.py` holds its readers. `make` uses it when a copy has layers and no loose game. By hand, for the loose game alone:

    make_game.py peel <repack, installer or disc image> <new folder> [--note <text file with its password>]

Nothing from a package is run, and the copy that was given is only read.

| Layer | Opened by |
| --- | --- |
| `.zip`, Advanced Installer (`ADVINSTSFX`) | Homeport itself |
| 7z and its self-extracting form, MSI, cabinets, NSIS, ISO/UDF, a `.zip` with a password | `7z` or `7zz`, else `unar`; an MSI's real file names come from its own tables |
| RAR, RAR5 and its self-extracting form, InstallShield | `unar` and `lsar`, else `7z` |
| Inno Setup | `innoextract`; for 6.4.2 to 7.1 a version after 1.9, which Homeport brings. From 6.5 on, none that has a password |
| InstallShield discs (`data1.cab`, version 6 to 16) | `unshield`; the header says which folder each group of files goes to, and which files lie on the disc outside the cabinets. One language is taken: English, else the first |
| Setup Factory | `sfextract` |
| FreeArc | `go-unarc` with Homeport's `prec` (`app/prec/`), or `farc` for FitGirl's |

The tools come with Homeport (`app/tools.sh` puts them into its `tools/`), so a player installs nothing. When it is run from the source instead, they come from Homebrew, pipx and Go; a missing one is named with the command that gets it. Homebrew's `innoextract` is 1.9, without the repairs in `app/innoextract/`: `HOMEPORT_TOOL_INNOEXTRACT` can name the one that `app/tools.sh` built. They are looked for in `HOMEPORT_TOOL_<NAME>` (such as `HOMEPORT_TOOL_GO_UNARC`), then `HOMEPORT_TOOLS`, Homeport's `tools/`, `/opt/homebrew/bin`, `/usr/local/bin` and `/opt/local/bin`. `HOMEPORT_PEEL_TOOLS` (folders, colon separated) replaces all of these but the first; the tests use it.

`app/libraries.sh` builds its three libraries once, and again when the script itself has changed. `app/build.sh` looks through the finished app with `own_paths.py` before it signs it: a path of the Mac that builds it, in any file, ends the build.

`app/unpackers.sh` builds `unar`, `lsar`, `unshield` and the parts of Boost that `innoextract` needs, from their released sources, once like the libraries. `app/tools.sh` builds `innoextract` from one commit on GitHub with the repairs in `app/innoextract/`, `unarc` with Go from a fixed version with the changes in `app/prec/` and zlib 1.2.11, and `farc` with Rust from a fixed commit, with its `fogg` CLS plug-in from `app/fogg/` (and the small patches in `app/farc/` and `app/fogg/`). None of them needs a library but macOS's own, and all run on macOS 13 and later. A clean build of Homeport needs Xcode, git, cmake, ninja, go, cargo, uv and Homebrew's sevenzip. `tools/inno_damage/run.sh` tries it with damaged installers and with checks of its memory: run that when the commit or a repair changes.

`app/licences.py`, run by `parts.sh`, writes `licences/`: the texts of all that the app carries, and `Source-code.txt` with the exact source of each GPL and LGPL program. It goes through the parts themselves, and the build stops when a program, library or package has no entry in its table, or when a text is missing or empty. So something new in the app needs an entry there. Texts that no package on the build Mac brings along are in `app/licences/`. The check has a limit: it cannot see what is linked inside a program, such as SQLite in Python or WavPack in unar. Those were looked for by hand, and the list may lack one. Look again whenever a version changes. The archives themselves go beside each release.

What is opened next depends on the shape of the files, never on a game's name:

- A loose program that is not a setup, helper or decoy ends the chain. FreeArc archives beside it are unpacked into a copy of it.
- An installer or disc image goes before an archive. Of numbered steps (`Step 2 - ...`) the last archive counts. Decoys, runtime installers and unpackers are passed over. With several packages left, it stops and names them.
- FreeArc archives beside an Inno Setup installer go into the folders that the installer's script names, in the script's order. When the script is not clear about a folder, it stops.
- A plain program under a data file's name gets the name in its version block, or the one in a one-line text file beside it.

A password is used only when `Password.txt` or a readme beside the archive has it, the installer's script holds it, or `--note` gives it. One password is used per archive, never a list. A line `<archive name>: <password>` in `Password.txt` settles it when there are several. Passwords are left out of step lines, errors and diagnostics. `innoextract` reads its password from its input and `go-unarc` from its environment. `7z`, `unar` and FreeArc's own `unarc` take theirs as an option, which other programs of the same user can see while they run.

The tools read files that nobody has checked, so `confined.py` runs each of them without a shell and shut in by macOS's `sandbox-exec`. Everything is forbidden but this: reading the package, the plain files directly beside it (further volumes and cabinets), the tool with its libraries and macOS's own; writing into the tool's new folder. There is no network, and no way to start a program, to reach the Finder or the clipboard, or to send Apple events. Where the sandbox does not work, no tool is run and Homeport says so; `.zip` files still open, as Homeport reads them itself. `tests/python/test_peel.py` tries all of this from inside.

Names, links, file count, size (100,000 files and 64 GB a layer) and free disk space are checked before unpacking and again on what was written. A tool that takes too long, or more memory than the player's setting allows (usually a quarter of the Mac's memory, at least 4 GB), is stopped. `innoextract` goes on after some errors and ends as if all were well: what it lists must be there afterwards, and its warnings about checksums and encryption count as failures. When the chain stops, the report says why, what was opened before, and what to do.
