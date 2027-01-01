"""Builds the C that the converter wrote into libgame.dylib, on every processor core that memory has room for.
make_game.py uses it for programs for 32 and for 64 bits."""
import concurrent.futures, hashlib, json, os, re, struct, sys, threading

FLAGS = ('--no-default-config -target arm64-apple-macos13 -nostdlibinc -w -O3 -mcpu=apple-m1 -std=c11 -fsigned-char -ffp-contract=off '
         '-fno-strict-aliasing -fwrapv -fno-common -fshort-wchar -fno-builtin-wcslen').split()
# What a compiler takes, measured with OpenTTD's 245 files: 210 to 340 MB each, by the size of the file. A little more is counted.
COMPILER, PER_BYTE = 100 << 20, 300
# The compiler's time grows with the square of the jumps in one function: 5,000 take it a minute, and the 40,000 of an interpreter
# in Jumpy 20 minutes. A function with more jumps than this is built without optimizing it, in seconds; the others beside it as usual.
MOST_JUMPS, UNOPTIMIZED_PER_BYTE = 6000, 1300
PLAIN, USUAL = '#pragma clang optimize off\n', '#pragma clang optimize on\n'
FUNCTION = re.compile(r'^void \w+\([^;\n]*\)\n\{\n.*?^\}\n', re.M | re.S)
LARGE = 8 << 20     # a program of this size takes the converter a minute or more

# What the generated C of 32-bit and of 64-bit programs includes, and the tables that the runner reads.
HEADERS = {False: ('guest.h', 'guest_files.h'), True: ('guest64.h', 'flow64.h', 'runtime64.h', 'guest_files.h')}
COMMENT = re.compile(r'/\*.*?\*/|//[^\n]*', re.S)

IMAGE = ('__asm__(".section __TEXT,__const\\n.globl _kit_program_resources\\n.p2align 4\\n_kit_program_resources:\\n"\n'
         '".incbin \\"program.exe\\"\\n_kit_program_resources_end:\\n.globl _kit_program_resources_size\\n.p2align 3\\n"\n'
         '"_kit_program_resources_size:\\n.quad _kit_program_resources_end - _kit_program_resources\\n.text\\n");\n')
# The table that converted 64-bit code reads all the time: see runner/no_game64.c.
IMAGE_TABLE = ('#include "runtime64.h"\nuint64_t guest_image[GUEST_MODULES] __attribute__((visibility("hidden")));\n'
               'uint64_t *const guest_image_table = guest_image;\n')
# Optimized code rounds with one instruction. A function that is not optimized calls these, and macOS has none.
ROUNDING = ''.join(f'__attribute__((visibility("hidden"))) {kind} roundeven{end}({kind} x) {{ __asm__("frintn %{size}0, %{size}1" : "=w"(x) : "w"(x)); return x; }}\n'
                   for kind, end, size in (('double', '', 'd'), ('float', 'f', 's')))


def is_64_bit(path):
    """Whether a Windows program is for 64-bit x86, by its header."""
    try:
        with open(path, 'rb') as f:
            f.seek(0x3c)
            f.seek(struct.unpack('<I', f.read(4))[0])
            return f.read(6) == b'PE\0\0\x64\x86'
    except (OSError, struct.error):
        return False


def layout(wide, folder=None):
    """A number for everything that a game's code and its runner must agree on: the registers, the tables and the calls, as the headers
    have them. Both sides carry it, and the runner compares: see runner/layout.c. It comes from the headers themselves, so another
    header is another number and nobody has to remember it. When only the meaning of something changes, say so in its header, not in a comment."""
    here = os.path.dirname(os.path.abspath(__file__))
    folders = [folder] if folder else [os.path.join(here, 'convert'), *(os.path.join(here, '..', 'convert', f) for f in ('runtime', 'runtime64', 'shared'))]
    whole = hashlib.sha256()
    for name in HEADERS[wide]:
        with open(next(path for f in folders if os.path.isfile(path := os.path.join(f, name))), encoding='utf-8') as f:
            whole.update(' '.join(COMMENT.sub(' ', f.read()).split()).encode() + b'\0')
    return whole.hexdigest()[:16]


def image_of(exe, code):
    """The program to compile in: what the converter unpacked into its folder, or the original."""
    unpacked = os.path.join(code, 'unpacked.exe')
    return unpacked if os.path.isfile(unpacked) else exe


def c_text(text):
    """In quotes for C. Other letters than ASCII become the bytes of UTF-8."""
    return '"' + ''.join(chr(b) if 32 <= b < 127 and b not in b'"\\?' else f'\\{b:03o}' for b in text.encode()) + '"'


def names(program, start_in, wide, file='', higher_level=False):
    """names.c: what the kit wants to know about a game. `file` is the program's own, below the game's folder: many
    ask for its name to find what lies beside it, or to read more from its end. The program is compiled in for its resources.
    `higher_level`: Direct3D 12 gives it a device although it asks for more than the kit has."""
    return (f'#include <stddef.h>\nconst char kit_program_name[] = {json.dumps(program)};\nconst char kit_start_folder[] = {json.dumps(start_in)};\n'
            f'const char kit_program_file[] = {c_text(file)};\nconst char guest_layout[] = "{layout(wide)}";\n'
            + ('const int kit_higher_level_device = 1;\n' if higher_level else '')
            + ROUNDING + IMAGE + (IMAGE_TABLE if wide else ''))


def loosen(path):
    """Marks what an object file takes from elsewhere as weak, so that a game's library loads even when its runner lacks a function, and
    the runner can say that the two do not fit. Only the list of names changes: told in C, the compiler would write other code."""
    with open(path, 'r+b') as f:
        data = bytearray(f.read())
        count, at = struct.unpack_from('<I', data, 16)[0], 32
        for _ in range(count):
            command, size = struct.unpack_from('<II', data, at)
            if command == 2:    # LC_SYMTAB
                table, symbols = struct.unpack_from('<II', data, at + 8)
                for symbol in range(table, table + 16 * symbols, 16):
                    if data[symbol + 4] & 0xef == 1 and not struct.unpack_from('<Q', data, symbol + 8)[0]:    # N_EXT and defined nowhere here
                        data[symbol + 6] |= 0x40    # N_WEAK_REF
            at += size
        f.seek(0)
        f.write(data)


def relieve(path):
    """Marks the functions of a C file that would hold the compiler for minutes. Returns how many bytes of C they are."""
    with open(path, encoding='utf-8') as f:
        text = f.read()
    if text.count('goto ') <= MOST_JUMPS:
        return 0
    marked = 0

    def mark(found):
        nonlocal marked
        if found[0].count('goto ') <= MOST_JUMPS:
            return found[0]
        marked += len(found[0])
        return PLAIN + found[0] + USUAL
    text = FUNCTION.sub(mark, text)
    if marked:
        with open(path, 'w', encoding='utf-8') as f:
            f.write(text)
    return marked


class Built:
    """What was compiled while one game is made, by a checksum of all that went into it. A game is often converted again when its trial has
    shown another DLL, and then all but a file or two of its C are as they were: of Silksong's 537 one changes, and all take two minutes."""
    def __init__(self, folder, code, program):
        self.folder, self.code, self.program = folder, code, program
        os.makedirs(folder, exist_ok=True)
        self.beside = hashlib.sha256()      # every C file may read these
        for name in sorted(os.listdir(code)):
            if not name.endswith('.c') and os.path.isfile(os.path.join(code, name)):
                self.beside.update(name.encode() + b'\0' + self.sum(os.path.join(code, name)))

    @staticmethod
    def sum(path):
        whole = hashlib.sha256()
        with open(path, 'rb') as f:
            while part := f.read(1 << 20):
                whole.update(part)
        return whole.digest()

    def object(self, name, make):
        """The object file of a C file. make(path) writes it when there is none yet."""
        with open(os.path.join(self.code, name), 'rb') as f:
            text = f.read()
        whole = self.beside.copy()
        whole.update(text)
        if b'.incbin' in text:              # the program itself, for its resources
            whole.update(self.sum(self.program))
        made = os.path.join(self.folder, whole.hexdigest() + '.o')
        if not os.path.isfile(made):
            part = f'{made[:-2]}.{threading.get_ident()}.part.o'
            make(part)
            os.replace(part, made)          # whole, or not there
        return made


def cores():
    """How many compilers run at once: two cores are left to the player, unless HOMEPORT_JOBS sets another number, up to all of them. It is the
    player's setting, see window/Workload.swift. However many there are, they share the memory of one Room."""
    all_of_them = os.cpu_count() or 2
    try:
        return max(1, min(all_of_them, int(os.environ['HOMEPORT_JOBS'])))
    except (KeyError, ValueError):
        return max(1, all_of_them - 2)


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
        taken = room.take(shared + PER_BYTE * sizes[name] + UNOPTIMIZED_PER_BYTE * relieve(os.path.join(folder, name)))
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


if __name__ == '__main__':  # app/CMakeLists.txt asks for the runners' numbers
    print(f'#define GUEST_LAYOUT "{layout(sys.argv[1] == "64")}"')
