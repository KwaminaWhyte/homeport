"""Finds a Unity Mono game in a copy: its Managed assemblies, UnityPlayer.dll and the Mono runtime year.
Homeport converts UnityPlayer.dll and carries a Mac build of Unity's Mono runtime (kit/third_party/mono/NOTES.md)."""
import glob, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))

RUNTIMES = ('2021.3', '6000.0')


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
    """The Mono runtime build to carry for a Unity version. Both are built by kit/third_party/mono/NOTES.md."""
    if (major, minor) == (2021, 3):
        return '2021.3'
    if major >= 6000:
        return '6000.0'
    return '2021.3' if major and major < 6000 else None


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
