"""Finds a Unity Mono game in a copy: its Managed assemblies, UnityPlayer.dll and the Mono runtime year.
Homeport converts UnityPlayer.dll and carries a Mac build of Unity's Mono runtime (kit/third_party/mono/NOTES.md)."""
import glob, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))

RUNTIMES = ('2020.3', '2021.3', '2022.3', '6000.0')      # built by kit/third_party/mono/NOTES.md, oldest first


OLDEST = 2018       # the class library of 2018.1 to 2021.1 makes no call inside Mono that the runtime of 2020.3 lacks; that of 2017 does


def version_of(engine):
    """(major, minor, text) of UnityPlayer.dll, by its version resource; (0, 0, '') when there is none."""
    if os.path.isdir(os.path.join(HERE, 'packages')):
        sys.path.append(os.path.join(HERE, 'packages'))
    try:
        import pefile
    except ImportError:     # tests beside the source tree carry no pefile until a Unity game is read
        return 0, 0, ''
    try:
        pe = pefile.PE(engine, fast_load=True)
    except (OSError, pefile.PEFormatError):
        return 0, 0, ''
    try:
        pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_RESOURCE']])
        values = []
        for info in getattr(pe, 'FileInfo', []):
            for entry in info:
                for table in getattr(entry, 'StringTable', []):
                    for key, value in table.entries.items():
                        key = key.decode('utf-8', 'replace').lower()
                        value = value.decode('utf-8', 'replace')
                        if key in ('productversion', 'unity version', 'fileversion'):
                            values.append((0 if key == 'productversion' else 1 if key == 'unity version' else 2, value))
        for _, text in sorted(values):
            found = re.search(r'(\d+)\.(\d+)(?:\.(\d+))?(?:[abfp]\d+)?', text)
            if found:
                return int(found[1]), int(found[2]), text
    finally:
        try: pe.close()
        except Exception: pass
    return 0, 0, ''


def runtime_for(major, minor):
    """The Mono runtime to carry for a Unity version: the oldest one that is as new as the engine. An engine asks its runtime for functions that
    older ones lack. A newer year than all of them gets the newest; kit/third_party/mono/NOTES.md says what those engines ask for beyond it."""
    if not major or major < OLDEST:
        return None
    if (major, minor) == (2021, 1):     # Unity took a newer Mono with 2021.2, and the class library with it
        return '2020.3'
    for year in RUNTIMES:
        if (major, minor) <= tuple(int(part) for part in year.split('.')):
            return year
    return RUNTIMES[-1]


def too_old(exe):
    """[what check_game says] of a game whose Unity is older than every runtime. Its class library is another than theirs: it
    makes calls inside Mono that they lack, and the game stops as it starts."""
    game = mono_game(os.path.dirname(os.path.abspath(exe)), exe)
    year = game and re.match(r'(\d+)\.(\d+)', game['version'])
    if not year or int(year[1]) >= OLDEST:
        return []
    return [{'kind': 'mono', 'what': f'Unity {year[0]}', 'state': 'missing',
             'more': f'It is made with Unity {year[0]}, and Homeport can run Unity games from {OLDEST} on. Older ones need a Mono of their own, which Homeport does not have yet.'}]


def mono_game(root, exe):
    """{managed, engine, runtime, version} when this is a Unity Mono game, or None."""
    if not root or not exe:
        return None
    folder = os.path.dirname(os.path.abspath(exe))
    engine = next((p for p in (os.path.join(folder, 'UnityPlayer.dll'), os.path.join(root, 'UnityPlayer.dll')) if os.path.isfile(p)), None)
    if not engine:
        return None
    stem = os.path.splitext(os.path.basename(exe))[0]
    candidates = [os.path.join(folder, stem + '_Data', 'Managed'), os.path.join(root, stem + '_Data', 'Managed')]
    candidates += sorted(glob.glob(os.path.join(root, '*_Data', 'Managed')))
    managed = next((p for p in candidates if os.path.isdir(p) and any(n.endswith('.dll') for n in os.listdir(p))), None)
    if not managed:
        return None
    if not any(os.path.isdir(p) for p in (os.path.join(root, 'MonoBleedingEdge'), os.path.join(folder, 'MonoBleedingEdge'))):
        return None
    major, minor, text = version_of(engine)
    return {'managed': managed, 'engine': engine, 'runtime': runtime_for(major, minor), 'version': text}


def plugins(root, exe):
    """The Windows DLLs beside a Unity Mono game that its managed code asks for by name, and Burst's compiled jobs, which the engine asks
    for. The kit has its own answer for Steam's."""
    game = mono_game(root, exe)
    if not game:
        return []
    folder = os.path.join(os.path.dirname(game['managed']), 'Plugins')
    there = {}
    for place in (os.path.join(folder, 'x86_64'), folder):
        for name in sorted(os.listdir(place)) if os.path.isdir(place) else []:
            if name.lower().endswith('.dll') and os.path.isfile(os.path.join(place, name)):
                there.setdefault(name.lower()[:-4], os.path.join(place, name))
    asked = {'lib_burst_generated'}
    for name in sorted(os.listdir(game['managed'])) if there else []:
        if name.lower().endswith('.dll'):
            with open(os.path.join(game['managed'], name), 'rb') as f:
                asked |= libraries_named(f.read(), there)
    return [path for name, path in there.items() if name in asked and name not in ('steam_api', 'steam_api64')]


def libraries_named(assembly, names):
    """Which of these names stand whole in an assembly's list of names, with or without .dll. DllImport puts them there."""
    low = assembly.lower()
    return {name for name in names if any(b'\0' + name.encode() + end in low for end in (b'\0', b'.dll\0'))}
