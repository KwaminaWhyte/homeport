"""Turns a 32-bit Windows .exe into C that the porting kit builds as a native program.

    convert.py game.exe out_folder [--start 0x401234 ...]

Code is found by following jumps and calls from the entry point, then from every address in the program
that points into its code: exactly, when the program lists its addresses for relocation, and by trying
what looks like code when it does not. What cannot be found or translated stops the program with a
message naming the address, never silently."""
import argparse, bisect, os, re, struct, sys, uuid
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'translate'))
import capstone, ordlookup, pefile
import microsoft, movable, newer_to_c, own_libraries, registers32, setjmp, upx
from borland import Borland, unwinds_for_its_caller
from bridge_lists import bridge_calls, not_there
from capstone import x86_const as x
from flags import Everything, Flags
from left_out import LeftOut, file_table
from code_page import KNOWN, CodePage
from limits import OFTEN, THREADS, look
from named import companions
from packed import PACKED, format_tables, is_packed, mapped
from x87_cache import DECLARATIONS, Cache
from x86_to_c import CC, LOOPS, Unsupported, address, emit, read

MOST_NAMES = pefile.MAX_IMPORT_SYMBOLS = 0x10000  # pefile stops after 8192 calls, and after 8192 exports unless told; OgreMain.dll has 9355

QUIET = {'mov', 'movzx', 'movsx', 'cmp', 'test', 'lea', 'and', 'or', 'xor', 'add', 'sub', 'inc', 'dec', 'nop', 'pause'}

PER_FILE = 12000  # instructions
NOT_CODE = {'int3', 'arpl', 'les', 'lds', 'bound', 'aas', 'das', 'daa', 'aaa', 'into', 'hlt', 'in', 'out', 'insb', 'outsd', 'insd', 'outsb'}

SETJMPS = '_setjmp', '_setjmp3'                      # and its names in msvcrt.dll


def import_name(library, entry):
    """A call's name. Some libraries are asked by number, and Winsock's and OLE's numbers never change."""
    name = entry.name or ordlookup.ordLookup(library.lower(), entry.ordinal)
    return name.decode('latin-1') if name else f'#{entry.ordinal}'


def plain_name(raw):
    """An instruction's name without `bnd` and `notrack`. Those ask the processor for checks that Windows leaves off for a program
    without them, so a jump, call or return with one is a plain one."""
    return raw.mnemonic.replace('bnd ', '').replace('notrack ', '')


class Ins:
    """What the converter keeps of one instruction."""
    __slots__ = 'after kind text jumps call table entries mentions problem dubious quiet'.split()


# System libraries, C runtimes and zlib have kit bridges instead of being converted as modules.
BRIDGED_LIBRARIES = {
    'advapi32', 'comctl32', 'comdlg32', 'crtdll', 'd3d8', 'd3d9', 'd3d10', 'd3d10_1', 'd3d10core', 'd3d11', 'd3d12', 'd3dcompiler_43', 'd3dcompiler_46',
    'd3dcompiler_47', 'ddraw', 'dinput', 'dinput8', 'dsound', 'dxgi', 'faultrep', 'gdi32', 'glu32', 'imm32', 'kernel32', 'kernelbase', 'msvcrt',
    *(f'msvcr{version}{debug}' for version in (70, 71, 80, 90, 100, 110, 120) for debug in ('', 'd')), 'netapi32', 'ntdll', 'ole32',
    'oleacc', 'oleaut32', 'oledlg', 'opengl32', 'powrprof', 'psapi', 'rpcrt4', 'secur32', 'shell32', 'shlwapi', 'steam_api', 'ucrtbase', 'user32',
    'userenv', 'vcruntime140', 'version', 'wininet', 'winmm', 'winspool', 'wldap32', 'ws2_32', 'wsock32', 'wintrust', 'zlib',
}

# Libraries with no bridge yet. Importing one is reported before any code is generated,
# instead of failing only when the game first calls it.
UNSUPPORTED_LIBRARIES = {
    'urlmon': 'URLMon is not implemented yet',
}

# Windows KnownDLLs: the loader always uses the System32 copy, so a shipped file with one of these names is ignored.
KNOWN_DLLS = {
    'advapi32', 'clbcatq', 'combase', 'comdlg32', 'coml2', 'difxapi', 'gdi32', 'gdiplus', 'imagehlp', 'imm32',
    'kernel32', 'kernelbase', 'msctf', 'msvcrt', 'ntdll', 'ole32', 'oleaut32', 'psapi', 'rpcrt4', 'sechost',
    'setupapi', 'shcore', 'shell32', 'shlwapi', 'user32', 'version', 'wininet', 'wintrust',
}

# No library name shows Direct3D 3 to 7: a program asks DirectDraw for them by an identifier. By version of DirectX:
DIRECT3D_IDENTIFIERS = {3: '3BBA0080-2421-11CF-A31A-00AA00B93356', 5: '6AAE1EC1-662A-11D0-889D-00AA00BBB76A',
                        6: 'BB223240-E72B-11D0-A9B4-00AA00C0993E', 7: 'F5049E77-4861-11D2-A407-00A0C90629A8'}
DIRECT3D_LIGHT = '4417C142-33AD-11CF-816F-0000C020156E'

MODULE_EXTENSIONS = ('.dll', '.ocx')
# The Miles Sound System loads every one of these that it finds in its folder: decoders, 3D sound and filters. They are DLLs.
MILES_PLUG_INS = ('.asi', '.m3d', '.flt')
UNPACKED = 'unpacked.exe'    # beside the C, when UPX was around the program: the one to compile in
THREAD_NOTIFY_ADDRESS = 1  # the converted program's synthetic function that forwards thread events to the runtime

# Packed or protected sections cannot be translated statically.
PACKED_SECTIONS = [
    (r'\.aspack|\.adata|\.petite|\.mpress.*|pec\d?|\.pecompact.*', 'packed'),
    (r'\.bind', "Steam's wrapper (SteamStub)"),
    (r'\.vmp\d|\.themida|\.winlice', 'VMProtect or Themida'),
    (r'\.cms_[td]|\.securom', 'SecuROM'),
    (r'stxt\d+|stlport_', 'SafeDisc'),
    (r'\.arch|\.srdata|\.xpdata|\.xtls|\.xcode|denuvo.*', 'Denuvo or similar'),
]


def program_error(data):
    """Why data is not a 32-bit x86 PE program the converter can translate, or None."""
    if len(data) < 0x40 or data[:2] != b'MZ':
        return 'not a Windows program'
    at = struct.unpack_from('<I', data, 0x3c)[0]
    if at + 0x18 > len(data):
        return 'not a valid Windows program'
    if data[at:at + 4] == b'PE\0\0':
        machine = struct.unpack_from('<H', data, at + 4)[0]
        magic = struct.unpack_from('<H', data, at + 0x18)[0] if at + 0x1a <= len(data) else 0
        if machine == 0x8664:
            return '64-bit x86 program: the converter handles only 32-bit x86'
        if machine == 0xaa64:
            return '64-bit ARM program: the converter handles only 32-bit x86'
        if magic == 0x20b:
            return '64-bit PE program: the converter handles only 32-bit x86'
        if machine != 0x14c:
            return f'unsupported machine {machine:#x}: the converter handles only 32-bit x86'
        optional = at + 0x18
        directories = optional + 96  # PE32 optional header data directories
        if magic == 0x10b and len(data) >= directories + 15 * 8:
            count = struct.unpack_from('<I', data, optional + 92)[0]
            if count > 14:
                rva, size = struct.unpack_from('<II', data, directories + 14 * 8)
                if rva or size:
                    return '.NET program: it needs a .NET runtime, not machine-code conversion'
        return None
    kind = data[at:at + 2]
    if kind == b'NE':
        return '16-bit Windows program: the converter handles only 32-bit x86 PE programs'
    if kind in (b'LE', b'LX') or b'DOS/4G' in data or b'PMODE/W' in data:
        return '32-bit DOS program: the converter handles only 32-bit x86 PE programs'
    return 'DOS program: the converter handles only 32-bit x86 PE programs'


def read_file(path):
    """(a program's bytes, whether UPX was around them)."""
    with open(path, 'rb') as f:
        data = f.read()
    try:
        return (plain := upx.unpacked(data)), plain is not data
    except upx.Refused as why:
        sys.exit(f'{path}: {why}')


def is_64_bit(data):
    at = struct.unpack_from('<I', data, 0x3c)[0] if len(data) >= 0x40 and data[:2] == b'MZ' else len(data)
    return data[at:at + 6] == b'PE\0\0\x64\x86'


def identifier(text):
    return uuid.UUID(text).bytes_le


def direct3d_versions(data):
    """The versions of Direct3D before 8 that a program or library asks for. bridge_d3d7_wanted.cpp decides the same way."""
    # Microsoft's library of identifiers may have come in whole. No program asks for a light by its identifier, so where that is
    # there, only identifiers that the program points to count.
    whole, pe, found = identifier(DIRECT3D_LIGHT) in data, None, []
    for version, text in DIRECT3D_IDENTIFIERS.items():
        wanted = identifier(text)
        at = data.find(wanted)
        while at >= 0 and version not in found:
            if whole and pe is None:
                try:
                    pe = pefile.PE(data=data, fast_load=True)
                except pefile.PEFormatError:
                    return []
            place = whole and pe.get_rva_from_offset(at)
            if not whole or (place and struct.pack('<I', pe.OPTIONAL_HEADER.ImageBase + place & 0xffffffff) in data):
                found.append(version)
            at = data.find(wanted, at + 1)
    return found


def draws_with_direct3d(libraries, data):
    """The program imports a Direct3D that the bridge has, or loads one by name. Then its OpenGL is a second way to draw."""
    known, text = ('d3d8', 'd3d9', 'd3d10', 'd3d10_1', 'd3d11'), data.lower()
    return any(library.lower() in known for library in libraries) or any(f'{name}.dll'.encode() in text for name in known) or bool(direct3d_versions(data))


def check_imports(path, imports):
    """Stop before conversion when a program imports a library the bridge does not have."""
    libraries = sorted({library.lower() for library, _ in imports if library.lower() in UNSUPPORTED_LIBRARIES})
    if libraries: sys.exit(f'{path}: imports {libraries[0]}.dll: {UNSUPPORTED_LIBRARIES[libraries[0]]}')


def module_library(path):
    return os.path.splitext(os.path.basename(path))[0].upper()


def library_name(dll):
    """The library part of an import descriptor: file name without folder or extension, upper case."""
    text = dll.decode('latin-1') if isinstance(dll, bytes) else dll
    text = text.replace('\\', '/').rsplit('/', 1)[-1]
    stem, ext = os.path.splitext(text)
    return (stem if ext else text).upper()


def is_bridged_library(key):
    key = key.lower()
    return (key in BRIDGED_LIBRARIES or key.startswith(('d3dx9_', 'xaudio2_', 'x3daudio1_', 'xapofx1_'))
            or key.startswith('api-ms-win-') or key.startswith('ext-ms-'))


def parse_forwarder(text):
    """A forwarder string such as KERNEL32.Sleep or D3DX9_43.#5: library key and symbol."""
    library, dot, symbol = text.rpartition('.')
    if not dot or not library or not symbol:
        raise ValueError(text)
    library = library.replace('\\', '/').rsplit('/', 1)[-1]
    lower = library.lower()
    for extension in ('.dll', '.ocx', '.drv', '.sys'):
        if lower.endswith(extension):
            library = library[:-len(extension)]
            break
    if not library:
        raise ValueError(text)
    if symbol.startswith('#'):
        digits = symbol[1:]
        if not digits.isdigit():
            raise ValueError(text)
        symbol = f'#{int(digits)}'
    return library.upper(), symbol


class Program:
    def __init__(self, path):
        self.path = path
        self.folder = os.path.dirname(os.path.abspath(path))
        self.library = module_library(path)
        self.data, self.was_packed = data, _ = read_file(path)
        if error := program_error(data):
            sys.exit(f'{path}: {error}')
        pe = self.pe = pefile.PE(data=data, fast_load=True, max_symbol_exports=MOST_NAMES)
        pe.parse_data_directories([pefile.DIRECTORY_ENTRY[f'IMAGE_DIRECTORY_ENTRY_{n}'] for n in ('IMPORT', 'DELAY_IMPORT', 'BASERELOC', 'TLS', 'EXPORT')])
        for section in pe.sections:
            name = section.Name.rstrip(b'\0').decode('latin-1')
            for pattern, what in PACKED_SECTIONS:
                if re.fullmatch(pattern, name, re.I):
                    sys.exit(f'{path}: {what}: unpack or strip it before conversion')
        if is_packed(pe):
            sys.exit(f'{path}: {PACKED}')
        o = pe.OPTIONAL_HEADER
        preferred = o.ImageBase
        self.base, self.entry = preferred, preferred + o.AddressOfEntryPoint
        self.module = bool(pe.FILE_HEADER.Characteristics & 0x2000)  # IMAGE_FILE_DLL
        self.image = mapped(pe)
        self.imports = {}
        for d in getattr(pe, 'DIRECTORY_ENTRY_IMPORT', []):
            for i in d.imports:
                self.imports[i.address] = (library_name(d.dll), import_name(d.dll, i))
        # A delay-loaded library is optional until the program calls it, so it does not stop conversion.
        check_imports(path, self.imports.values())
        at_start = set(self.imports)
        # Delay-loaded calls are written as usual calls through a slot: fill it at load time as Windows eventually would.
        for d in getattr(pe, 'DIRECTORY_ENTRY_DELAY_IMPORT', []):
            for i in d.imports:
                self.imports[i.address] = (library_name(d.dll), import_name(d.dll, i))
        self.delayed = self.imports.keys() - at_start
        directories = pe.OPTIONAL_HEADER.DATA_DIRECTORY
        self.export_rva, self.export_size = (directories[0].VirtualAddress, directories[0].Size) if directories else (0, 0)
        self.exports, self.export_names, self.export_ordinals, self.forwarders = {}, {}, {}, {}
        if hasattr(pe, 'DIRECTORY_ENTRY_EXPORT'):
            for symbol in pe.DIRECTORY_ENTRY_EXPORT.symbols:
                name = symbol.name.decode('latin-1') if symbol.name else None
                rva = symbol.address
                self.exports[symbol.ordinal] = (name, rva)
                if name is not None:
                    self.export_names[name] = rva
                    self.export_ordinals[name] = symbol.ordinal
                if self.is_forwarder_rva(rva):
                    text = self.read_text(rva)
                    if not text:
                        sys.exit(f'{path}: export {name or "#" + str(symbol.ordinal)} has a forwarder that is not text')
                    self.forwarders[symbol.ordinal] = text
        self.relocations = [(e.rva, e.type) for b in getattr(pe, 'DIRECTORY_ENTRY_BASERELOC', []) for e in b.entries if e.type in (1, 3)]
        self.relocated = {self.base + rva for rva, kind in self.relocations if kind == 3}
        self.tls, self.callbacks = None, []
        self.tls_directory = None
        if hasattr(pe, 'DIRECTORY_ENTRY_TLS'):
            t = pe.DIRECTORY_ENTRY_TLS.struct
            self.tls_directory = (t.StartAddressOfRawData, t.EndAddressOfRawData, t.SizeOfZeroFill, t.AddressOfIndex, t.AddressOfCallBacks)
            self.set_tls(preferred)
        self.code = [(self.base + s.VirtualAddress, self.base + s.VirtualAddress + max(s.Misc_VirtualSize, s.SizeOfRawData))
                     for s in pe.sections if s.Characteristics & 0x20000000]
        self.rebase(preferred)
        self.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        self.md.detail = True
        self.setjmps = {}
        self.known, self.tables, self.places, self.bytes, self.starts = {}, {}, {}, set(), set()
        self.threads = any(n in THREADS for _, n in self.imports.values())

    def set_tls(self, at):
        if self.tls_directory is None: return
        start, end, zeros, index, callbacks = self.tls_directory
        delta = (at - self.pe.OPTIONAL_HEADER.ImageBase) & 0xffffffff
        add = lambda v: (v + delta) & 0xffffffff if v else 0
        start, end, index, callbacks = add(start), add(end), add(index), add(callbacks)
        self.tls = (start, end - start, zeros, index)
        self.callbacks = []
        while callbacks and (f := self.dword(callbacks)):
            self.callbacks.append(f)
            callbacks += 4

    def rebase(self, at):
        """Load a DLL at another address, applying its own base relocations as Windows does."""
        preferred = self.pe.OPTIONAL_HEADER.ImageBase
        if at == preferred:
            return
        delta = (at - preferred) & 0xffffffff
        for rva, kind in self.relocations:
            if kind == 3:
                value = (struct.unpack_from('<I', self.image, rva)[0] + delta) & 0xffffffff
                struct.pack_into('<I', self.image, rva, value)
            elif kind == 1:
                value = (struct.unpack_from('<H', self.image, rva)[0] + (delta >> 16)) & 0xffff
                struct.pack_into('<H', self.image, rva, value)
        self.base, self.entry = at, at + self.pe.OPTIONAL_HEADER.AddressOfEntryPoint
        self.code = [(at + s.VirtualAddress, at + s.VirtualAddress + max(s.Misc_VirtualSize, s.SizeOfRawData))
                     for s in self.pe.sections if s.Characteristics & 0x20000000]
        self.imports = {(slot - preferred + at) & 0xffffffff: value for slot, value in self.imports.items()}
        self.delayed = {(slot - preferred + at) & 0xffffffff for slot in self.delayed}
        self.relocated = {at + rva for rva, kind in self.relocations if kind == 3}
        self.set_tls(at)

    def export_starts(self):
        """Exported functions in this image's code, which a DLL entry point may not reach."""
        return {self.base + rva for ordinal, (_, rva) in self.exports.items() if ordinal not in self.forwarders and self.is_code(self.base + rva)}

    def is_forwarder_rva(self, rva):
        return bool(rva and self.export_size and self.export_rva <= rva < self.export_rva + self.export_size)

    def read_text(self, rva, limit=512):
        if rva < 0 or rva >= len(self.image):
            return None
        end = self.image.find(b'\0', rva, min(len(self.image), rva + limit))
        return bytes(self.image[rva:end]).decode('latin-1') if end >= 0 else None

    def export_at(self, symbol):
        """The export a name or #ordinal asks for: (label, ordinal, rva, forwarder or None), or None."""
        if symbol.startswith('#'):
            try:
                ordinal = int(symbol[1:], 10)
            except ValueError:
                return None
            entry = self.exports.get(ordinal)
            if not entry:
                return None
            return symbol, ordinal, entry[1], self.forwarders.get(ordinal)
        if symbol not in self.export_names:
            return None
        ordinal = self.export_ordinals[symbol]
        return symbol, ordinal, self.export_names[symbol], self.forwarders.get(ordinal)

    def needed(self):
        """What Windows looks up before it starts this program or DLL: (library, name)."""
        return [found for slot, found in self.imports.items() if slot not in self.delayed]

    def forward_libraries(self):
        out = set()
        for text in self.forwarders.values():
            try:
                out.add(parse_forwarder(text)[0])
            except ValueError:
                pass
        return out

    def is_code(self, a):
        for lo, hi in self.code:  # asked for each instruction: any() with a generator takes three times as long
            if lo <= a < hi: return True
        return False

    def dword(self, a):
        i = a - self.base
        return struct.unpack_from('<I', self.image, i)[0] if 0 <= i <= len(self.image) - 4 else None

    def at(self, a):
        """The instruction at an address, None where there is none."""
        if a not in self.known:
            i = a - self.base
            raw = next(self.md.disasm(self.image[i:i + 16], a, 1), None)
            if raw:
                self.known[a] = self.translate(raw)
            elif 0 <= i <= len(self.image) - 3 and self.image[i] == 0x0f and self.image[i + 1] == 0x18 and self.image[i + 2] & 0xc0 == 0xc0:
                # PREFETCHh with a register operand is a hint that processors carry out as a NOP; some compilers emit it as padding.
                r = Ins()
                r.after, r.kind, r.text, r.jumps, r.call, r.table, r.entries, r.problem, r.dubious, r.mentions, r.quiet = (
                    a + 3, 'plain', '', (), None, None, None, None, False, (), True)
                self.known[a] = r
            else:
                self.known[a] = None
            if not len(self.known) % OFTEN: look(self.path, len(self.known), sum(s.SizeOfRawData for s in self.pe.sections))
        return self.known[a]

    def translate(self, raw):
        r = Ins()
        m, ops, a = plain_name(raw), raw.operands, raw.address
        r.after, r.kind, r.text, r.jumps, r.call, r.table, r.entries, r.problem = a + raw.size, 'plain', '', (), None, None, None, None
        r.dubious = m in NOT_CODE or raw.op_str in ('es', 'cs', 'ss', 'ds')
        direct = ops[0].imm & 0xffffffff if ops and ops[0].type == x.X86_OP_IMM else None
        try:
            if m == 'jmp' or m == 'call':
                r.kind = m
                if direct is not None:
                    r.jumps, r.call = ((direct,), None) if m == 'jmp' else ((), direct)
                else:
                    r.text = read(raw, ops[0])
            elif m in LOOPS or m[0] == 'j':
                if m.startswith('loop') and 0x67 in raw.prefix: raise Unsupported(m)  # counts in cx
                r.kind, r.text, r.jumps = 'branch', LOOPS.get(m) or CC[m[1:]], (direct,)
            elif m == 'ret' or (m.endswith(' ret') and m.split(' ')[0] in ('rep', 'repz', 'repe', 'repne')):
                r.kind, r.text = 'end', f'RETURN({ops[0].imm if ops else 0});'
            else:
                r.text = emit(raw)
        except (Unsupported, KeyError):
            r.problem = f'{m} {raw.op_str}'
        if m in ('int3', 'ud2'):
            r.problem, r.kind, r.text, r.dubious = None, 'end', f'FAULT({"0x80000003u" if m == "int3" else "0xc000001du"})', False
        elif m == 'int' and ops[0].imm == 0x29:
            r.problem, r.kind, r.text = None, 'end', 'SAVE; guest_end(ecx); return;'
        elif r.problem or m in ('hlt', 'int'):
            r.kind, r.text = 'end', f'SAVE; unsupported(0x{a:x}u,"{m} {raw.op_str}"); return;'
        mentions = []
        for op in ops:
            if op.type == x.X86_OP_MEM and op.mem.disp and self.is_code(v := op.mem.disp & 0xffffffff):
                if op.mem.index and op.mem.scale == 4:
                    if m == 'jmp': r.table = v
                    else: r.entries = v
                elif not self.relocated:
                    mentions.append(v)
                    if op.size == 1 and (op.mem.base or op.mem.index): self.bytes.add(v)
            elif op.type == x.X86_OP_IMM and op.size == 4 and r.kind == 'plain' and self.is_code(v := op.imm & 0xffffffff):
                if not self.relocated or any(b in self.relocated for b in range(a + 1, a + raw.size - 3)):
                    mentions.append(v)
        r.mentions = tuple(mentions)
        r.quiet = r.kind == 'branch' or m in QUIET and (m in ('cmp', 'test') or not ops or ops[0].type == x.X86_OP_REG)
        return r

    def table(self, base):
        """The addresses in a jump table. It ends where another begins, or at anything that is not code."""
        if base not in self.tables:
            self.tables[base] = None
        if self.tables[base] is None:
            out = []
            entry = lambda at: self.is_code(t := self.dword(at) or 0) and (not self.relocated or at in self.relocated) and t
            # An index counted down to 0, or stopping short of it, has its entries before the base. memcpy and memmove do both.
            # Borland puts the table right behind the jump, whose last bytes are the base itself.
            at = base - 4
            while len(out) < 8 and (t := entry(at)) and t != base:
                out.append(t)
                at -= 4
            first = at + 4
            # An index that is never 0 leaves other bytes in the first place.
            at = base if entry(base) else base + 4
            while (t := entry(at)) and len(out) < 4096 and (at == base or at not in self.tables):
                out.append(t)
                at += 4
            self.tables[base], self.places[base] = tuple(out), range(first, at, 4)
        return self.tables[base]

    def jumps(self, ins):
        return self.table(ins.table) if ins.table else ins.jumps

    def walk(self, start):
        """Every instruction reachable from start without entering another function."""
        body, todo = {}, [start]
        while todo:
            a = todo.pop()
            while a not in body and self.is_code(a) and (a == start or a not in self.starts):
                body[a] = ins = self.at(a)
                if not ins:
                    break
                todo += self.jumps(ins)
                if ins.kind in ('jmp', 'end'):
                    break
                a = ins.after
        return body

    def is_setjmp(self, ins, a):
        """Whether the instruction at a calls setjmp: the program's own, or msvcrt's, by its place among the imports or a jump there."""
        if ins.kind != 'call': return False
        if ins.call and self.is_code(ins.call):
            if ins.call not in self.setjmps:
                i = ins.call - self.base
                self.setjmps[ins.call] = setjmp.is_setjmp(self.md.disasm(self.image[i:i + 256], ins.call, setjmp.MOST))
            if self.setjmps[ins.call]: return True
        at = ins.call if ins.call and self.is_code(ins.call) else a
        opcode, slot = struct.unpack_from('<HI', self.image, at - self.base) if at - self.base + 6 <= len(self.image) else (0, 0)
        return opcode == (0x25ff if ins.call else 0x15ff) and self.imports.get(slot, ('', ''))[1] in SETJMPS

    def data_pointers(self):
        tables = format_tables(self.pe, self.base)
        for s in self.pe.sections:
            if s.Name.startswith(b'.rsrc') or (s.Characteristics & 0x20000000 and not self.relocated):
                continue
            lo = self.base + s.VirtualAddress
            hi = lo + min(s.SizeOfRawData, s.Misc_VirtualSize) - 3
            for a in (r for r in self.relocated if lo <= r < hi) if self.relocated else range(lo, hi, 4):
                if self.is_code(v := self.dword(a)) and not any(lo <= a < hi for lo, hi in tables):
                    yield v

    def plausible(self, a):
        """Whether an address decodes to clean code up to a jump or return."""
        for _ in range(400):
            ins = self.at(a) if self.is_code(a) else None
            if not ins or ins.dubious:
                return False
            if ins.kind in ('jmp', 'end'):
                return True
            a = ins.after
        return True

    def stands_alone(self, a, run_into):
        """Whether code that is part of a function, because it is jumped to, is a function too when something points at it. Such
        code is where a compiler starts one, nothing runs on into it, and no switch goes there."""
        return not a % 16 and a not in run_into and not any(a in table for table in self.tables.values() if table)

    def find(self, extra):
        entry = [self.entry] if self.pe.OPTIONAL_HEADER.AddressOfEntryPoint else []    # a DLL can be without: Windows then calls nothing
        borland = Borland(self)
        self.starts = {*entry, *self.callbacks, *extra, *borland.starts}
        asked = set(self.starts)
        pending, reached, run_into, mentioned = set(self.starts), set(), set(), set(self.data_pointers())
        self.pointed = set(self.starts)  # an address of each is somewhere in the program
        while pending:
            sure = set()  # starts even in the middle of a function
            while pending:
                body = self.walk(start := pending.pop())
                fresh = body.keys() - reached
                reached |= fresh
                for a in fresh:
                    if ins := body[a]:
                        mentioned.update(ins.mentions)
                        if ins.kind not in ('jmp', 'end'): run_into.add(ins.after)
                        sure.update(borland.handler(a))
                        borland.follow(start, a, ins)
                        if ins.entries:
                            mentioned.update(self.table(ins.entries))
                        if self.is_setjmp(ins, a):
                            mentioned.add(ins.after)  # longjmp comes back here
                            sure.add(ins.after)
                        if ins.kind == 'call' and unwinds_for_its_caller(self, start, a, body):
                            mentioned.add(ins.after)
                            sure.add(ins.after)
                        if ins.call and self.is_code(ins.call) and ins.call not in self.starts:
                            self.starts.add(ins.call)
                            pending.add(ins.call)
            in_tables = {at for place in self.places.values() for at in place}
            if borland.found:
                sure |= borland.behind_calls() | borland.handlers(mentioned) | {code for v in mentioned for code in borland.units(v)}
                mentioned = sure | {v for v in mentioned - self.starts - in_tables if borland.is_code(v)}
            self.pointed |= mentioned
            in_tables |= self.bytes & {place.stop for place in self.places.values()}  # a switch's smaller table, right behind
            for v in mentioned - self.starts:
                if v in sure or self.relocated or v not in in_tables and (v not in reached or self.stands_alone(v, run_into)) and self.plausible(v):
                    self.starts.add(v)
                    pending.add(v)
                    asked.add(v)
            mentioned = set()
        self.tables = dict.fromkeys(self.tables)  # now that every table is known, find where each ends
        self.guessed = len(asked)
        self.functions = {a: self.walk(a) for a in sorted(self.starts)}


def write_function(p, start, problems, flags=Everything()):
    body = p.functions[start]
    order = sorted(body)
    following = dict(zip(order, order[1:]))
    targets = {start}
    for a in order:
        if ins := body[a]:
            targets.update(p.jumps(ins))
            if ins.kind not in ('jmp', 'end') and following.get(a) != ins.after:
                targets.add(ins.after)
    out = [f'void sub_{start:08x}(Cpu *c)', '{', f'    ENTRY({flags.at_start[start]}, {flags.returned(start)}, {flags.jumped()});']
    if order[0] != start:
        out.append(f'    goto L_{start:08x};')

    def looks(t, at):
        """Whether the loop from t to the jump at `at` only reads: nothing in it changes memory or calls."""
        while t < at:
            if not (ins := body.get(t)) or not ins.quiet: return False
            t = ins.after
        return t == at

    def go(t, at=0):
        if t in body:
            if not p.threads or t > at: return f'goto L_{t:08x};'
            return f'{{ {f"LOOK(0x{at:x}u)" if looks(t, at) else "LOOP"}; goto L_{t:08x}; }}'
        if t in p.functions:
            return f'GO(sub_{t:08x}, {flags.at_start[t]});'
        return f'{{ SAVE; missing(c,0x{t:x}u); return; }}'

    floats = Cache()

    def leave():
        if back := floats.flush():
            out.append(f'    {back}')

    for a in order:
        ins = body[a]
        if a in targets:
            leave()
            out.append(f'L_{a:08x}:;')
        if not ins or ins.kind != 'plain':
            leave()
        if not ins:
            problems.append((a, 'not an instruction'))
            out.append(f'    SAVE; unsupported(0x{a:x}u,"?"); return;')
            continue
        if ins.problem:
            problems.append((a, ins.problem))
        if ins.kind == 'call' and ins.call is not None:
            act = f'sub_{ins.call:08x}(c);' if ins.call in p.functions else f'missing(c,0x{ins.call:x}u);'
            line = f'PUSH(0x{ins.after:x}u); SAVE_FOR({flags.called(start, ins)}); {act} CALLED(0x{ins.after:x}u, {flags.after[start, ins.after]});'
        elif ins.kind == 'call':
            line = f'{{ uint32_t t={ins.text}; PUSH(0x{ins.after:x}u); SAVE_FOR({flags.called(start, ins)}); call_guest(c,t); }} '\
                   f'CALLED(0x{ins.after:x}u, {flags.after[start, ins.after]});'
        elif ins.kind == 'jmp' and ins.jumps:
            line = go(ins.jumps[0], a)
        elif ins.kind == 'jmp':
            cases = ' '.join(f'case 0x{t:x}u: {go(t, a)}' for t in sorted(set(p.jumps(ins))))
            line = f'{{ uint32_t t={ins.text}; switch(t){{ {cases} default: JUMP(t); }} }}'
        elif ins.kind == 'branch':
            line = f'if({ins.text}) {go(ins.jumps[0], a)}'
        else:
            line = floats.rewrite(ins.text)
            if a == start and line.startswith('esp=') and line.count(';') == 1:  # an exception's landing place takes its function's stack back
                line = f'SET_STACK(0x{a:x}u,{line[4:-1]});'
        out.append(f'    {line}')
        if ins.kind not in ('jmp', 'end') and following.get(a) != ins.after:
            leave()
            out.append(f'    {go(ins.after)}')
    leave()
    if floats.used:
        out.insert(2, DECLARATIONS)
    return [*registers32.register_lines(out), *out, '}']


def write_module_images(modules, written):
    for index, module in enumerate(modules):
        data, lines = module.data, []
        for at in range(0, len(data), 16):
            lines.append('  ' + ', '.join(f'0x{b:02x}' for b in data[at:at + 16]) + ',')
        written[f'module_{index}.c'] = (
            '/* Generated from a DLL the game ships with. Do not edit or share. */\n'
            f'const unsigned char guest_module_{index}_image[] = {{\n' + '\n'.join(lines) + '\n};\n')


def module_files(root):
    """Every .dll and .ocx under root, by lower-case file name."""
    index, root = {}, os.path.abspath(root)
    try:
        for here, folders, names in os.walk(root):
            folders.sort()
            for name in sorted(names):
                if name.lower().endswith(MODULE_EXTENSIONS):
                    index.setdefault(name.lower(), []).append(os.path.join(here, name))
    except OSError:
        pass
    return index


def miles_plug_ins(module):
    """The plug-ins beside a Miles library, or in the mss or miles folder there. Nothing imports them by name."""
    if not re.fullmatch(r'MSS\d+', module.library):
        return []
    found = []
    try:
        folders = [module.folder] + sorted(e.path for e in os.scandir(module.folder) if e.is_dir() and e.name.lower() in ('mss', 'miles'))
        for folder in folders:
            for name in sorted(os.listdir(folder)):
                path = os.path.join(folder, name)
                if name.lower().endswith(MILES_PLUG_INS):
                    with open(path, 'rb') as f:
                        if not program_error(f.read()):
                            found.append(path)
    except OSError:
        pass
    return found


def needed_libraries(program):
    """Libraries a program names: its imports and delay imports, and the targets of its forwarded exports."""
    for library, _ in program.imports.values():
        yield library.upper()
    yield from program.forward_libraries()


def discover_modules(exe, exe_program, extra=(), read_program=None, is_bridged=is_bridged_library, fits=lambda path: True, left=None, look=None, without=()):
    """DLLs/OCX files the exe or a converted DLL imports or forwards to, beside or under the exe, and requested ones.
    `look` is a folder to look in for those too whose names stand in the program or in a DLL of it.
    Those in `without` are left out, unless the program imports them.
    What cannot be converted goes into `left`, a LeftOut, or stops here when there is none."""
    def read(path, imported=True):
        if microsoft.is_microsofts(path):
            brought = left is not None and microsoft.is_brought(module_library(path)) and not is_bridged(module_library(path))
            return left.add(path, microsoft.WHY) if brought else None
        if not imported and module_library(path) in map(module_library, without):
            return left.add(path, 'the game stopped in it when it was tried')
        if left is not None:
            return left.read(path, read_program or Program, imported)
        module = (read_program or Program)(path)
        return module if module.module else sys.exit(f'{path}: not a DLL')

    folder = os.path.abspath(os.path.dirname(os.path.abspath(exe)))
    indexes = {}

    def find(key, owner_folder):
        """Prefer the owner's folder, then the exe's, then the shallowest subfolder."""
        candidates = []
        for root, base_priority in ((owner_folder, 0), (folder, 1)):
            root = os.path.abspath(root)
            if root not in indexes:
                indexes[root] = module_files(root)
            for rank, extension in enumerate(MODULE_EXTENSIONS):
                for path in filter(fits, indexes[root].get(key.lower() + extension, [])):
                    here = os.path.dirname(path)
                    if here == owner_folder:
                        priority = 0
                    elif here == folder:
                        priority = 1
                    else:
                        priority = 2
                    relative = os.path.relpath(path, root).lower()
                    depth = relative.count(os.sep)
                    candidates.append(((priority, depth, rank, relative, path), path))
        if not candidates:
            return None
        return min(candidates)[1]

    modules, seen = [], {module_library(exe)}
    there = module_files(look) if look else {}
    queue, imported = [exe_program], {library.upper() for library in needed_libraries(exe_program)}
    for path in extra:
        path = os.path.abspath(path)
        key = module_library(path)
        if key in seen:
            continue
        seen.add(key)
        if module := read(own_libraries.path_of(key, fits) or path, key in imported):
            modules.append(module)
            queue.append(module)
    while queue:
        program = queue.pop(0)
        owner_folder = program.folder
        for path in miles_plug_ins(program):
            if module_library(path) not in seen:
                seen.add(module_library(path))
                if module := read(path):
                    modules.append(module)
                    queue.append(module)
        for library in needed_libraries(program):
            key = library.upper()
            if key in seen or key == program.library:
                continue
            if is_bridged(key):
                continue  # the kit's bridge wins over a local copy (pass --module to convert one explicitly)
            path = own_libraries.path_of(key, fits) or find(key, owner_folder)
            if not path:
                if left is not None and microsoft.is_brought(key): left.add(f'{library.lower()}.dll', microsoft.WHY)
                continue
            seen.add(key)
            if module := read(path):
                modules.append(module)
                queue.append(module)
        for name in companions(program.data, there, exe if program is exe_program else None):
            key = module_library(name)
            path = own_libraries.path_of(key, fits) or min(filter(fits, there.get(name, [])), key=lambda path: (path.count(os.sep), path), default=None)
            if not path or key in seen or is_bridged(key) or key.lower() in KNOWN_DLLS:
                continue
            seen.add(key)
            if module := read(path, imported=False):
                modules.append(module)
                queue.append(module)
    return modules


def resolve_module_export(module, symbol, by_library, bridges, owner, seen=None):
    """Where an export of a converted DLL goes: another module's code, or a bridged system call."""
    seen = set() if seen is None else seen
    key = module.library
    entry = module.export_at(symbol)
    if entry is None and own_libraries.is_ours(module.path):
        return 'import', key, symbol     # not in ours yet: the report names it, and the program stops there by its name
    if entry is None:
        sys.exit(f'{owner}: {key} does not export {symbol}')
    label, ordinal, rva, forward = entry
    if forward is None:
        return 'linked', module.base + rva
    try:
        target_key, target_symbol = parse_forwarder(forward)
    except ValueError:
        sys.exit(f'{owner}: {key} export {label} has a malformed forwarder "{forward}"')
    if (module.path, ordinal) in seen:
        sys.exit(f'{owner}: {key} export {label} forwards to {forward}, which loops back to itself')
    target = by_library.get(target_key)
    if target is not None:
        return resolve_module_export(target, target_symbol, by_library, bridges, owner, seen | {(module.path, ordinal)})
    if target_key.lower() in UNSUPPORTED_LIBRARIES:
        sys.exit(f'{owner}: {key} export {label} forwards to {forward}: {UNSUPPORTED_LIBRARIES[target_key.lower()]}')
    if not is_bridged_library(target_key):
        sys.exit(f'{owner}: {key} export {label} forwards to {forward}, but {target_key} is not a converted module or a bridged library')
    bridge = f'{target_key}{target_symbol}' if target_symbol.startswith('#') else target_symbol
    if bridges is not None and bridge not in bridges:
        sys.exit(f'{owner}: {key} export {label} forwards to {forward}, which the bridge does not have')
    return 'import', target_key, target_symbol


def resolve_imports(exe, modules, bridges=None):
    """Named system calls, and slots resolved to code or data exports of converted DLLs (following forwards)."""
    if bridges is None:
        bridges = bridge_calls()
    by_library = {module_library(module.path): module for module in [exe, *modules]}     # a plug-in may import from the program
    guest_imports, linked = [], []
    for owner in [exe, *modules]:
        for slot, (library, name) in owner.imports.items():
            module = by_library.get(library)
            if module is None or module is owner is exe:
                guest_imports.append((slot, library, name))
                continue
            try:
                kind, *value = resolve_module_export(module, name, by_library, bridges, owner.path)
            except SystemExit:
                if slot not in owner.delayed:
                    raise
                kind, value = 'import', (library, name)     # looked for when it is called: until then nothing is wrong
            if kind == 'import':
                guest_imports.append((slot, value[0], value[1]))
            else:
                linked.append((slot, value[0]))
    return guest_imports, linked


def write_files(folder, written):
    """Writes {name: text or bytes} and removes everything else. A file that stays the same is left alone, so that it is not compiled again."""
    os.makedirs(folder, exist_ok=True)
    for old in os.listdir(folder):
        if old not in written and os.path.isfile(f'{folder}/{old}'):
            os.remove(f'{folder}/{old}')
    for name, what in written.items():
        if what is not None: write_file(f'{folder}/{name}', what)   # None: it is there already


def write_file(path, what):
    what = what if isinstance(what, bytes) else what.encode()
    if os.path.exists(path):
        with open(path, 'rb') as f:
            if f.read() == what:
                return
    with open(path, 'wb') as f:
        f.write(what)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('exe')
    ap.add_argument('out')
    ap.add_argument('--start', action='append', default=[], type=lambda s: int(s, 0), help='code the program reached that was not found')
    ap.add_argument('--module', action='append', default=[], help='a DLL the program loads while it runs')
    ap.add_argument('--without', action='append', default=[], metavar='NAME', help='a DLL to leave out')
    ap.add_argument('--code-page', type=int, choices=sorted(KNOWN), help='the 8-bit code page, when its resources tell a wrong one or none')
    ap.add_argument('--look', metavar='FOLDER', help='take the DLLs in there along whose names stand in the program')
    a = ap.parse_args()
    sys.setrecursionlimit(10000)
    with open(a.exe, 'rb') as f:
        if is_64_bit(f.read()):
            import convert64
            return convert64.convert(a)
    p = Program(a.exe)
    left, bridges, page = LeftOut(), bridge_calls(), CodePage(p.pe, a.code_page)

    def settle(modules):
        modules = left.settle(modules, lambda *asked: resolve_module_export(*asked[:3], bridges, asked[3]), p)
        left.check(p)
        return modules

    modules = settle(discover_modules(a.exe, p, a.module, left=left, look=a.look, without=a.without))
    # Windows initializes a DLL after the DLLs it imports: dependencies first.
    by_library = {module_library(module.path): module for module in modules}

    def dependencies(module):
        names = {library.upper() for library, _ in module.imports.values()}
        for text in module.forwarders.values():
            try:
                names.add(parse_forwarder(text)[0])
            except ValueError:
                pass
        names.discard(module.library)
        return [by_library[name] for name in names if name in by_library]

    ordered, remaining = [], list(modules)
    while remaining:
        ready = [m for m in remaining if all(dep in ordered for dep in dependencies(m))]
        if not ready:
            ready = [remaining[0]]
        for m in ready:
            ordered.append(m)
            remaining.remove(m)
    modules = ordered
    occupied = [(p.base, p.base + len(p.image))]
    low, high = 0x10000000, 0x2f000000  # the range the runtime keeps for the heap and mapped DLLs
    def overlaps(at, size):
        return any(at < end and start < at + size for start, end in occupied)
    for module in modules:
        size = len(module.image)
        if module.base < low or module.base + size > high or overlaps(module.base, size):
            at = low
            while at + size <= high and overlaps(at, size):
                ends = [end for start, end in occupied if at < end and start < at + size and start >= at]
                at = (max(ends) + 0xffff) & ~0xffff if ends else at + 0x10000
            if at + size > high:
                left.add(module.path, 'it has no room below the heap')
                continue
            module.rebase(at)
        occupied.append((module.base, module.base + size))
        left.find_code(module, module.export_starts())
    modules = settle([m for m in modules if m.library not in left])
    imported = any(library == p.library for m in modules for library, _ in m.imports.values())
    p.find({*a.start, *p.export_starts()} if imported else a.start)
    if any(owner.threads for owner in [p, *modules]):
        for owner in [p, *modules]:
            owner.threads = True
    guest_imports, linked = resolve_imports(p, modules, bridges)
    module_index = {module_library(m.path): i for i, m in enumerate(modules)}
    module_deps = []
    for i, m in enumerate(modules):
        deps = {module_index[lib.upper()] for lib, _ in m.imports.values() if lib.upper() in module_index and module_index[lib.upper()] != i}
        for text in m.forwarders.values():
            try:
                target_key, _ = parse_forwarder(text)
            except ValueError:
                continue
            if target_key in module_index and module_index[target_key] != i:
                deps.add(module_index[target_key])
        module_deps.append(sorted(deps))
    startup_modules = set()
    pending_modules = [module_index[lib.upper()] for lib, _ in p.imports.values() if lib.upper() in module_index]
    while pending_modules:
        index = pending_modules.pop()
        if index in startup_modules:
            continue
        startup_modules.add(index)
        pending_modules.extend(module_deps[index])
    programs = [(p, [])] + [(module, []) for module in modules]
    all_names = sorted({n for owner in [p, *modules] for n in owner.functions})
    head = '/* Generated from the original program by convert.py. Do not edit or share. */\n#include "guest.h"\n#include "program.h"\n\n'
    written = {'program.h': ''.join(f'__attribute__((noinline)) void sub_{n:08x}(Cpu *c);\n' for n in all_names)}
    files, size = [[]], 0
    problems, flags = [], Flags([p, *modules])
    for owner in [p, *modules]:
        for n in sorted(owner.functions):
            files[-1].append('\n'.join(write_function(owner, n, problems, flags)) + '\n\n')
            size += len(owner.functions[n])
            if size > PER_FILE:
                files.append([])
                size = 0
    for i, text in enumerate(files):
        written[f'code_{i:03}.c'] = head + ''.join(text)
    write_module_images(modules, written)
    tls = p.tls or (0, 0, 0, 0)
    externs = ''.join(f'extern const unsigned char guest_module_{i}_image[];\n' for i in range(len(modules)))
    for i in range(len(modules)):
        externs += f'const uint32_t guest_module_{i}_deps[] = {{{", ".join(f"{d}u" for d in module_deps[i]) or "0"}}};\n'
        if modules[i].callbacks:
            values = ', '.join(f'0x{v:x}u' for v in modules[i].callbacks)
            externs += f'const uint32_t guest_module_{i}_callbacks[] = {{{values}, 0}};\n'
    module_lines = []
    for i, m in enumerate(modules):
        tls_data, tls_size, tls_zeros, tls_index = m.tls or (0, 0, 0, 0)
        callbacks = f'guest_module_{i}_callbacks' if m.callbacks else '0'
        module_lines.append(
            f'    {{"{os.path.basename(m.path)}", 0x{m.base:x}u, guest_module_{i}_image, 0x{len(m.data):x}u, 0x{m.entry if m.pe.OPTIONAL_HEADER.AddressOfEntryPoint else 0:x}u, '
            f'{1 if i in startup_modules else 0}u, guest_module_{i}_deps, {len(module_deps[i])}u, '
            f'0x{tls_data:x}u, 0x{tls_size:x}u, 0x{tls_zeros:x}u, 0x{tls_index:x}u, {callbacks}}},\n')
    module_table = ''.join(module_lines) or '    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},\n'
    linked_table = ''.join(f'    {{0x{slot:x}u, 0x{address:x}u}},\n' for slot, address in sorted(linked)) or '    {0, 0},\n'
    written['program.c'] = (
        head + 'extern void guest_thread_notifications(uint32_t reason);\n'
        'static void guest_thread_notify(Cpu *c)\n{\n'
        '    uint32_t esp = c->esp;\n'
        '    guest_thread_notifications(M32(esp + 8));\n'
        '    c->eip = M32(esp);\n'
        '    c->esp = esp + 16;\n'
        '}\n\n'
        'const GuestFunction guest_functions[] = {\n    {1u, guest_thread_notify},\n' + ''.join(f'    {{0x{n:x}u, sub_{n:08x}}},\n' for n in all_names) + '};\n'
        f'const size_t guest_function_count = {len(all_names) + 1};\n'
        'const GuestImport guest_imports[] = {\n' + ''.join(f'    {{0x{s:x}u, "{d}", "{n}"}},\n' for s, d, n in sorted(guest_imports)) + '};\n'
        f'const size_t guest_import_count = {len(guest_imports)};\n'
        'const GuestLinkedImport guest_linked_imports[] = {\n' + linked_table + '};\n'
        f'const size_t guest_linked_import_count = {len(linked)};\n'
        + externs + movable.table([p, *modules]) + left.table() + file_table((i, m.path) for i, m in enumerate(modules)) + 'const GuestModule guest_modules[] = {\n' + module_table + '};\n'
        f'const size_t guest_module_count = {len(modules)};\n'
        f'const uint32_t guest_base = 0x{p.base:x}u, guest_entry = 0x{p.entry:x}u;\n'
        f'const uint32_t guest_tls[4] = {{{", ".join(f"0x{v:x}u" for v in tls)}}}; /* data, its size, zeros after it, index */\n'
        '/* the exe callbacks, then the converted function that forwards thread events to the runtime */\n'
        f'const uint32_t guest_tls_callbacks[] = {{{", ".join(f"0x{v:x}u" for v in p.callbacks + [THREAD_NOTIFY_ADDRESS])}, 0}};\n' + page.code())
    if p.was_packed:
        written[UNPACKED] = p.data
    newer_to_c.include(written)
    write_files(a.out, written)
    count = sum(len(b) for owner in [p, *modules] for b in owner.functions.values())
    proxies = [os.path.basename(m.path) for m in modules if is_bridged_library(m.library)]
    print(f'{len(all_names)} functions ({p.guessed} found only through pointers), {count} instructions, '
          f'{len(p.tables)} jump tables, {len(guest_imports)} Windows calls, {len(set(problems))} instructions not translated'
          + (f', {len(modules)} DLLs: ' + ', '.join(os.path.basename(m.path) for m in modules) if modules else '')
          + (f' (converted in place of the bridge: {", ".join(proxies)})' if proxies else '') + not_there(guest_imports, bridges)[0] + left.report() + page.report())
    with open(f'{a.out}.log', 'w') as f:
        f.writelines([*(f'0x{at:x} {what}\n' for at, what in sorted(set(problems))), *not_there(guest_imports, bridges)[1]])


if __name__ == '__main__':
    main()
