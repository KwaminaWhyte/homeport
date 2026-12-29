"""Builds the C that the converter wrote into libgame.dylib, on every processor core that memory has room for.
make_game.py uses it for programs for 32 and for 64 bits."""
import concurrent.futures, json, os, struct, threading

FLAGS = ('--no-default-config -target arm64-apple-macos13 -nostdlibinc -w -O3 -mcpu=apple-m1 -std=c11 -fsigned-char -ffp-contract=off '
         '-fno-strict-aliasing -fwrapv -fno-common -fshort-wchar -fno-builtin-wcslen').split()
# What a compiler takes, measured with OpenTTD's 245 files: 210 to 340 MB each, by the size of the file. A little more is counted.
COMPILER, PER_BYTE = 100 << 20, 300
LARGE = 8 << 20     # a program of this size takes the converter a minute or more

IMAGE = ('__asm__(".section __TEXT,__const\\n.globl _kit_program_resources\\n.p2align 4\\n_kit_program_resources:\\n"\n'
         '".incbin \\"program.exe\\"\\n_kit_program_resources_end:\\n.globl _kit_program_resources_size\\n.p2align 3\\n"\n'
         '"_kit_program_resources_size:\\n.quad _kit_program_resources_end - _kit_program_resources\\n.text\\n");\n')
# The table that converted 64-bit code reads all the time: see runner/no_game64.c.
IMAGE_TABLE = ('#include "runtime64.h"\nuint64_t guest_image[GUEST_MODULES] __attribute__((visibility("hidden")));\n'
               'uint64_t *const guest_image_table = guest_image;\n')


def is_64_bit(path):
    """Whether a Windows program is for 64-bit x86, by its header."""
    try:
        with open(path, 'rb') as f:
            f.seek(0x3c)
            f.seek(struct.unpack('<I', f.read(4))[0])
            return f.read(6) == b'PE\0\0\x64\x86'
    except (OSError, struct.error):
        return False


def names(program, start_in, wide):
    """names.c: what the kit wants to know about a game. The program itself is compiled in for its resources."""
    return (f'#include <stddef.h>\nconst char kit_program_name[] = {json.dumps(program)};\nconst char kit_start_folder[] = {json.dumps(start_in)};\n'
            + IMAGE + (IMAGE_TABLE if wide else ''))


def cores():
    """Leaves two to the player. HOMEPORT_JOBS sets a lower number."""
    most = max(1, (os.cpu_count() or 2) - 2)
    try:
        return max(1, min(most, int(os.environ['HOMEPORT_JOBS'])))
    except (KeyError, ValueError):
        return most


def memory():
    """Half of this Mac's."""
    return os.sysconf('SC_PAGE_SIZE') * os.sysconf('SC_PHYS_PAGES') // 2


class Room:
    """Memory that compilers share. One always gets to run, however much it wants."""
    def __init__(self, size):
        self.size, self.free, self.change = size, size, threading.Condition()

    def take(self, wanted):
        wanted = min(wanted, self.size)
        with self.change:
            self.change.wait_for(lambda: self.free >= wanted)
            self.free -= wanted
        return wanted

    def give(self, taken):
        with self.change:
            self.free += taken
            self.change.notify_all()


def compile_all(folder, build, built, room=None, jobs=None):
    """Calls build(name) for each .c file, the largest first, and built(part done) after each. The first that fails, or a stop,
    ends it: what has not begun does not begin."""
    sizes = {n: os.path.getsize(os.path.join(folder, n)) for n in os.listdir(folder)}
    sources = sorted((n for n in sizes if n.endswith('.c')), key=lambda n: (-sizes[n], n))
    total, done, room, over = sum(sizes[n] for n in sources) or 1, 0, room or Room(memory()), threading.Event()
    shared = COMPILER + 10 * sum(size for n, size in sizes.items() if n.endswith('.h'))    # every file reads the headers

    def one(name):
        taken = room.take(shared + PER_BYTE * sizes[name])
        try:
            if not over.is_set():
                build(name)
        finally:
            room.give(taken)
        return sizes[name]

    with concurrent.futures.ThreadPoolExecutor(jobs or cores()) as pool:
        try:
            for work in concurrent.futures.as_completed([pool.submit(one, name) for name in sources]):
                done += work.result()
                built(done / total)
        except BaseException:
            over.set()
            pool.shutdown(wait=False, cancel_futures=True)
            raise
    return sources
