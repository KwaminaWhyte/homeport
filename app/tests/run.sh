#!/usr/bin/env bash
# run.sh <Homeport.app> <ski32.exe> [other options of flows.swift, such as: -other game.exe, -download yes]
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd) app=$(cd "$1" && pwd) ski=$(cd "$(dirname "$2")" && pwd)/$(basename "$2")
shift 2
work=$(mktemp -d)
trap 'rm -r "$work"' EXIT
"$here/window_macos14.sh"
cp -cR "$app" "$work/Flows.app"
swiftc -parse-as-library -target arm64-apple-macos13 -o "$work/Flows.app/Contents/MacOS/Homeport" \
    "$here"/flows{,_player,_workload}.swift "$here"/../window/{Library,Maker,Diary,Works,GameSettings,Saves,SavePlaces,MacCheck,Freezes,HowItRuns,SetUp,Copies,Playtime,LastTime,Renewal,Shortcuts,Workload}.swift
plutil -replace CFBundleIdentifier -string local.homeport.flows "$work/Flows.app/Contents/Info.plist" # not the player's own preferences
# Four test recipes: one valid test game (same exe as SkiFree) for re-making/foreign-app/refresh checks, one broken
# recipe to check that Swift surfaces recipe problems instead of dropping them, and two that the check stops: SkiFree
# asking for Vulkan in place of Windows' own calls, and SkiFree with the header of a .NET program.
/usr/bin/python3 - "$work/Flows.app/Contents/Resources/parts/games" "$ski" "$work" <<'PY'
import hashlib, json, os, struct, sys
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
data = open(sys.argv[2], 'rb').read()
net = bytearray(data)
struct.pack_into('<II', net, struct.unpack_from('<I', data, 0x3c)[0] + 24 + 96 + 14 * 8, 0x1000, 72)
for name, title, what in (('vulkan', 'Zz Vulkan', data.replace(b'KERNEL32.dll', b'vulkan-1.dll')), ('net', 'Zz Net', bytes(net))):
    assert what != data
    os.makedirs(os.path.join(sys.argv[3], 'doubt', name))
    with open(os.path.join(sys.argv[3], 'doubt', name, 'ski32.exe'), 'wb') as f:
        f.write(what)
    recipe = dict(test, id='zz' + name, title=title, program=dict(test['program'], sha256=hashlib.sha256(what).hexdigest()), files=[], may_lack=[])
    json.dump(recipe, open(os.path.join(folder, f'zz{name}.json'), 'w'))
PY
# And a game for 64-bit Windows with a 32-bit setup program, built here with the compilers of tests/windows64 and tests/windows. It takes a path that begins with /U for an option.
wide=() tests=$here/../../tests/windows64
mkdir -p "$work/wide/data" "$work/wide/Setup" "$work/headers"
if (cd "$tests" && ./build.sh "$work/wide/module_one.dll" "$work/headers" /dll:yes /entry:DllMain imports/module_one.def module_one.cpp tiny_runtime.cpp &&
    ./build.sh "$work/wide/WideGame.exe" "$work/headers" ../../app/tests/wide_game.cpp tiny_runtime.cpp &&
    cd ../windows && ./build.sh "$work/wide/Setup/Setup.exe" "$work/headers" ../../app/tests/small_setup.cpp tiny_runtime.cpp &&
    ./build.sh "$work/late.dll" "$work/headers" /dll:found_answer found_two.cpp) 2> "$work/wide.log"; then
    printf 6 > "$work/wide/data/level.txt"
    cat > "$work/Flows.app/Contents/Resources/parts/games/zzwide.json" <<JSON
{"id": "zzwide", "title": "Zz Wide", "maker": "Test", "year": 2000, "about": "A 64-bit test game.", "known": "", "keys": [],
 "program": {"path": "WideGame.exe", "sha256": "$(shasum -a 256 "$work/wide/WideGame.exe" | cut -d' ' -f1)", "version": "1"},
 "programs": [{"path": "setup/Setup.exe", "sha256": "$(shasum -a 256 "$work/wide/Setup/Setup.exe" | cut -d' ' -f1)", "role": "setup", "title": "Set up"}],
 "files": ["data/**"], "modules": ["module_one.dll"], "picture": {"at": 1000}, "exit_codes": [0]}
JSON
    wide=(-wide "$work/wide" -late "$work/late.dll") # and a DLL that SkiFree would ask for only while it is played
else
    [[ $? == 3 ]] || { cat "$work/wide.log"; echo 'FAILED  the 64-bit test game did not build'; exit 1; }
    echo 'skipped the 64-bit game: brew install llvm@22 lld@22'
fi
# A package with SkiFree in it, for a stand-in for 7z that takes 700 MB to open it.
"$app/Contents/Resources/parts/python/bin/python3" -B - "$here/../../tests/python" "$ski" "$work" <<'PY'
import os, shutil, sys
sys.path.insert(0, sys.argv[1])
import peel_fixtures
ski, work = sys.argv[2:]
os.makedirs(os.path.join(work, 'packed/loose'))
shutil.copyfile(ski, os.path.join(work, 'packed/loose/ski32.exe'))
os.makedirs(os.path.join(work, 'packed/one'))
with open(os.path.join(work, 'packed/one/game.7z'), 'wb') as f:
    f.write(b"7z\xbc\xaf'\x1c" + bytes(2000))
with open(ski, 'rb') as f:
    peel_fixtures.stand_ins(os.path.join(work, 'standins'), {'game.7z': {'tool': '7z', 'files': {'ski32.exe': f.read()}, 'swells': 700, 'for': 1}})
PY
codesign --force --sign - "$work/Flows.app"
mkdir "$work/made" "$work/temporary"
# The player's own preferences, wherever HOME points: nothing of the tests may come into being or change there.
player=$(/usr/bin/python3 -c 'import os, pwd; print(pwd.getpwuid(os.getuid()).pw_dir)')/Library/Preferences
of_tests() { find "$player" -maxdepth 1 -name 'local.homeport.flows*' -exec stat -f '%N %m %z' {} + | sort; }
before=$(of_tests)
TMPDIR=$work/temporary/ "$work/Flows.app/Contents/MacOS/Homeport" -store "$work/preferences" -folder "$work/made" -support "$work/support" -doubt "$work/doubt" -ski "$ski" -packed "$work/packed" -standins "$work/standins" ${wide[@]+"${wide[@]}"} "$@"
left=$(ls -A "$work/temporary" "$work/made" | grep -E 'homeport-|\.making-' || true)
[[ -z $left ]] || { echo "FAILED  left behind: $left"; exit 1; }
echo 'ok      nothing left behind'
sleep 2 # preferences are written a moment later
[[ $(of_tests) == "$before" ]] || { echo "FAILED  the tests wrote preferences into $player:"; of_tests; exit 1; }
echo 'ok      no preferences left behind'
codesign --verify --deep --strict "$work/Flows.app" || { echo 'FAILED  the app changed itself'; exit 1; }
echo 'ok      the app is as it was'
/usr/bin/python3 -IB "$here/least_macos.py" "$work/Flows.app"
# The tools that open packages are inside and start shut in as peel.py runs them, where Homebrew and the home folder are out of reach.
parts=$work/Flows.app/Contents/Resources/parts
env -i PATH=/usr/bin:/bin "$parts/python/bin/python3" -I -B - "$parts" "$work/temporary" <<'PY'
import os, subprocess, sys
parts, temporary = sys.argv[1:]
sys.path.insert(0, parts)
import confined, peel
starts = {'7z': ['i'], 'unar': ['--version'], 'lsar': ['--version'], 'innoextract': ['--version'], 'unshield': ['-V'], 'sfextract': ['--help'], 'go-unarc': ['--help'], 'farc': ['--version']}
for name in peel.TOOLS:
    path = peel.find_tool(name) or ''
    if not path.startswith(os.path.join(parts, 'tools') + os.sep):
        sys.exit(f'FAILED  {name} is not inside Homeport: {path!r}')
    run = subprocess.run(confined.command(confined.Tool(path), starts[name], os.path.join(parts, 'icon'), None, temporary), stdin=subprocess.DEVNULL, capture_output=True, text=True, cwd='/')
    said = run.stdout + run.stderr
    if run.returncode not in (0, 1, 2) or len(said) < 6 or 'Library not loaded' in said or 'Traceback' in said or 'not permitted' in said:
        sys.exit(f'FAILED  {name} does not start by itself: {said[:300]}')
# fogg's CLS plug-in, loaded by farc: a made-up stream exercises literals, a raw BALR2 definition and reference, an
# escape record, and a tagged Vorbis stream whose FSB5 recipe restores to known bytes. No game data is used.
import base64, ctypes, struct
def ocrc(data):
    c = 0
    for x in data:
        c ^= x << 24
        for _ in range(8):
            c = ((c << 1) ^ 0x04C11DB7) & 0xffffffff if c & 0x80000000 else (c << 1) & 0xffffffff
    return c
def page(pkts, flags, seq):
    segs, body = bytearray(), b''
    for packet in pkts:
        n = len(packet)
        while n >= 255:
            segs.append(255); n -= 255
        segs.append(n); body += packet
    h = bytearray(b'OggS\0' + bytes([flags]) + struct.pack('<qIII', 0, 1, seq, 0) + bytes([len(segs)]) + bytes(segs) + body)
    h[22:26] = b'\0' * 4; h[22:26] = struct.pack('<I', ocrc(h))
    return bytes(h)
orig = b'FSB5' + bytes(range(11, 101)); head, suffix, audio = orig[:50], orig[-45:], b'abc'
restored = head + struct.pack('<H', len(audio)) + audio + suffix
recipe = b'FBR1' + struct.pack('<IQQQII', 0, len(restored), len(head), len(suffix), 1, ocrc(restored)) + b'\0' * 8 + head + suffix
tag = b'FSB5_RT_V1=' + base64.b64encode(recipe)
comment = b'\x03vorbis' + struct.pack('<I', 25) + b'wwise_ogg FSB5 reversible' + struct.pack('<I', 1) + struct.pack('<I', len(tag)) + tag + b'\x01'
ident = b'\x01vorbis' + struct.pack('<I', 0) + bytes([1]) + struct.pack('<I', 44100) + b'\0' * 12 + bytes([0xb8, 1])
ogg = page([ident], 2, 0) + page([comment], 0, 1) + page([b'\x05vorbis' + b'\0' * 20], 0, 2) + page([audio], 4, 3)
def balr2(payload, layout, expanded=None):
    expanded = len(payload) if expanded is None else expanded
    h = bytearray(64); h[:16] = bytes.fromhex('89575742414c52321a0d0aa7650391c8')
    struct.pack_into('<IIQQQ', h, 16, 2, 0, expanded, len(payload), len(layout))
    struct.pack_into('<III', h, 48, ocrc(payload), ocrc(layout), ocrc(payload))
    struct.pack_into('<I', h, 60, ocrc(h[:60]))
    return bytes(h) + layout + payload
block = balr2(ogg, b'\x02' + struct.pack('<QQQ', 1, 0, len(ogg)))
ref = balr2(b'', b'\x03' + struct.pack('<QQQ', 1, 0, len(ogg)), 0)
esc_payload = b'escape me'
escape = bytes.fromhex('8957574f474752541a0d0ad47b31e692') + struct.pack('<QI', len(esc_payload), ocrc(esc_payload)) + esc_payload
stream = b'hello' + block + escape + ref + b'world'
expected = b'hello' + restored + esc_payload + restored + b'world'
lib = ctypes.CDLL(os.path.join(parts, 'tools', 'cls-fogg.dylib'))
CB = ctypes.CFUNCTYPE(ctypes.c_int, ctypes.c_void_p, ctypes.c_int, ctypes.c_void_p, ctypes.c_int)
at, out = [0], bytearray()
@CB
def callback(inst, op, ptr, n):
    if op == 1:
        chunk = stream[at[0]:at[0] + n]; at[0] += len(chunk); ctypes.memmove(ptr, chunk, len(chunk)); return len(chunk)
    if op == 2:
        out.extend(ctypes.string_at(ptr, n)); return n
    return -2
lib.ClsMain.argtypes = [ctypes.c_int, CB, ctypes.c_void_p]
if lib.ClsMain(2, callback, None) != 0 or bytes(out) != expected:
    sys.exit('FAILED  cls-fogg.dylib did not decode the made-up fogg stream')
farc = peel.find_tool('farc')
run = subprocess.run(confined.command(confined.Tool(farc), ['--plugin-dir', os.path.dirname(farc), 'codecs'], os.path.join(parts, 'icon'), None, temporary),
                     stdin=subprocess.DEVNULL, capture_output=True, text=True, cwd='/')
if run.returncode or 'fogg' not in run.stdout or 'available: true' not in run.stdout:
    sys.exit(f'FAILED  farc did not load the fogg plug-in shut in: {run.stdout[:300]} {run.stderr[:300]}')
print('ok      the tools that open packages are inside, and start without Homebrew; farc loads the fogg plug-in')
PY
codesign --verify --deep --strict "$work/Flows.app" || { echo 'FAILED  the tools changed the app'; exit 1; }
# Nobody who gets the app learns the name or the folders of whoever built it.
/usr/bin/python3 -IB "$here/../own_paths.py" "$work/Flows.app" "$(cd "$here/../.." && pwd)" || { echo 'FAILED  paths of this Mac are in the app'; exit 1; }
echo 'ok      no paths of this Mac in the app'
library=Contents/Resources/parts/libraries/libfluidsynth.3.dylib
printf '/Users/%s/some.sf2' "$(id -un)" >> "$work/Flows.app/$library"
told=$(/usr/bin/python3 -IB "$here/../own_paths.py" "$work/Flows.app" 2>&1) && { echo 'FAILED  a path of this Mac is not noticed'; exit 1; }
[[ $told == "$library holds a path of this Mac: "* && $told != *$'\n'* ]] || { echo "FAILED  the file with the path is not named: $told"; exit 1; }
echo 'ok      a path of this Mac in a library is noticed'
