#!/bin/zsh
# speed.sh <Homeport.app> [the longest hold allowed, in milliseconds]: how long the window is busy when the player goes from page to page.
# Every game on the list is there, as an app that has only its description and a picture as large as a game's. Nothing is seen on the
# screen, and nothing of the player's own is read. SAMPLE=<file> also writes what the main thread did meanwhile.
set -e; setopt extended_glob
app=${1:A} here=${0:A:h}; shift
work=$(mktemp -d); trap 'rm -rf "${work:?}"' EXIT
mkdir -p "$work/Speed.app/Contents/"{MacOS,Resources} "$work/home/Applications"
ln -s "$app/Contents/Resources/parts" "$work/Speed.app/Contents/Resources/parts"
"$app/Contents/Resources/parts/python/bin/python3" -IB - "$app/Contents/Resources/parts" "$work/home/Applications" <<'PY'
import glob, json, os, plistlib, random, struct, sys, zlib
parts, folder = sys.argv[1:]
version = open(f'{parts}/version').read().strip()
wide, high = 1280, 960
def png(seed):
    luck = random.Random(seed)
    row = bytearray()
    for x in range(wide): row += bytes(((x * 200 // wide + seed * 40) % 256, luck.randrange(90), luck.randrange(200)))
    rows = b''.join(b'\0' + bytes(row[3 * (y * 7 % wide):] + row[:3 * (y * 7 % wide)]) for y in range(high))
    part = lambda kind, data: struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    return b'\x89PNG\r\n\x1a\n' + part(b'IHDR', struct.pack('>IIBBBBB', wide, high, 8, 2, 0, 0, 0)) + part(b'IDAT', zlib.compress(rows, 1)) + part(b'IEND', b'')
for seed, file in enumerate(sorted(glob.glob(f'{parts}/games/*.json'))):
    game = json.load(open(file))
    inside = f'{folder}/{game["id"]}.app/Contents'
    os.makedirs(f'{inside}/Resources')
    with open(f'{inside}/Info.plist', 'wb') as f:
        plistlib.dump({'CFBundleIdentifier': f'local.homeport.{game["id"]}', 'MadeFromGame': game['id'], 'HomeportParts': version, 'HomeportSettings': 4}, f)
    with open(f'{inside}/Resources/picture.png', 'wb') as f: f.write(png(seed))
PY
swiftc -O -wmo -parse-as-library -target arm64-apple-macos15 -o "$work/Speed.app/Contents/MacOS/Speed" "$here"/speed.swift "$here"/../window/*.swift~*HomeportApp.swift
CFFIXED_USER_HOME="$work/home" HOME="$work/home" "$work/Speed.app/Contents/MacOS/Speed" "$@" & program=$!
if [[ -n ${SAMPLE:-} ]]; then sleep 1; sample $program 20 1 -file "$SAMPLE" > /dev/null 2>&1 || true; fi
wait $program
