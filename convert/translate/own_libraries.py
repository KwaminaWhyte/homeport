"""Libraries of our own that a program gets in place of Microsoft's: built from free source (kit/third_party/cpp) and converted with the
program. They come before a copy beside the game, and are there for a game that brings none."""
import functools, os, struct

HERE = os.path.dirname(os.path.abspath(__file__))
FOLDERS = [os.path.join(HERE, 'own'), os.path.join(HERE, '..', '..', 'kit', 'third_party', 'cpp', 'out')]   # in Homeport, and where it is built


def machine_of(path):
    """The processor a program is for, or 0."""
    try:
        with open(path, 'rb') as f:
            head = f.read(0x40)
            if len(head) < 0x40 or head[:2] != b'MZ':
                return 0
            f.seek(struct.unpack_from('<I', head, 0x3c)[0])
            start = f.read(6)
    except OSError:
        return 0
    return struct.unpack_from('<H', start, 4)[0] if len(start) == 6 and start[:4] == b'PE\0\0' else 0


def path_of(library, fits=lambda path: True):
    """Our file for a library's name without .dll, or None. `fits` tells whether a file is for the program's processor."""
    for folder in FOLDERS:
        for size in '32', '64':
            path = os.path.normpath(os.path.join(folder, size, library.lower() + '.dll'))
            if os.path.isfile(path) and fits(path):
                return path
    return None


def is_ours(path):
    return any(os.path.normpath(path).startswith(os.path.normpath(folder) + os.sep) for folder in FOLDERS)


@functools.cache
def names_of(path):
    """What one of ours has for a program: names, and #numbers for a program that asks by number."""
    import pefile
    pe = pefile.PE(path, fast_load=True)
    pe.parse_data_directories(pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_EXPORT'])
    there = pe.DIRECTORY_ENTRY_EXPORT.symbols
    return {e.name.decode('latin-1') for e in there if e.name} | {f'#{e.ordinal}' for e in there}
