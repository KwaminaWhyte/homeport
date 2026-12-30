#!/usr/bin/env python3
"""least_macos.py <Homeport.app>: the oldest macOS that a game's app names must be one that everything in it is built for."""
import glob, os, re, struct, sys

VERSION_MIN_MACOSX, BUILD_VERSION = 0x24, 0x32


def built_for(path):
    """The oldest macOS of a Mach-O file, as (15, 0)."""
    with open(path, 'rb') as f:
        data = f.read(1 << 16)
    if data[:4] != b'\xcf\xfa\xed\xfe':
        sys.exit(f'FAILED  {path} is not a 64-bit Mach-O file')
    at = 32
    for _ in range(struct.unpack_from('<I', data, 16)[0]):
        command, size = struct.unpack_from('<II', data, at)
        if command in (BUILD_VERSION, VERSION_MIN_MACOSX):
            version = struct.unpack_from('<I', data, at + (12 if command == BUILD_VERSION else 8))[0]
            return version >> 16, version >> 8 & 255
        at += size
    sys.exit(f'FAILED  {path} does not say which macOS it is built for')


parts = os.path.join(sys.argv[1], 'Contents/Resources/parts')
with open(os.path.join(parts, 'make_game.py'), encoding='utf-8') as f:
    said = tuple(map(int, re.search(r"'LSMinimumSystemVersion': '(\d+)\.(\d+)'", f.read()).groups()))
files = [*glob.glob(parts + '/libraries/*.dylib'), parts + '/runner', parts + '/runner64']
newest, name = max((built_for(path), os.path.basename(path)) for path in files)
if newest != said:
    sys.exit(f'FAILED  a game\'s app says macOS {said[0]}.{said[1]}, and {name} is built for {newest[0]}.{newest[1]}')
print(f'ok      a game\'s app asks for macOS {said[0]}.{said[1]}, which all {len(files)} parts are built for')
