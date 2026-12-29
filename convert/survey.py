#!/usr/bin/env python3
"""survey.py file.exe [more.exe ...]: what a Windows game needs, and which of it the converter has.

It only reads the files, it never runs them. Exit code 0: every part is there. 1: something is missing.
--calls lists the missing Windows calls, with a * on those the kit lacks too. --json prints everything for other programs.
"""
import argparse
import glob
import json
import math
import os
import re
import struct
import sys

import pefile

from convert import BRIDGED_LIBRARIES, KNOWN_DLLS, UNSUPPORTED_LIBRARIES, direct3d_versions, draws_with_direct3d, import_name

HERE = os.path.dirname(os.path.abspath(__file__))
WORKS, PART, OPTIONAL, MISSING, NEVER = 'works', 'partly', 'optional', 'missing', 'never'
# OPTIONAL: not there yet, and most games that ask for it play without it.

KIT = 'games built from source have it'
DIRECT3D_NOTE = 'D7VK on DXVK; no retained mode (d3drm)'

# What a game uses, told by the libraries it asks for: kind, name, library names, how far the converter is with it, and a note.
LIBRARIES = [
    ('graphics', 'GDI', 'gdi32|msimg32', WORKS),
    ('graphics', 'DirectDraw', 'ddraw', PART, 'every version of its interfaces; no overlays or video ports'),
    ('graphics', 'Direct3D 3 to 7', 'd3dim|d3dim700', PART, DIRECT3D_NOTE),
    ('graphics', 'Direct3D retained mode', 'd3drm', MISSING, 'not implemented'),
    ('graphics', 'Direct3D 8', 'd3d8', PART, 'DXVK host, every interface; shipped games play; no high-order patches'),
    ('graphics', 'D3DX9', r'd3dx9.*', PART, 'texture loading and a small HLSL compiler; broader D3DX9 surface/assembler API is incomplete'),
    ('graphics', 'Direct3D 9', r'd3d9', PART, 'DXVK host, basic D3DX calls and a small HLSL compiler'),
    ('graphics', 'Direct3D 10', r'd3d10(_1|core)?', PART, 'DXVK host; no effects framework (ID3D10Effect), no HLSL compiler for shader model 4, no geometry shaders or stream output on a Mac'),
    ('graphics', 'D3DX10', r'd3dx10.*', MISSING, 'not implemented yet; ship the DLL beside the exe so it is converted as a module'),
    ('graphics', 'Direct3D 11', r'd3d11|d3dx11.*|dxgi', PART, 'DXVK host; no geometry shaders or stream output on MoltenVK; real-window resize/fullscreen untested'),
    ('graphics', 'D3DCompiler shaders', r'd3dcompiler.*', PART, 'D3DReflect bridge; shader compiler/assembler coverage is incomplete'),
    ('graphics', 'Direct3D 12', 'd3d12', PART, 'feature level 11_0 without geometry shaders, tessellation or queries; most games with it are 64-bit, whose bridge does not have it yet'),
    ('graphics', 'OpenGL', 'opengl32|glu32|glut32|freeglut', MISSING), ('graphics', 'Vulkan', 'vulkan-1', MISSING),
    ('graphics', '3dfx Glide', r'glide.*', MISSING), ('graphics', 'GDI+', 'gdiplus', MISSING),
    ('sound', 'DirectSound', 'dsound', WORKS),
    ('sound', 'Windows multimedia', 'winmm', PART, 'wave sound in and out, MIDI via FluidSynth, MCI for wave files only'),
    ('sound', 'Miles Sound System', r'mss\d*|miles.*', PART, 'ship the DLL beside the exe so it is converted as a module; callbacks are not bridged'),
    ('sound', 'XAudio 2', r'xaudio2.*|x3daudio.*|xapofx.*', PART, 'every version, with its effects and X3DAudio; no xWMA or XMA sounds, for which macOS has no decoder, and no XACT'),
    ('input', 'DirectInput', r'dinput8?', WORKS), ('input', 'XInput', r'xinput.*', WORKS),
    ('network', 'DirectPlay', r'dplay.*|dpnet', PART), ('network', 'Winsock', 'wsock32|ws2_32', WORKS),
    ('network', 'web', 'wininet|urlmon', MISSING, 'WinINet and URLMon are not bridged'),
    ('network', 'web', 'winhttp|dnsapi', OPTIONAL, 'WinHTTP and DNS questions are not bridged; a call to them stops the game'),
    ('video', 'Video for Windows', 'avifil32|msvfw32|msacm32', PART, 'wave/MIDI/mmio and acm stubs; codecs are not provided'),
    ('video', 'Bink video', r'bink\w*', PART, 'ship the DLL beside the exe so it is converted as a module; Bink audio callbacks are not bridged'),
    ('video', 'DirectShow', 'quartz', PART, 'plays a film file in the window (kit/src/dshow); no filters or pins'),
    ('video', 'Media Foundation', 'mfplat|mfreadwrite|mf', OPTIONAL, 'films only; a game that starts Media Foundation stops there'),
    ('system', 'COM', 'ole32|oleaut32|oleacc|oledlg', PART), ('system', 'common controls', 'comctl32|comdlg32|uxtheme', PART),
    ('system', 'PhysX', r'physx.*|cudart.*', PART, 'ship the DLLs beside the exe so they are converted as modules'),
    ('system', 'scripts and web pages', 'mshtml|shdocvw|jscript|vbscript', OPTIONAL, 'not bridged'),
    ('anti-cheat', 'anti-cheat', r'easyanticheat.*|beclient.*|xigncode.*|npggnt.*|vgc|vgk', NEVER),
]
# The same for 64-bit programs, whose bridge (convert/bridge64_*.cpp) is younger. What is not here has the state above.
LATER = 'not bridged for 64-bit programs yet'
LIBRARIES_64 = {
    'D3DX9': (PART, 'pictures and mathematics; no shader compiler, meshes, fonts or sprites'), 'Direct3D 9': (PART, 'DXVK'),
    'Direct3D 11': (PART, 'DXVK; no geometry shaders or stream output on MoltenVK'),
    'Direct3D 3 to 7': (MISSING, LATER), 'Direct3D 8': (MISSING, LATER), 'Direct3D 10': (MISSING, LATER), 'Direct3D 12': (MISSING, LATER),
    'D3DCompiler shaders': (MISSING, LATER), 'Winsock': (PART, 'younger than the one for 32-bit programs'), 'DirectPlay': (MISSING, LATER), 'DirectShow': (MISSING, LATER),
    'Video for Windows': (MISSING, LATER),
}
SYSTEM = r'kernel32|user32|gdi32|advapi32|shell32|shlwapi|version|imm32|psapi|dbghelp|setupapi|winspool|rpcrt4|secur32|iphlpapi|hid|crypt32|ntdll|kernelbase|mpr|wintrust|bcrypt|powrprof|userenv|dwmapi|shcore|normaliz|api-ms-win.*|ext-ms-.*'
# Microsoft's runtime libraries, by the number in their names: one free package has all of a year's. Only those years whose
# package Homeport can open (app/runtimes.py).
REDISTRIBUTABLES = {'80': 2005, '90': 2008, '100': 2010}
REDISTRIBUTED = r'(?:msvcr|msvcp|mfc|atl|vcomp|vcruntime|concrt)(\d{2,3})(?:u|enu|_1|_2)?'
RUNTIME = r'msvcrt|msvcr\d+d?|msvcp\d+d?|vcruntime\d+(_1)?d?|ucrtbased?|mfc\d+u?d?|mfc\d+.*|atl\d*|crtdll|libgcc.*|libstdc.*|libwinpthread.*'
# A library that comes with the game is code to convert too. These have a Mac version of their own that could take its place.
REPLACEABLE = r'sdl2?|sdl2?_(mixer|image|net|ttf)|sdl3.*|openal32|soft_oal|lib(ogg|vorbis|flac|opus|mpg123|mad|png|jpeg|z|freetype|intl|iconv|glib|pcre|gomp).*|zlib1?|libz.*|fmod.*|bass.*|glfw3?|lua\d*|steam_api(64)?|freetype\d*|xvidcore|libcurl.*|sqlite3'
# Protection and packing, told by section names.
SECTIONS = [(r'upx\d|\.upx.*', 'packed with UPX', MISSING), (r'\.aspack|\.adata|\.petite|\.mpress.*|pec\d?|\.pecompact.*', 'packed', MISSING),
            (r'\.bind', "Steam's wrapper (SteamStub)", NEVER), (r'\.vmp\d|\.themida|\.winlice', 'VMProtect or Themida', NEVER), (r'\.cms_[td]|\.securom', 'SecuROM', NEVER),
            (r'stxt\d+|stlport_', 'SafeDisc', NEVER), (r'\.sforce\d*', 'StarForce', NEVER), (r'\.arch|\.srdata|\.xpdata|\.xtls|\.xcode|denuvo.*', 'Denuvo or similar', NEVER)]
# Engines, told by the files beside the game. Many have a Mac version that can run the game's data.
ENGINES = [('UnityPlayer.dll|*_Data/Managed|*_Data/globalgamemanagers', 'Unity'), ('Engine/Binaries|*/Binaries/Win64|*/Binaries/Win32', 'Unreal'),
           ('*.pck', 'Godot'), ('data.win', 'GameMaker'), ('RGSS*.dll|*.rgssad|*.rgss2a|*.rgss3a', 'RPG Maker (XP to VX Ace)'), ('RPG_RT.exe', 'RPG Maker 2000 or 2003'),
           ('nw.dll|www/js/rpg_*.js|js/rmmz_*.js', 'web page in a window (NW.js, RPG Maker MV or MZ)'), ('resources/app.asar', 'web page in a window (Electron)'),
           ('renpy', "Ren'Py"), ('*.wad', 'Doom'), ('id1/pak0.pak', 'Quake'), ('baseq?/pak0.pk?', 'Quake 2 or 3'), ('hl.exe', 'GoldSrc'), ('*/gameinfo.txt', 'Source'),
           ('love.dll', 'LÖVE'), ('Adobe AIR', 'Adobe AIR'), ('acsetup.cfg|*.ags', 'Adventure Game Studio'), ('xna*|Microsoft.Xna*|MonoGame*|FNA.dll', 'XNA or MonoGame')]


def bridge_calls():
    """The Windows calls a converted game can make."""
    names = set()
    for path in glob.glob(f'{HERE}/*.cpp'):
        if '64' in os.path.basename(path): # for 64-bit programs
            continue
        with open(path, encoding='utf-8') as f:
            text = f.read()
        names.update(re.findall(r'\b(?:CALL|OWN|BUFFERS)\((\w+)[,)]', text))
        names.update(re.findall(r'\{"([^\":]+)",\s*(?!nullptr)', text))
    return names


def bridge_calls_64():
    """The same for a 64-bit program."""
    from convert64 import bridge_names
    return bridge_names()


def kit_calls():
    """The Windows calls a game built from source can make."""
    names = set()
    for path in glob.glob(f'{HERE}/../kit/src/**/*.[ch]*', recursive=True):
        with open(path, encoding='utf-8', errors='replace') as f:
            text = f.read()
        names.update(re.findall(r'^(?!\s|#|//|static|extern).*\b(?:WINAPI|APIENTRY|WINAPIV|PASCAL|WSAAPI)\s+(?:GDI_API\()?(\w+)\)?\([^;{]*\)\s*(?:$\s*)?\{', text, re.M))
        names.update(re.findall(r'^#define (Interlocked\w+)\(', text, re.M))
    return names


def is_one(name, pattern):
    return re.fullmatch(pattern, name, re.I) is not None


def entropy(data):
    if not data:
        return 0.0
    counts = [data.count(bytes([b])) for b in range(256)]
    return -sum(n / len(data) * math.log2(n / len(data)) for n in counts if n)


def engine_of(folder):
    for patterns, name in ENGINES:
        if any(glob.glob(os.path.join(glob.escape(folder), p)) for p in patterns.split('|')):
            return name
    return None


def direct3d_users(path, data, folder, siblings):
    """(file name, versions) of the program and the libraries beside it that ask for Direct3D 3 to 7."""
    users = [(os.path.basename(path), direct3d_versions(data))]
    for name in siblings:
        stem, extension = os.path.splitext(name.lower())
        if extension in ('.dll', '.ocx', '.asi') and stem not in BRIDGED_LIBRARIES and stem != 'd3drm':
            try:
                with open(os.path.join(folder, name), 'rb') as f:
                    users.append((name, direct3d_versions(f.read())))
            except OSError:
                pass
    return [(name, versions) for name, versions in users if versions]


def writes_code(folder):
    """What beside the game makes new machine code while it runs, which cannot be converted ahead of time."""
    root = glob.escape(folder)
    if any(glob.glob(os.path.join(root, p)) for p in ('*_Data/Mono*/mono*.dll', '*_Data/Mono*/*/mono*.dll', 'Mono*/mono*.dll', 'Mono*/*/mono*.dll', 'mono*.dll')):
        return 'Mono'
    return None


def old_program(data):
    """What a program that is not a PE file is."""
    if data[:2] != b'MZ':
        return 'not a Windows program'
    at = struct.unpack_from('<I', data, 0x3c)[0] if len(data) > 0x40 else 0
    kind = data[at:at + 2] if 0x40 <= at < len(data) - 2 else b''
    if kind == b'NE':
        return '16-bit Windows program'
    if kind in (b'LE', b'LX') or b'DOS/4G' in data or b'PMODE/W' in data:
        return '32-bit DOS program'
    return 'DOS program'


def shipped_modules(folder):
    """Stems of the .dll and .ocx files beside the game and in its subfolders, and their extensions."""
    found = {}
    try:
        for _, _, names in os.walk(folder):
            for name in names:
                stem, extension = os.path.splitext(name.lower())
                if extension in ('.dll', '.ocx'):
                    found.setdefault(stem, set()).add(extension)
    except OSError:
        pass
    return found


def shipped_name(stem, shipped):
    extensions = shipped.get(stem, {'.dll'})
    return stem + ('.ocx' if '.dll' not in extensions and '.ocx' in extensions else '.dll')


def imports(pe):
    out = []
    for table in ('DIRECTORY_ENTRY_IMPORT', 'DIRECTORY_ENTRY_DELAY_IMPORT'):
        for entry in getattr(pe, table, []):
            library = re.sub(r'\.(dll|drv|ocx)$', '', entry.dll.decode('latin-1').lower())
            out.append((library, [import_name(entry.dll, i) for i in entry.imports]))
    return out


def feature_state(used, have, kit):
    """How far the converter is with a group of imported calls."""
    missing = {n for n in used if not n.startswith('#') and n not in have}
    if not missing:
        return WORKS
    if missing != set(used) or all(n in kit for n in missing):
        return PART
    return MISSING


def package_findings(lower_names):
    markers = {'password.txt', 'data_xe.bin', 'data_so.bin'}
    wrappers = [n for n in lower_names if n in markers or n.startswith(('step 0 -', 'step 1 -', 'step 2 -', 'step 3 -'))
                or n.endswith(('.catalyst', '.rar', '.7z', '.iso'))]
    return wrappers


def survey(path, have, kit):
    with open(path, 'rb') as f:
        data = f.read()
    found = []  # kind, what, state, more
    add = lambda kind, what, state, more='': found.append({'kind': kind, 'what': what, 'state': state, 'more': more})
    result = {'file': path, 'size': len(data), 'found': found, 'missing_calls': {}}
    folder = os.path.dirname(os.path.abspath(path))
    try:
        siblings = sorted(os.listdir(folder))
    except OSError:
        siblings = []
    lower_siblings = {name.lower() for name in siblings}
    if engine := engine_of(folder):
        hard = engine in ('Unity', 'Unreal', 'Source', 'GoldSrc')
        add('engine', engine, PART, 'its Windows shaders and machine code need the maker' if hard else 'try the Mac version of the engine with this game\'s data')
    if maker := writes_code(folder):
        add('code', maker, MISSING, 'it compiles the game\'s own code while it runs; the converter needs all code beforehand')
    try:
        pe = pefile.PE(data=data)
    except pefile.PEFormatError:
        what = old_program(data)
        if package_findings(lower_siblings):
            add('package', 'repack or installer wrapper', MISSING, 'open the archive or installer first; never run what is in it')
        add('processor', what, MISSING, {'D': 'DOSBox runs these', '3': 'DOSBox runs these'}.get(what[0], '') if 'DOS' in what else '')
        if any('dosbox' in n or n.endswith(('.conf', '.bat')) for n in lower_siblings):
            add('engine', 'DOSBox or wrapper bundle', MISSING, 'run the DOS data in DOSBox; do not convert the launcher exe')
        return result
    net = pe.OPTIONAL_HEADER.DATA_DIRECTORY[14].VirtualAddress if len(pe.OPTIONAL_HEADER.DATA_DIRECTORY) > 14 else 0
    machine = {0x14c: '32-bit x86', 0x8664: '64-bit x86', 0xaa64: '64-bit ARM'}.get(pe.FILE_HEADER.Machine, hex(pe.FILE_HEADER.Machine))
    if net:
        add('processor', '.NET', MISSING, 'not machine code: it needs a .NET that runs on the Mac, not a converter')
    else:
        add('processor', machine, {0x14c: WORKS, 0x8664: PART}.get(pe.FILE_HEADER.Machine, MISSING),
            'it converts and runs, but its Windows calls have a bridge of their own that lacks more than the one for 32-bit programs' if pe.FILE_HEADER.Machine == 0x8664 else '')
    known, bridged = LIBRARIES, BRIDGED_LIBRARIES
    if pe.FILE_HEADER.Machine == 0x8664 and not net:
        from convert64 import BRIDGED64 as bridged
        have = bridge_calls_64()
        known = [(kind, what, pattern, *(LIBRARIES_64.get(what) or (state, *note))) for kind, what, pattern, state, *note in LIBRARIES]
    sections = [s.Name.rstrip(b'\0').decode('latin-1') for s in pe.sections]
    for pattern, what, state in SECTIONS:
        if any(is_one(s, pattern) for s in sections):
            add('protection', what, state)
    asked = imports(pe)
    code = [s for s in pe.sections if s.Characteristics & 0x20000000 and s.SizeOfRawData]
    if not net and code and not any(f['kind'] == 'protection' for f in found) and entropy(code[0].get_data()[:1 << 20]) > 7.2:
        add('protection', 'code that is packed or encrypted', MISSING)
    beside = shipped_modules(folder)
    packages = {}  # year -> the libraries of it that are not here
    direct3d = draws_with_direct3d({library for library, _ in asked}, data)
    def as_needed(kind, state, by_name):
        """A missing part matters less when the game only looks for it, or can draw another way."""
        if state != MISSING:
            return state
        return OPTIONAL if (direct3d if kind == 'graphics' else by_name) else state
    seen, own, spare, copies, unknown = set(), [], [], [], {}
    everything = data.lower()
    for library, names in asked:
        system = library in bridged or is_one(library, SYSTEM) or any(is_one(library, p) for _, _, p, *_ in known)
        for kind, what, pattern, state, *note in known:
            if is_one(library, pattern) and what not in seen:
                seen.add(what)
                second = kind == 'graphics' and what in ('OpenGL', 'Vulkan', '3dfx Glide')
                add(kind, what, as_needed(kind, state, False) if second else state, *note)
        year = REDISTRIBUTABLES.get(match[1]) if (match := re.fullmatch(REDISTRIBUTED, library)) else None
        if year and library not in bridged and library not in beside:
            packages.setdefault(year, []).append(f'{library}.dll')
        elif is_one(library, RUNTIME):
            if library in bridged:
                add('library', f'{library}.dll', PART, 'bridged CRT path; newer MSVC/UCRT APIs may still be missing')
            elif library in beside:
                add('library', shipped_name(library, beside), PART, 'shipped with the game; converted as a module with the exe')
            else:
                add('library', f'{library}.dll', MISSING, 'not beside the exe; put it beside the exe so it is converted as a module')
        elif library in bridged:
            pass
        elif is_one(library, REPLACEABLE):
            spare.append(library)
        elif not system:
            own.append(library)
        if library in beside and system:
            if library in bridged:
                copies.append((library, 'known' if library in KNOWN_DLLS else 'proxy'))
            else:
                copies.append((library, 'own'))
        if system and (library in bridged or library not in beside) and (lacking := [n for n in names if n not in have and not (n.startswith('#') and library.upper() + n in have)]):
            unknown[library] = lacking
    package = 'x86' if pe.FILE_HEADER.Machine == 0x14c else 'x64'
    for year, names in sorted(packages.items()):
        add('runtime', f'Microsoft Visual C++ {year} libraries', MISSING, f'{", ".join(sorted(names))}: put the free vcredist_{package}.exe of {year} beside the game')
        found[-1]['libraries'] = sorted(names)
    if not net and pe.FILE_HEADER.Machine == 0x14c and (users := direct3d_users(path, data, folder, siblings)):
        numbers = [str(v) for v in sorted({v for _, versions in users for v in versions})]
        told = f'version{"s" if numbers[1:] else ""} {" and ".join([", ".join(numbers[:-1]), numbers[-1]] if numbers[1:] else numbers)}'
        libraries = [name for name, _ in users[users[0][0] == os.path.basename(path):]]
        found[:] = [f for f in found if f['what'] != 'Direct3D 3 to 7']
        seen.add('Direct3D 3 to 7')
        add('graphics', 'Direct3D 3 to 7', PART, f'it asks for {told}{" in " + ", ".join(libraries) if libraries else ""}; {DIRECT3D_NOTE}')
    # Libraries a game loads by name while it runs.
    for kind, what, pattern, state, *note in known:
        if what in seen or net:
            continue
        plain = [p for p in pattern.split('|') if re.fullmatch(r'[\w-]+', p)]
        if any(f'{p}.dll'.encode() in everything for p in plain):
            seen.add(what)
            add(kind, what, as_needed(kind, state, True), 'loaded while it runs, may be optional')
    if spare:
        items = sorted(set(spare))
        shipped = [s for s in items if s in beside]
        add('library', ', '.join(shipped_name(s, beside) for s in items), PART if shipped else MISSING,
            'has a Mac version that could take its place' + ('; shipped copy is converted as a module' if shipped else ''))
    if own:
        items = sorted(set(own))
        shipped = [s for s in items if s in beside]
        state = PART if len(shipped) == len(items) else MISSING
        note = "the game's own library; converted as a module when beside the exe or in a subfolder (use MODULES for run-time loads)" if state == PART \
            else "the game's own library; copy it beside the exe or pass it as a module"
        add('library', ', '.join(shipped_name(s, beside) for s in items), state, note)
    for kind, note in (
        ('proxy', "shipped with the game, but the kit's bridge is used instead (pass it with MODULES to convert it as a module)"),
        ('known', "the game brings its own copy, but Windows uses its system DLL (KnownDLL), so the kit's bridge is used instead"),
        ('own', 'the game brings its own copy; converted as a module with the exe'),
    ):
        names_here = sorted({library for library, what in copies if what == kind})
        if names_here:
            add('library', ', '.join(shipped_name(s, beside) for s in names_here), PART, note)
    names = {n for _, ns in asked for n in ns}
    def calls_matching(prefixes=(), exact=()):
        return {n for n in names if n.startswith(tuple(prefixes)) or n in exact}
    raw = calls_matching(exact={'RegisterRawInputDevices', 'GetRawInputData', 'GetRawInputDeviceInfoA', 'GetRawInputDeviceInfoW',
                                'GetRawInputDeviceList', 'GetRawInputBuffer', 'DefRawInputProc', 'GetRegisteredRawInputDevices'})
    if raw:
        add('input', 'raw input', feature_state(raw, have, kit))
    joy = calls_matching(prefixes=('joy',))
    if joy:
        add('input', 'legacy joystick', feature_state(joy, have, kit))
    waveout = calls_matching(prefixes=('waveOut',))
    if waveout:
        add('sound', 'waveOut playback', feature_state(waveout, have, kit))
    wavein = calls_matching(prefixes=('waveIn',))
    if wavein:
        add('microphone', 'waveIn recording', feature_state(wavein, have, kit))
    mci = calls_matching(prefixes=('mciSend', 'mciGet'))
    if mci:
        add('sound', 'MCI media commands', PART, 'wave files play; films, MIDI files and music from a CD do not')
    registry = calls_matching(prefixes=('Reg',))
    if registry:
        add('system', 'registry', feature_state(registry, have, kit), 'a few rare registry calls are not bridged')
    wide = names & {'CreateFileW', 'FindFirstFileW', 'FindNextFileW', 'GetFileAttributesW', 'GetFileAttributesExW',
                    'GetFullPathNameW', 'GetTempPathW', 'GetWindowsDirectoryW', 'GetCurrentDirectoryW', 'SetCurrentDirectoryW',
                    'DeleteFileW', 'MoveFileW', 'CopyFileW', 'CreateDirectoryW', 'RemoveDirectoryW'}
    if wide:
        add('system', 'wide-character files and paths', feature_state(wide, have, kit), 'kit supports wide paths; converter exposure is partial')
    shell = calls_matching(prefixes=('SHGetFolder', 'SHGetKnownFolder', 'SHGetSpecialFolder', 'SHGetPathFromIDList'))
    if shell:
        add('system', 'shell folders', feature_state(shell, have, kit), 'kit supports shell folders; converter exposure is partial')
    if names & {'CreateThread', '_beginthreadex', '_beginthread', 'timeSetEvent'}:
        add('mechanism', 'threads', WORKS)
    if names & {'RaiseException', 'RtlUnwind', '_CxxThrowException'}:
        add('mechanism', 'exceptions', WORKS)
    if names & {'CreateProcessA', 'CreateProcessW', 'ShellExecuteA', 'ShellExecuteW'}:
        add('mechanism', 'starts other programs', PART)
    if names & {'CreateFiber', 'SwitchToFiber'}:
        add('mechanism', 'fibers', WORKS)
    if names & {'WriteProcessMemory', 'ReadProcessMemory', 'DeviceIoControl', 'OpenProcess'}:
        add('mechanism', 'reaches into other programs or drivers', MISSING)
    if unknown:
        result['missing_calls'] = unknown
        lacking = {n for ns in unknown.values() for n in ns}
        add('calls', f'{len(lacking)} of its {len(names)} Windows calls', PART,
            f'{len(lacking & kit)} are in the kit and only need passing on, {len(lacking - kit)} are new. Many games never use all they ask for')
    return result


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('files', nargs='+')
    ap.add_argument('--calls', action='store_true')
    ap.add_argument('--json', action='store_true')
    a = ap.parse_args()
    have, kit = bridge_calls(), kit_calls()
    results = [survey(f, have, kit) for f in a.files]
    if a.json:
        print(json.dumps(results, indent=1))
    else:
        for r in results:
            print(f'{r["file"]} ({r["size"] // 1024} KB)')
            for f in sorted(r['found'], key=lambda f: [WORKS, PART, OPTIONAL, MISSING, NEVER].index(f['state'])):
                print(f'  {f["state"]:8} {f["kind"]:11} {f["what"]}{": " + f["more"] if f["more"] else ""}')
            if a.calls:
                for library, names in r['missing_calls'].items():
                    print(f'           {library}: {" ".join(n if n in kit else n + "*" for n in names)}')
    sys.exit(any(f['state'] in (MISSING, NEVER) for r in results for f in r['found']))


if __name__ == '__main__':
    main()
