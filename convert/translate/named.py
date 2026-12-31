"""The DLLs that a program loads while it runs, by the texts in it: it names them whole, or it puts their names together."""
import functools, os, re
import pefile

WHOLE = re.compile(rb'(?<![\w\-+.$@~%])[\w\-+.$@~]+\.dll(?![\w\-+$@~])', re.I)
WIDE = re.compile(rb'(?<![\w\-+.$@~%]\0)(?:[\w\-+.$@~]\0)+\.\0d\0l\0l\0(?![\w\-+$@~]\0)', re.I)
TEXT = re.compile(rb'(?<=\0)[\x20-\x7e]{1,99}\.dll(?=\0)', re.I)
WIDE_TEXT = re.compile(rb'(?<=\0\0)(?:[\x20-\x7e]\0){1,99}\.\0d\0l\0l\0(?=\0\0)', re.I)
HOLE = re.compile(r'%[-+ #0-9.]*(?:hs|ls|ws|[sSdiuxXc])')
SURE = 4                        # letters that a pattern or an end has to have besides .dll: fewer fit by chance


def of_both(narrow, wide, data):
    return {m.group().decode('latin-1').lower() for m in narrow.finditer(data)} | {m.group().decode('utf-16le').lower() for m in wide.finditer(data)}


def whole_names(data):
    """In small letters, as everything here."""
    return of_both(WHOLE, WIDE, data)


def endings(data):
    """Patterns for names that are put together: from "%s_mp_x86.dll", or from "_mp_x86.dll" that goes behind something."""
    found = []
    for text in of_both(TEXT, WIDE_TEXT, data):
        text = re.split(r'[\\/]', text)[-1]
        parts = HOLE.split(text)
        if len(parts) == 1 and text[0].isalnum() or sum(map(len, parts)) < SURE + len('.dll'):
            continue
        holes = [r'\d+' if hole[-1] in 'diu' else '[0-9a-f]+' if hole[-1] in 'xX' else '.' if hole[-1] == 'c' else '.+' for hole in HOLE.findall(text)]
        found.append(re.compile(('.+' if len(parts) == 1 else '') + ''.join(re.escape(part) + hole for part, hole in zip(parts, [*holes, '']))))
    return found


def named_among(data, names):
    """Those of the names of the DLLs that are there, in small letters, which the program names."""
    whole, ends = whole_names(data), endings(data)
    return [name for name in sorted(names) if name in whole or any(end.fullmatch(name) for end in ends)]


EVERY_DLL = {'dllmain', 'dllmaincrtstartup', 'dllregisterserver', 'dllunregisterserver', 'dllgetclassobject', 'dllcanunloadnow', 'dllinstall', 'dllentrypoint', 'getversion'}
TELLING = 8                     # letters of an exported name that is hardly there by chance


@functools.lru_cache(maxsize=None)
def exported(path):
    """The names of what a DLL exports, or nothing when it cannot be read."""
    try:
        pe = pefile.PE(path, fast_load=True)
        pe.parse_data_directories([pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_EXPORT']])
        return [entry.name for entry in getattr(pe, 'DIRECTORY_ENTRY_EXPORT', None).symbols if entry.name] if hasattr(pe, 'DIRECTORY_ENTRY_EXPORT') else []
    except (OSError, pefile.PEFormatError):
        return []


def companions(data, there, exe=None):
    """All of them for one program or DLL. `there` is {name of a DLL: its files}, exe the file of the program itself, whose plug-ins count too."""
    exports = {name: exported(paths[0]) for name, paths in there.items() if paths}
    return list(dict.fromkeys([*named_among(data, there), *answering(data, exports), *(plug_ins(exe, there) if exe else ())]))


def answering(data, exports):
    """The names of the DLLs that have what the program asks a DLL of unknown name for: it finds plug-ins by looking through a folder or in a
    list, and their functions by names that stand in it. `exports` is {name of a DLL: names of its functions}. Either several DLLs have the same
    such function, or most of what one has stands in the program."""
    words, there = set(data.split(b'\0')), {}
    for name, functions in sorted(exports.items()):
        own = {f for f in functions if f.decode('latin-1').lower().lstrip('_').split('@')[0] not in EVERY_DLL}
        if asked := {f for f in own & words if len(f) >= TELLING}:
            there[name] = {f for f in asked if not f.startswith(b'?')}, 2 * len(own & words) >= len(own)    # a ? begins what C++ imports
    return [name for name, (asked, most) in there.items() if most or any(asked & more for other, (more, _) in there.items() if other != name)]


def plug_ins(exe, there):
    """The names of the DLLs that are there and import from the program itself: they are of no use to anything else, so it loads them,
    by names that may stand in its settings. Those of Orbiter's planets are."""
    program, found = os.path.basename(exe).lower(), []
    for name, paths in sorted(there.items()):
        for path in paths:
            try:
                with open(path, 'rb') as f:
                    data = f.read()
                if program.encode('utf-8') not in data.lower():
                    continue
                pe = pefile.PE(data=data, fast_load=True)
                pe.parse_data_directories([pefile.DIRECTORY_ENTRY[f'IMAGE_DIRECTORY_ENTRY_{kind}IMPORT'] for kind in ('', 'DELAY_')])
            except (OSError, pefile.PEFormatError):
                continue
            entries = [*getattr(pe, 'DIRECTORY_ENTRY_IMPORT', []), *getattr(pe, 'DIRECTORY_ENTRY_DELAY_IMPORT', [])]
            if any(entry.dll.decode('latin-1').lower() == program for entry in entries):
                found.append(name)
                break
    return found
