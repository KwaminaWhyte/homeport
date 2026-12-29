#!/usr/bin/env bash
# run.sh <Homeport.app> <ski32.exe> [other options of flows.swift, such as: -other game.exe, -download yes]
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd) app=$(cd "$1" && pwd) ski=$(cd "$(dirname "$2")" && pwd)/$(basename "$2")
shift 2
work=$(mktemp -d)
trap 'rm -r "$work"' EXIT
cp -cR "$app" "$work/Flows.app"
swiftc -parse-as-library -target arm64-apple-macos13 -o "$work/Flows.app/Contents/MacOS/Homeport" \
    "$here/flows.swift" "$here"/../window/{Library,Maker,Diary,Works,GameSettings,Saves,MacCheck,Freezes,HowItRuns}.swift
plutil -replace CFBundleIdentifier -string local.homeport.flows "$work/Flows.app/Contents/Info.plist" # not the player's own preferences
# Two test recipes: one valid test game (same exe as SkiFree) for re-making/foreign-app/refresh checks, one broken
# recipe to check that Swift surfaces recipe problems instead of dropping them.
/usr/bin/python3 - "$work/Flows.app/Contents/Resources/parts/games" <<'PY'
import json, os, sys
folder = sys.argv[1]
ski = json.load(open(os.path.join(folder, 'skifree.json')))
test = dict(ski)
test.update(id='zztest', title='Zz Test', maker='Test', year=2000, about='A test game recipe.', known='', tint='336699',
            files=['data/**'], may_lack=['optional.txt'], keys=[])
test.pop('download', None)
test['program'] = dict(ski['program'], path='ski32.exe')
json.dump(test, open(os.path.join(folder, 'zztest.json'), 'w'))
broken = {'id': 'zzbroken', 'title': 'Broken', 'maker': 'Test', 'year': 2000, 'about': 'Broken recipe', 'known': '',
          'program': {'path': 'x.exe', 'sha256': 'bad', 'version': '1'}, 'files': [], 'keys': []}
json.dump(broken, open(os.path.join(folder, 'zzbroken.json'), 'w'))
PY
# And a game for 64-bit Windows, built here with the compiler of tests/windows64. It takes a path that begins with /U for an option.
wide=() tests=$here/../../tests/windows64
mkdir -p "$work/wide/data" "$work/headers"
if (cd "$tests" && ./build.sh "$work/wide/module_one.dll" "$work/headers" /dll:yes /entry:DllMain imports/module_one.def module_one.cpp tiny_runtime.cpp &&
    ./build.sh "$work/wide/WideGame.exe" "$work/headers" ../../app/tests/wide_game.cpp tiny_runtime.cpp) 2> "$work/wide.log"; then
    printf 6 > "$work/wide/data/level.txt"
    cat > "$work/Flows.app/Contents/Resources/parts/games/zzwide.json" <<JSON
{"id": "zzwide", "title": "Zz Wide", "maker": "Test", "year": 2000, "about": "A 64-bit test game.", "known": "", "keys": [],
 "program": {"path": "WideGame.exe", "sha256": "$(shasum -a 256 "$work/wide/WideGame.exe" | cut -d' ' -f1)", "version": "1"},
 "files": ["data/**"], "modules": ["module_one.dll"], "picture": {"at": 1000}, "exit_codes": [0]}
JSON
    wide=(-wide "$work/wide")
else
    [[ $? == 3 ]] || { cat "$work/wide.log"; echo 'FAILED  the 64-bit test game did not build'; exit 1; }
    echo 'skipped the 64-bit game: brew install llvm@22 lld@22'
fi
codesign --force --sign - "$work/Flows.app"
mkdir "$work/made" "$work/temporary"
TMPDIR=$work/temporary/ "$work/Flows.app/Contents/MacOS/Homeport" -folder "$work/made" -support "$work/support" -ski "$ski" ${wide[@]+"${wide[@]}"} "$@"
left=$(ls -A "$work/temporary" "$work/made" | grep -E 'homeport-|\.making-' || true)
[[ -z $left ]] || { echo "FAILED  left behind: $left"; exit 1; }
echo 'ok      nothing left behind'
codesign --verify --deep --strict "$work/Flows.app" || { echo 'FAILED  the app changed itself'; exit 1; }
echo 'ok      the app is as it was'
# The tools that open packages are inside and start shut in as peel.py runs them, where Homebrew and the home folder are out of reach.
parts=$work/Flows.app/Contents/Resources/parts
env -i PATH=/usr/bin:/bin "$parts/python/bin/python3" -I -B - "$parts" "$work/temporary" <<'PY'
import os, subprocess, sys
parts, temporary = sys.argv[1:]
sys.path.insert(0, parts)
import confined, peel
starts = {'7z': ['i'], 'unar': ['--version'], 'lsar': ['--version'], 'innoextract': ['--version'], 'unshield': ['-V'], 'sfextract': ['--help'], 'go-unarc': ['--help']}
for name in peel.TOOLS:
    path = peel.find_tool(name) or ''
    if not path.startswith(os.path.join(parts, 'tools') + os.sep):
        sys.exit(f'FAILED  {name} is not inside Homeport: {path!r}')
    run = subprocess.run(confined.command(confined.Tool(path), starts[name], os.path.join(parts, 'icon'), None, temporary), stdin=subprocess.DEVNULL, capture_output=True, text=True, cwd='/')
    said = run.stdout + run.stderr
    if run.returncode not in (0, 1, 2) or len(said) < 6 or 'Library not loaded' in said or 'Traceback' in said or 'not permitted' in said:
        sys.exit(f'FAILED  {name} does not start by itself: {said[:300]}')
print('ok      the tools that open packages are inside, and start without Homebrew')
PY
codesign --verify --deep --strict "$work/Flows.app" || { echo 'FAILED  the tools changed the app'; exit 1; }
# Nobody who gets the app learns the name or the folders of whoever built it.
told=$(LC_ALL=C grep -rlaF -e "$HOME/" -e "$(cd "$here/../.." && pwd)" "$work/Flows.app" || true)
[[ -z $told ]] || { echo "FAILED  paths of this Mac are in: $told"; exit 1; }
echo 'ok      no paths of this Mac in the app'
