#!/usr/bin/env python3
"""survey.py file.exe [more.exe ...]: what a Windows game needs, and which of it the converter has.

It only reads the files, it never runs them. Exit code 0: every part is there. 1: something is missing.
--calls lists the missing Windows calls, with a * on those the kit lacks too. --json prints everything for other programs.
"""
import argparse
import glob
import json
import os
import re
import struct
import sys

import pefile

import convert
import microsoft
import own_libraries
import upx
from bridge_lists import bridge_calls
from convert import BRIDGED_LIBRARIES, KNOWN_DLLS, UNSUPPORTED_LIBRARIES, direct3d_versions, draws_with_direct3d, import_name
from left_out import LeftOut
from packed import is_packed
from program64 import machine_of

HERE = os.path.dirname(os.path.abspath(__file__))
WORKS, PART, OPTIONAL, MISSING, NEVER = 'works', 'partly', 'optional', 'missing', 'never'
# OPTIONAL: not there yet, and most games that ask for it play without it.

KIT = 'games built from source have it'
OPENGL_NOTE = 'version 2.1 with every older function, or 3.2 to 4.1 without them, as macOS has it; no NURBS of GLU'
DIRECT3D_NOTE = 'D7VK on DXVK; no retained mode (d3drm)'

# What a game uses, told by the libraries it asks for: kind, name, library names, how far the converter is with it, and a note.
LIBRARIES = [
    ('graphics', 'GDI', 'gdi32|msimg32', WORKS),
    ('graphics', 'DirectDraw', 'ddraw', PART, 'every version of its interfaces, films in YUV; no overlays or video ports'),
    ('graphics', 'Direct3D 3 to 7', 'd3dim|d3dim700', PART, DIRECT3D_NOTE),
    ('graphics', 'Direct3D retained mode', 'd3drm', MISSING, 'not implemented'),
    ('graphics', 'Direct3D 8', 'd3d8', PART, 'DXVK host, every interface; shipped games play; no high-order patches'),
    ('graphics', 'D3DX9', r'd3dx9.*', PART, 'pictures, effects compiled and as text, meshes, .x files, animation, and an HLSL compiler for shader models 2 and 3; no progressive meshes'),
    ('graphics', 'D3DXOF', 'd3dxof', PART, 'reads and writes .x files, text and binary, packed or not'),
    ('graphics', 'Direct3D 9', r'd3d9', PART, 'DXVK host, basic D3DX calls and a small HLSL compiler'),
    ('graphics', 'Direct3D 10', r'd3d10(_1|core)?', PART, 'DXVK host; no effects framework (ID3D10Effect), no HLSL compiler for shader model 4, no geometry shaders or stream output on a Mac'),
    ('graphics', 'D3DX10', r'd3dx10.*', MISSING, 'not implemented yet'),
    ('graphics', 'D3DX11', r'd3dx11.*', MISSING, 'not implemented yet'),
    ('graphics', 'Direct3D 11', r'd3d11', PART, 'DXVK host; no geometry shaders or stream output on MoltenVK; real-window resize/fullscreen untested'),
    ('graphics', 'DXGI', 'dxgi', PART, 'the windows and screens of Direct3D 10 to 12'),
    ('graphics', 'D3DCompiler shaders', r'd3dcompiler.*', PART, 'shaders of models 2 to 5 for vertices, pixels and computing, made from their text; no geometry shaders or tessellation'),
    ('graphics', 'Direct3D 12', 'd3d12', PART, 'feature level 11_0 without geometry shaders or stream output'),
    ('graphics', 'OpenGL', 'opengl32|glu32', PART, OPENGL_NOTE), ('graphics', 'Vulkan', 'vulkan-1', MISSING),
    ('graphics', '3dfx Glide', r'glide.*', MISSING), ('graphics', 'GDI+', 'gdiplus', PART, 'loads, changes, saves and draws pictures; no lines, shapes or text'),
    ('sound', 'DirectSound', 'dsound', WORKS),
    ('sound', 'Windows multimedia', 'winmm', PART, 'wave sound in and out, MIDI, and MCI for waves, songs, CD audio and the films and music that macOS can read'),
    ('sound', 'Miles Sound System', r'mss\d*|miles.*', PART, 'ship the DLL and its plug-ins beside the exe so they are converted as modules'),
    ('sound', 'XAudio 2', r'xaudio2.*|x3daudio.*|xapofx.*', PART, 'every version, with its effects and X3DAudio; no xWMA or XMA sounds, for which macOS has no decoder, and no XACT'),
    ('input', 'DirectInput', r'dinput8?', WORKS), ('input', 'XInput', r'xinput.*', WORKS),
    ('network', 'DirectPlay', r'dplay.*|dpnet', PART), ('network', 'Winsock', 'wsock32|ws2_32', WORKS),
    ('network', 'web', 'wininet', OPTIONAL, 'answers as on a PC without an internet connection'),
    ('network', 'web downloads', 'urlmon', MISSING, 'URLMon is not bridged'),
    ('network', 'web', 'winhttp|dnsapi', OPTIONAL, 'no WinHTTP and no DNS questions'),
    ('video', 'Video for Windows', 'avifil32|msvfw32|msacm32', PART, 'sound codecs work (ADPCM, GSM 6.10, G.711, MP3); AVI files are played through MCI and DirectShow, not read call by call'),
    ('video', 'Bink video', r'bink\w*', PART, 'ship the DLL beside the exe so it is converted as a module; its sound goes through DirectSound, waveOut or Miles'),
    ('video', 'DirectShow', 'quartz', PART, 'plays a film file in the window (kit/src/dshow); no filters or pins'),
    ('video', 'Media Foundation', 'mfplat|mfreadwrite|mf', PART, 'reads films that macOS decodes (MP4 and MOV), into plain memory; no WMV, no media session, no writing'),
    ('system', 'COM', 'ole32|oleaut32|oleacc|oledlg', PART), ('system', 'common controls', 'comctl32|comdlg32|uxtheme', PART),
    ('system', 'PhysX', r'physx.*|cudart.*', PART, 'ship the DLLs beside the exe so they are converted as modules'),
    ('system', 'scripts and web pages', 'mshtml|shdocvw|jscript|vbscript', OPTIONAL, 'not bridged'),
    ('anti-cheat', 'anti-cheat', r'easyanticheat.*|beclient.*|xigncode.*|npggnt.*|vgc|vgk', NEVER),
]
# A call that no program with this part goes without. Whether a bridge has the part is read from its own tables by it.
KEY_CALLS = {'Direct3D 8': 'Direct3DCreate8', 'Direct3D 9': 'Direct3DCreate9', 'Direct3D 10': 'D3D10CreateDevice', 'Direct3D 11': 'D3D11CreateDevice', 'Direct3D 12': 'D3D12CreateDevice',
               'D3DCompiler shaders': 'D3DCompile', 'OpenGL': 'wglCreateContext', 'Vulkan': 'vkCreateInstance', 'GDI+': 'GdiplusStartup', 'DirectPlay': 'DirectPlayCreate',
               'Video for Windows': 'AVIFileGetStream', 'Media Foundation': 'MFStartup', 'web': 'InternetReadFile'}
# What to say of the 64-bit bridge (convert/bridge64/bridge64_*.cpp), which is younger. Parts without a note here have the one above.
LATER = 'not bridged for 64-bit programs yet'
NOTES_64 = {
    'D3DX9': 'pictures, mathematics, effects compiled and as text, meshes, .x files and animation; no progressive meshes', 'Direct3D 9': 'DXVK', 'Direct3D 10': 'DXVK; no geometry shaders or stream output on MoltenVK',
    'Direct3D 11': 'DXVK; no geometry shaders or stream output on MoltenVK', 'Winsock': 'younger than the one for 32-bit programs', 'web': '',
    'Vulkan': 'MoltenVK, up to Vulkan 1.4; no geometry shaders, sparse memory or ray tracing on a Mac',
    'D3DCompiler shaders': 'shaders of models 2 to 5 for vertices, pixels and computing, made from their text; no geometry shaders or tessellation',
}
THE_GAMES = ('Miles Sound System', 'Bink video', 'PhysX')    # these come with a game and are converted with it
OLD_64 = ('Direct3D 3 to 7', 'DirectShow')      # reached through COM and not by a call: the 64-bit bridge has neither
SYSTEM = r'kernel32|user32|gdi32|advapi32|shell32|shlwapi|version|imm32|psapi|dbghelp|setupapi|winspool|rpcrt4|secur32|iphlpapi|hid|crypt32|ntdll|kernelbase|mpr|wintrust|bcrypt|powrprof|userenv|dwmapi|shcore|normaliz|api-ms-win.*|ext-ms-.*'
# More of Windows, seldom asked for. None of these comes with a game.
WINDOWS = SYSTEM + r'|bcryptprimitives|ncrypt|cryptbase|cryptui|cryptnet|pdh|imagehlp|wldap32|uiautomationcore|netapi32|wtsapi32|dhcpcsvc6?|mswsock|wlanapi|bthprops|wevtapi|sensapi|credui|cabinet|msi|' \
    r'mscoree|propsys|avrt|mmdevapi|ksuser|wmvcore|evr|dxva2|d2d1|dwrite|dcomp|dbgeng|dbgcore|wer|faultrep|cfgmgr32|newdev|usp10|msctf|msimtf|urlmon|combase|rasapi32|rasdlg|tapi32|snmpapi|' \
    r'htmlhelp|hhctrl|magnification|ninput|winusb|virtdisk|vssapi|activeds|sfc|sfc_os|sti|wiaservc|windowscodecs|xmllite|msxml\d|sapi|traffic|qwave|fwpuclnt|firewallapi|clusapi|esent|lz32|olepro32|avicap32|' \
    r'dmusic|dmime|dmloader|dmsynth|devenum|quartz|qedit|msdmo|amstream|shfolder|odbc32|odbccp32|mapi32|resutils|rstrtmgr|mscms|icm32|ntmarta|tdh|webservices|wsnmp32|slc|security|authz|loadperf|rtutils|advpack|t2embed'
# What the start code of a program from Visual C++ 2015 or later calls, before anything of the game's own.
START_CALLS = {'_configure_narrow_argv', '_configure_wide_argv', '_initialize_narrow_environment', '_initialize_wide_environment', '_set_app_type', '_crt_atexit', '_register_onexit_function'}
RUNTIME = r'msvcrt|msvcr\d+d?|vcruntime\d+(_1)?d?|ucrtbased?|crtdll|libgcc.*|libstdc.*|libwinpthread.*'
# A library that comes with the game is code to convert too. These have a Mac version of their own that could take its place.
REPLACEABLE = r'sdl2?|sdl2?_(mixer|image|net|ttf)|sdl3.*|openal32|soft_oal|lib(ogg|vorbis|flac|opus|mpg123|mad|png|jpeg|z|freetype|intl|iconv|glib|pcre|gomp).*|zlib1?|libz.*|fmod.*|bass.*|glfw3?|lua\d*|freetype\d*|xvidcore|libcurl.*|sqlite3'
# Protection and packing, told by section names.
SECTIONS = [(r'\.aspack|\.adata|\.petite|\.mpress.*|pec\d?|\.pecompact.*', 'packed', MISSING),
            (r'\.bind', "Steam's wrapper (SteamStub)", NEVER), (r'\.vmp\d|\.themida|\.winlice', 'VMProtect or Themida', NEVER), (r'\.cms_[td]|\.securom', 'SecuROM', NEVER),
            (r'stxt\d+|stlport_', 'SafeDisc', NEVER), (r'\.sforce\d*', 'StarForce', NEVER), (r'\.arch|\.srdata|\.xpdata|\.xtls|\.xcode|denuvo.*', 'Denuvo or similar', NEVER)]
# Engines, told by the files beside the game. Many have a Mac version that can run the game's data.
ENGINES = [('UnityPlayer.dll|*_Data/Managed|*_Data/globalgamemanagers', 'Unity'), ('Engine/Binaries|*/Binaries/Win64|*/Binaries/Win32', 'Unreal'),
           ('*.pck', 'Godot'), ('data.win', 'GameMaker'), ('RGSS*.dll|*.rgssad|*.rgss2a|*.rgss3a', 'RPG Maker (XP to VX Ace)'), ('RPG_RT.exe', 'RPG Maker 2000 or 2003'),
           ('nw.dll|www/js/rpg_*.js|js/rmmz_*.js', 'web page in a window (NW.js, RPG Maker MV or MZ)'), ('resources/app.asar', 'web page in a window (Electron)'),
           ('renpy', "Ren'Py"), ('*.wad', 'Doom'), ('id1/pak0.pak', 'Quake'), ('baseq?/pak0.pk?', 'Quake 2 or 3'), ('hl.exe', 'GoldSrc'), ('*/gameinfo.txt', 'Source'),
           ('love.dll', 'LÖVE'), ('Adobe AIR', 'Adobe AIR'), ('acsetup.cfg|*.ags', 'Adventure Game Studio'), ('xna*|Microsoft.Xna*|MonoGame*|FNA.dll', 'XNA or MonoGame')]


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


def refused_calls(wide):
    """Calls that a bridge has only to say that the part behind them is not there: a program goes on without it, if it can."""
    names = set()
    for path in glob.glob(f'{HERE}/bridge64/bridge64_*.cpp' if wide else '') + glob.glob(f'{HERE}/shared/bridge64_d3dx_missing.inc'):    # that one is for both
        with open(path, encoding='utf-8') as f:
            text = f.read()
        names.update(re.findall(r'\bABSENT64\("(\w+)"', text) + re.findall(r'^MISSING64\((\w+),', text, re.M))
    return names


def state_64(what, state, note, have, refused):
    """How far the 64-bit bridge is with a part that the 32-bit one has in `state`, by what is in its tables."""
    key = KEY_CALLS.get(what)
    if what in OLD_64 or key and (key not in have or key in refused):
        return OPTIONAL if state == OPTIONAL or what == 'web' else MISSING, NOTES_64.get(what, note) if state in (OPTIONAL, MISSING) else LATER
    return PART if key and state == MISSING or state == WORKS and what in NOTES_64 else state, NOTES_64.get(what, note)


def listed(names, most=5):
    """Calls by name, the first few of them."""
    names = sorted(names, key=lambda n: (n.startswith('#'), n))
    return ', '.join(names[:most]) + (f' and {len(names) - most} more' if len(names) > most else '')


def is_one(name, pattern):
    return re.fullmatch(pattern, name, re.I) is not None


def engine_of(folder):
    if re.search(r'(?i)/Binaries/(?:Win(?:32|64)|WinGDK)$', folder.replace(os.sep, '/')):
        return 'Unreal'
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
                    users.append((name, direct3d_versions(upx.unpacked(f.read()))))
            except (OSError, upx.Refused):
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
    """Stems of the .dll and .ocx files beside the game and in its subfolders, and their extensions. Microsoft's own do not count."""
    found = {}
    try:
        for here, _, names in os.walk(folder):
            for name in names:
                stem, extension = os.path.splitext(name.lower())
                if extension in ('.dll', '.ocx') and not (microsoft.by_name(stem) and microsoft.is_microsofts(os.path.join(here, name))):
                    found.setdefault(stem, set()).add(extension)
    except OSError:
        pass
    return found


def shipped_name(stem, shipped):
    extensions = shipped.get(stem, {'.dll'})
    return stem + ('.ocx' if '.dll' not in extensions and '.ocx' in extensions else '.dll')


def imports(pe, delayed=True):
    out = []
    for table in ('DIRECTORY_ENTRY_IMPORT', 'DIRECTORY_ENTRY_DELAY_IMPORT')[:1 + delayed]:
        for entry in getattr(pe, table, []):
            library = re.sub(r'\.(dll|drv|ocx)$', '', entry.dll.decode('latin-1').lower())
            out.append((library, [import_name(entry.dll, i) for i in entry.imports]))
    return out


def microsofts_needed(paths, wide, have):
    """Microsoft's libraries that the programs or DLLs do not start without and nobody here has, with those that their DLLs need.
    `have` are the calls that the converter knows."""
    from convert64 import is_bridged
    if not wide: is_bridged = convert.is_bridged_library
    machine, there = 0x8664 if wide else 0x14c, convert.module_files(os.path.dirname(os.path.abspath(paths[0])))
    lacking, seen, todo = set(), set(), list(paths)
    while todo:
        with open(todo.pop(), 'rb') as f:
            data = f.read()
        try:
            asked = imports(pefile.PE(data=upx.unpacked(data)), delayed=False)
        except (pefile.PEFormatError, upx.Refused):
            continue
        for library, names in asked:
            if is_bridged(library) or library in seen and not microsoft.is_added(library):
                continue
            here = [p for p in there.get(library + '.dll', []) if machine_of(p) == machine and not microsoft.is_microsofts(p)]
            if own_libraries.path_of(library, lambda p: machine_of(p) == machine):
                pass
            elif here:
                if library not in seen: todo.append(min(here, key=lambda p: (p.count(os.sep), p)))
            elif microsoft.is_brought(library) or microsoft.is_added(library) and any(not n.startswith('#') and n not in have for n in names):
                lacking.add(library + '.dll')
            seen.add(library)
    return sorted(lacking)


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


def libraries_of(path, wide):
    """The DLLs that a program starts with, a LeftOut of those that cannot be converted, and what is in the way when it needs one of them:
    (file name, why). The converter itself looks for them."""
    left = LeftOut()
    if wide:
        import convert64
        read, bridges, find = convert64.Program64, bridge_calls_64(), convert64.resolve_export
        fits = lambda p: convert64.machine_of(p) == convert64.MACHINE
        bridged = convert64.is_bridged
    else:
        read, bridges, find, fits, bridged = convert.Program, convert.bridge_calls(), convert.resolve_module_export, lambda p: True, convert.is_bridged_library
    find_export = lambda module, name, modules, owner: find(module, name, modules, bridges, owner)
    try:
        program = read(path)
    except (SystemExit, pefile.PEFormatError, struct.error, IndexError):
        return [], left, None   # what is wrong with the program itself is told elsewhere
    modules = {m.library: m for m in left.settle(convert.discover_modules(path, program, (), read, bridged, fits, left), find_export, program)}
    if found := left.needed_by(program):
        return [], left, found[:2]
    start, todo = {}, [program]
    while todo:
        owner = todo.pop()
        for library, name in owner.needed():
            if library not in modules:
                continue
            if owner is program:
                try:
                    find_export(modules[library], name, modules, path)
                except SystemExit as why:
                    return [], left, (os.path.basename(modules[library].path), str(why).removeprefix(f'{path}: '))
            if library not in start:
                start[library] = modules[library]
                todo.append(modules[library])
    return list(start.values()), left, None


def look_into_libraries(path, wide, have, result, add):
    """What is in the way of the DLLs that come with a program, and which Windows calls they make that are not there."""
    started, left, trouble = libraries_of(path, wide)
    cannot = {name.lower() for name, _, _ in left.values()} | ({trouble[0].lower()} if trouble else set())
    for f in result['found']:     # listed as converted with the game
        if f['kind'] == 'library' and f['state'] == PART:
            f['what'] = ', '.join(n for n in f['what'].split(', ') if n.lower() not in cannot)
    result['found'][:] = [f for f in result['found'] if f['what']]
    told = {n for f in result['found'] for n in f.get('libraries', ())} | {f['what'] for f in result['found']}
    if trouble and trouble[1].endswith(microsoft.WHY):
        told.add(trouble[0].lower())
    elif trouble:
        add('library', trouble[0], MISSING, f'the program needs it, and it cannot be converted: {trouble[1]}')
    for name, why, _ in left.values():
        if name.lower() not in told and (not trouble or name != trouble[0]):
            add('library', name, OPTIONAL, f'left out, and loading it fails: {why}')
    if wide:
        from convert64 import is_bridged
    else:
        is_bridged = convert.is_bridged_library
    lacking = {}
    for m in started:
        if calls := {name for library, name in m.imports.values() if is_bridged(library) and name not in have and library + name not in have}:
            lacking[os.path.basename(m.path)] = sorted(calls)
    if lacking:
        result['missing_calls_of_libraries'] = lacking
        calls = set().union(*lacking.values())
        add('calls', f'{len(calls)} of the Windows calls of {listed(lacking)}', PART, f'not there: {listed(calls, 12)}')


def survey(path, have, kit):
    with open(path, 'rb') as f:
        data = f.read()
    refused_packing = None
    try:
        data = upx.unpacked(data)
    except upx.Refused as why:
        refused_packing = why
    found = []  # kind, what, state, more
    add = lambda kind, what, state, more='': found.append({'kind': kind, 'what': what, 'state': state, 'more': more})
    result = {'file': path, 'size': len(data), 'found': found, 'missing_calls': {}}
    folder = os.path.dirname(os.path.abspath(path))
    try:
        siblings = sorted(os.listdir(folder))
    except OSError:
        siblings = []
    lower_siblings = {name.lower() for name in siblings}
    engine = engine_of(folder)
    if engine:
        hard = engine in ('Unity', 'Unreal', 'Source', 'GoldSrc')
        add('engine', engine, PART, 'its Windows shaders and machine code need the maker' if hard else 'try the Mac version of the engine with this game\'s data')
    if maker := writes_code(folder):
        if maker == 'Mono' and engine == 'Unity':
            add('code', 'Unity Mono', WORKS, 'its managed code runs on Unity\'s Mono bridge')
        else:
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
    known, bridged, wide = LIBRARIES, BRIDGED_LIBRARIES, pe.FILE_HEADER.Machine == 0x8664 and not net
    refused = refused_calls(wide)
    if wide:
        from convert64 import BRIDGED64 as bridged
        have = bridge_calls_64()
        known = [(kind, what, pattern, *state_64(what, state, ''.join(note), have, refused)) for kind, what, pattern, state, *note in LIBRARIES]
    sections = [s.Name.rstrip(b'\0').decode('latin-1') for s in pe.sections]
    for pattern, what, state in SECTIONS:
        if any(is_one(s, pattern) for s in sections):
            add('protection', what, state)
    if refused_packing:
        add('protection', 'UPX', NEVER if isinstance(refused_packing, upx.Changed) else MISSING, str(refused_packing))
    asked = imports(pe)
    if not net and not any(f['kind'] == 'protection' for f in found) and is_packed(pe):
        add('protection', 'code that is packed or encrypted', MISSING, 'it unpacks itself while it runs, and the converter needs the code before that')
    beside = shipped_modules(folder)
    direct3d = draws_with_direct3d({library for library, _ in asked}, data)
    imports_direct3d = any(is_one(library, r'd3d(8|9|10|10_1|11|12)') for library, _ in asked)
    def as_needed(kind, state, by_name):
        """A missing part matters less when the game only looks for it, or can draw another way."""
        if state != MISSING:
            return state
        return OPTIONAL if (direct3d or by_name and imports_direct3d if kind == 'graphics' else by_name) else state
    def lacks(library, names):
        return [n for n in names if n not in have and not (n.startswith('#') and library.upper() + n in have)]
    seen, own, spare, copies, unknown = set(), [], [], [], {}
    at_start = {library for library, _ in imports(pe, delayed=False)}
    windows, parts, called = {}, {}, set()   # Windows' own libraries that are not here; what each known part is asked for; all Windows calls
    everything = data.lower()
    for library, names in asked:
        system = library in bridged or is_one(library, WINDOWS) or any(is_one(library, p) for _, _, p, *_ in known)
        module = library in beside and library not in bridged   # converted with the game
        lacking = lacks(library, names) if system and not module else []
        if system and not module:
            called.update(names)
        for kind, what, pattern, state, *note in known:
            if is_one(library, pattern) and what not in seen:
                seen.add(what)
                second = kind == 'graphics' and what in ('OpenGL', 'Vulkan', '3dfx Glide', 'GDI+', 'Direct3D 12')
                add(kind, what, as_needed(kind, state, False) if second else state, *note)
            if is_one(library, pattern) and not module:
                part = parts.setdefault(what, [set(), set(), set()])
                for group, more in zip(part, (names, lacking, refused & set(names))):
                    group.update(more)
        if not module and (ours := own_libraries.path_of(library, lambda p: machine_of(p) == pe.FILE_HEADER.Machine)):
            lost = sorted(set(names) - own_libraries.names_of(ours))
            add('library', f'{library}.dll', PART if lost else WORKS, 'Homeport\'s own, in place of Microsoft\'s')
            if tasks := [n for n in lost if '@Concurrency@@' in n]:
                add('library', 'std::async', MISSING, f'work that C++ hands to threads by itself; {library}.dll has it from Microsoft\'s Concurrency Runtime: {listed(tasks)}')
            if rest := [n for n in lost if n not in tasks]:
                add('library', f'a part of {library}.dll', OPTIONAL, f'not there yet: {listed(rest)}')
        elif microsoft.is_brought(library) and library not in bridged and library not in beside:
            if library not in at_start:
                add('library', f'{library}.dll', OPTIONAL, 'Microsoft\'s, and not converted; the program asks for it only when it uses it')
        elif is_one(library, RUNTIME):
            if library in bridged:
                add('library', f'{library}.dll', PART, 'bridged CRT path; newer MSVC/UCRT APIs may still be missing')
            elif library in beside:
                add('library', shipped_name(library, beside), PART, 'shipped with the game; converted as a module with the exe')
            else:
                add('library', f'{library}.dll', MISSING, 'not beside the program; put it beside the exe so it is converted as a module')
                found[-1]['lost'] = 'game'
        elif library in ('steam_api', 'steam_api64'): # never converted, see shared/steam.h
            add('library', f'{library}.dll', PART, 'answered with "no Steam client here"; a game that insists on one ends by itself')
        elif library in bridged:
            pass
        elif is_one(library, REPLACEABLE):
            spare.append(library)
        elif not system:
            own.append(library)
        elif lacking and not module and not is_one(library, SYSTEM) and library not in (l for l, _ in copies) and not any(is_one(library, p) for _, _, p, *_ in known):
            windows[library] = lacking
        if library in beside and system:
            if library in bridged:
                copies.append((library, 'known' if library in KNOWN_DLLS else 'proxy'))
            else:
                copies.append((library, 'own'))
        if lacking:
            unknown[library] = lacking
    for f in found:     # the parts by what is asked of them: a gap has a name
        asked_for, lacking, refusing = parts.get(f['what'], (set(), set(), set()))
        if lacking and f['what'] in THE_GAMES:
            f.update(state=MISSING, more='not beside the program; put it beside the exe so it is converted as a module', lost='game')
            continue
        if wide and f['state'] == MISSING and asked_for and not lacking and not refusing:
            f.update(state=PART, more='')
        if refusing and f['state'] != MISSING:
            f['more'] += f'{"; " if f["more"] else ""}says that it cannot: {listed(refusing)}'
        if lacking:
            f['more'] += f'{"; " if f["more"] else ""}not there: {listed(lacking)}'
            if f['state'] in (WORKS, PART):
                f['state'] = as_needed(f['kind'], MISSING, True) if lacking == asked_for else PART
    if start := START_CALLS & {n for ns in unknown.values() for n in ns}:
        add('library', 'the C library of Visual C++ 2015 and later', MISSING, f'the program asks for it before anything else; not there: {listed(start)}')
    if windows:
        items = sorted(windows)
        add('system', ', '.join(f'{library}.dll' for library in items), OPTIONAL,
            f'{"a part" if len(items) == 1 else "parts"} of Windows that {"is" if len(items) == 1 else "are"} not there yet: {listed({n for ns in windows.values() for n in ns})}')
    if not net and pe.FILE_HEADER.Machine in (0x14c, 0x8664) and (lacking := microsofts_needed([path], wide, have)):
        add('runtime', ', '.join(lacking), MISSING, microsoft.lacking(lacking))
        found[-1]['libraries'] = lacking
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
        if what != 'DXGI' and any(f'{p}.dll'.encode() in everything for p in plain):
            seen.add(what)
            add(kind, what, as_needed(kind, state, True), 'looked for while it runs, may be optional')
    for libraries, note, words in ((spare, 'has a Mac version that could take its place; shipped copy is converted as a module', 'has a Mac version that could take its place, but is not beside the program'),
                                   (own, "the game's own library; converted as a module when beside the exe or in a subfolder (use MODULES for run-time loads)",
                                    "the game's own library, and not beside the program; put it beside the exe so it is converted as a module")):
        items = sorted(set(libraries))
        if here := [s for s in items if s in beside]:
            add('library', ', '.join(shipped_name(s, beside) for s in here), PART, note)
        if later := [s for s in items if s not in beside and s not in at_start]:
            add('library', ', '.join(f'{s}.dll' for s in later), OPTIONAL, 'not beside the program, which asks for it only when it uses it')
        if gone := [s for s in items if s not in beside and s in at_start]:
            add('library', ', '.join(f'{s}.dll' for s in gone), MISSING, words)
            found[-1]['lost'] = 'game'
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
        add('mechanism', 'starts other programs', PART, 'only those that its recipe names are made into the app')
    if names & {'CreateFiber', 'SwitchToFiber'}:
        add('mechanism', 'fibers', WORKS)
    if reach := names & {'WriteProcessMemory', 'ReadProcessMemory', 'DeviceIoControl', 'OpenProcess'}:  # crash reports and lists of programs ask for these too
        gone = reach - have
        add('mechanism', 'access to other programs and drivers', OPTIONAL if gone else PART, f'not there: {listed(gone)}' if gone else 'only its own process')
    if unknown:
        result['missing_calls'] = unknown
        lacking = {n for ns in unknown.values() for n in ns}
        in_kit = len(lacking & kit)
        add('calls', f'{len(lacking)} of its {len(called)} Windows calls', PART,
            f'not there: {listed(lacking, 12)}. ' + (f'{in_kit} {"is" if in_kit == 1 else "are"} in the kit and only {"needs" if in_kit == 1 else "need"} passing on. ' if in_kit else '') + 'Many games never use all they ask for')
    if not net and pe.FILE_HEADER.Machine in (0x14c, 0x8664) and not any(f['kind'] == 'protection' for f in found):
        look_into_libraries(path, pe.FILE_HEADER.Machine == 0x8664, have, result, add)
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
