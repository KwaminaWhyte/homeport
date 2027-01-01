"""Reads a 64-bit Windows program and finds its code. Every address here is a distance from the start of the image (an rva):
the image may load anywhere, and the converted code adds the place.

Most functions are listed in `.pdata`. Those that keep no stack are not: they are found by following calls and pointers, as
in a 32-bit program."""
import bisect, functools, gc, marshal, multiprocessing, operator, os, re, struct, sys
import capstone, pefile, setjmp
from capstone import x86_const as x
from limits import OFTEN, THREADS, look
from convert import MOST_NAMES, PACKED_SECTIONS, Program, check_imports, import_name, library_name, module_library, plain_name, read_file
from own_libraries import machine_of
from packed import PACKED, is_packed, mapped
from x64_to_c import CC, LOOPS, Unsupported, emit, read
from unwind64 import code_places, thrown_places, unwind_parts

REGISTERS = ('rax', 'rcx', 'rdx', 'rbx', 'rsp', 'rbp', 'rsi', 'rdi', *(f'r{n}' for n in range(8, 16)))
QUIET = {'mov', 'movabs', 'movzx', 'movsx', 'movsxd', 'cmp', 'test', 'lea', 'and', 'or', 'xor', 'add', 'sub', 'inc', 'dec', 'nop', 'pause'}
# What compilers never write. An address that leads to one of these is no function.
NOT_CODE = {'hlt', 'in', 'out', 'insb', 'insd', 'outsb', 'outsd', 'cli', 'sti', 'iretd', 'iretq', 'retf', 'lgdt', 'lidt', 'sgdt', 'sidt', 'wrmsr', 'rdmsr', 'sysret', 'sysretq', 'fnsetpm'}
SETJMP = {'_setjmp', '_setjmpex', '__intrinsic_setjmp', '__intrinsic_setjmpex', 'setjmp'}
DIRECT = {0xe8, 0xe9, 0xeb, *range(0x70, 0x80), *range(0xe0, 0xe4)}  # jumps and calls by a distance; and 0f 80 to 0f 8f
DIVIDES = re.compile(r'I?DIV\d')

MACHINE = 0x8664
PARTS = {**{r + 'l': f'r{r}x' for r in 'abcd'}, **{r + 'l': 'r' + r for r in ('si', 'di', 'sp', 'bp')}, **{r: 'r' + r for r in ('ax', 'bx', 'cx', 'dx', 'si', 'di', 'sp', 'bp')}}


class Plain64:
    """What the converter keeps of an instruction that only does its work, as three of four do. A large program has millions."""
    __slots__ = 'at after text quiet'.split()
    kind, jumps, call, slot, mentions, problem, dubious, switch = 'plain', (), None, None, (), None, False, False

    def __init__(self, *row): self.at, self.after, self.text, self.quiet = row


class Ins64(Plain64):
    """And of any other."""
    __slots__ = 'kind jumps call slot mentions problem dubious switch'.split()

    def __init__(self, *row):
        if row: self.at, self.after, self.text, self.quiet, self.kind, self.jumps, self.call, self.slot, self.mentions, self.problem, self.dubious, self.switch = row


ALL = operator.attrgetter(*Plain64.__slots__, *Ins64.__slots__)
PLAIN = ('plain', (), None, None, (), None, False, False)


def row_of(ins):
    """An instruction as a tuple, which travels faster between processes. That of a plain one is short."""
    row = ALL(ins)
    return row[:4] if row[4:] == PLAIN else row


def made(row): return Plain64(*row) if len(row) == 4 else Ins64(*row)


def workers():
    """Leaves two processors to the player. HOMEPORT_JOBS sets a lower number, as for the compiler (app/build_code.py)."""
    most = max(1, min((os.cpu_count() or 2) - 2, 8))
    wanted = os.environ.get('HOMEPORT_JOBS', '')
    return max(1, min(most, int(wanted))) if wanted.isdigit() else most


def shared(work, items, each=0):
    """work(item) for each item, in their order, by several processes. Each starts as a copy of this one, so work may use whatever is
    in memory by now, and only what it returns has to travel. It shares the memory of this one until it looks at an object, which counts
    that, and has a copy of its own from then on. With `each`, new ones take over when each has done that many."""
    many = min(workers(), len(items))
    if many < 2:
        yield from map(work, items)
        return
    global task
    task = work  # the copies find it here
    gc.freeze()  # what is there now stays as it is, so that the copies share its memory: they only look through what they make themselves
    size = many * each or len(items)
    for at in range(0, len(items), size):
        with multiprocessing.get_context('fork').Pool(many) as pool:
            yield from pool.imap(run_task, items[at:at + size])


def run_task(item):
    result = task(item)
    gc.collect()    # nobody else does it, see convert64.convert
    return result


class Program64(Program):
    def __init__(self, path):
        self.path, self.folder, self.library = path, os.path.dirname(os.path.abspath(path)), module_library(path)
        if machine_of(path) != MACHINE:
            sys.exit(f'{path}: not a 64-bit x86 program')
        self.data, self.was_packed = data, _ = read_file(path)
        pe = self.pe = pefile.PE(data=data, fast_load=True, max_symbol_exports=MOST_NAMES)
        pe.parse_data_directories([pefile.DIRECTORY_ENTRY[f'IMAGE_DIRECTORY_ENTRY_{n}'] for n in ('IMPORT', 'DELAY_IMPORT', 'BASERELOC', 'TLS', 'EXPORT')])
        for section in pe.sections:
            name = section.Name.rstrip(b'\0').decode('latin-1')
            for pattern, what in PACKED_SECTIONS:
                if re.fullmatch(pattern, name, re.I):
                    sys.exit(f'{path}: {what}: unpack or strip it before conversion')
        o = pe.OPTIONAL_HEADER
        directories = o.DATA_DIRECTORY
        if len(directories) > 14 and directories[14].VirtualAddress:
            sys.exit(f'{path}: .NET program: it needs a .NET runtime, not machine-code conversion')
        if is_packed(pe):
            sys.exit(f'{path}: {PACKED}')
        self.base, self.entry, self.size = o.ImageBase, o.AddressOfEntryPoint, o.SizeOfImage
        self.module = bool(pe.FILE_HEADER.Characteristics & 0x2000)
        self.image = bytes(mapped(pe))
        self.code = [(s.VirtualAddress, s.VirtualAddress + max(s.Misc_VirtualSize, s.SizeOfRawData)) for s in pe.sections if s.Characteristics & 0x20000000]
        # A 64-bit slot in the image holds a full address: the reader takes the image's own base off where it can.
        def slots(entries):
            return {i.address - self.base: (library_name(d.dll), import_name(d.dll, i)) for d in entries for i in d.imports}
        self.imports = slots(getattr(pe, 'DIRECTORY_ENTRY_IMPORT', []))
        check_imports(path, self.imports.values())
        at_start = set(self.imports)
        self.imports.update(slots(getattr(pe, 'DIRECTORY_ENTRY_DELAY_IMPORT', [])))
        self.delayed = self.imports.keys() - at_start
        self.export_rva, self.export_size = directories[0].VirtualAddress, directories[0].Size
        self.exports, self.export_names, self.export_ordinals, self.forwarders = {}, {}, {}, {}
        for symbol in pe.DIRECTORY_ENTRY_EXPORT.symbols if hasattr(pe, 'DIRECTORY_ENTRY_EXPORT') else ():
            name = symbol.name.decode('latin-1') if symbol.name else None
            self.exports[symbol.ordinal] = (name, symbol.address)
            if name is not None:
                self.export_names[name], self.export_ordinals[name] = symbol.address, symbol.ordinal
            if self.is_forwarder_rva(symbol.address):
                self.forwarders[symbol.ordinal] = self.read_text(symbol.address) or sys.exit(f'{path}: an export has a forwarder that is not text')
        self.relocated = {e.rva for b in getattr(pe, 'DIRECTORY_ENTRY_BASERELOC', []) for e in b.entries if e.type == 10}
        self.tls, self.callbacks = None, []
        if hasattr(pe, 'DIRECTORY_ENTRY_TLS'):
            t = pe.DIRECTORY_ENTRY_TLS.struct
            place = lambda v: v - self.base if v else 0
            self.tls = (place(t.StartAddressOfRawData), t.EndAddressOfRawData - t.StartAddressOfRawData, t.SizeOfZeroFill, place(t.AddressOfIndex))
            at = place(t.AddressOfCallBacks)
            while at and (f := self.pointer(at)):
                self.callbacks.append(f)
                at += 8
        self.read_pdata(directories[3].VirtualAddress, directories[3].Size)
        self.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
        self.md.detail = True
        self.sizes, self.patterns = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64), {}  # see translate_part
        self.known, self.switches, self.tables, self.starts = {}, {}, {}, set()
        self.threads = any(n in THREADS for _, n in self.imports.values())

    def read_pdata(self, at, size):
        """ranges: (start, end, function it belongs to). A part of a function that lies elsewhere names its parent."""
        rows, seen = [], {}
        for i in range(at, at + size - 11, 12):
            begin, end, unwind = struct.unpack_from('<III', self.image, i)
            if begin and begin < end <= self.size and self.is_code(begin):
                rows.append((begin, end, unwind))
                seen[begin] = unwind
        self.unwind, parents = seen, {}
        self.parts = {}
        for begin, end, unwind in rows:
            self.parts[begin] = info = unwind_parts(self.image, unwind)
            if info.parent is not None:
                parents[begin] = info.parent
        def owner(f):
            for _ in range(32):
                if f not in parents:
                    break
                f = parents[f]
            return f
        self.ranges = sorted((begin, end, owner(begin)) for begin, end, _ in rows)
        self.range_starts = [r[0] for r in self.ranges]
        self.listed = {begin for begin, _, _ in rows if begin not in parents}
        self.function_ranges = {}
        for begin, end, parent in self.ranges:
            self.function_ranges.setdefault(parent, []).append((begin, end))

    def range_at(self, a):
        """The .pdata entry that covers an address, or None."""
        i = bisect.bisect_right(self.range_starts, a) - 1
        return self.ranges[i] if i >= 0 and a < self.ranges[i][1] else None

    def owner(self, a):
        found = self.range_at(a)
        return found[2] if found else None

    def int32(self, a):
        return struct.unpack_from('<i', self.image, a)[0] if 0 <= a <= len(self.image) - 4 else None

    def qword(self, a):
        return struct.unpack_from('<Q', self.image, a)[0] if 0 <= a <= len(self.image) - 8 else None

    def pointer(self, a):
        """The place that a full address in the image leads to, or None."""
        value = (self.qword(a) or 0) - self.base
        return value if 0 < value < self.size else None

    def export_starts(self):
        return {rva for ordinal, (_, rva) in self.exports.items() if ordinal not in self.forwarders and self.is_code(rva)}

    # -- Instructions -------------------------------------------------------------

    def raw(self, a):
        return next(self.md.disasm(self.image[a:a + 16], a, 1), None)

    def at(self, a):
        if a not in self.known:
            raw = self.raw(a)
            self.known[a] = self.translate(raw) if raw else None
            if not len(self.known) % OFTEN: look(self.path, len(self.known), sum(s.SizeOfRawData for s in self.pe.sections))
        return self.known[a]

    def translate_part(self, ranges):
        """The instructions of some .pdata ranges, one after the other. Behind a table among them they are wrong, and nobody asks for those.

        Most instructions of a program stand in it many times, byte for byte, and to look at one costs forty times what a dictionary does."""
        rows, relocated = [], self.relocated
        for begin, end in ranges:
            for a, size, _, _ in self.sizes.disasm_lite(self.image[begin:end], begin):
                key = self.image[a:a + size]
                known = self.patterns.get(key)
                if known and (size < 9 or not any(b in relocated for b in range(a + 1, a + size - 7))):
                    after, (kind, text, jump, call, dubious, quiet, switch) = a + size, known
                    if kind == 'plain' and not dubious: rows.append((a, after, text, quiet))
                    else: rows.append((a, after, text, quiet, kind, () if jump is None else (after + jump,), None if call is None else after + call, None, (), None, dubious, switch))
                    continue
                ins = self.translate(next(self.md.disasm(key, a, 1)))
                if known is None: self.patterns[key] = self.pattern(ins, key)
                rows.append(row_of(ins))
        return rows

    @staticmethod
    def pattern(ins, key):
        """What the same bytes mean anywhere: jumps and calls as distances from the next instruction. False if more depends on the place."""
        if ins.problem or ins.mentions or ins.slot is not None or 'IMAGE' in ins.text or 'place' in ins.text or key[0] & 0xf8 == 0x48 and key[1] & 0xf8 == 0xb8: return False
        jump = call = None
        if ins.jumps or ins.call is not None:
            if not (key[0] in DIRECT or key[0] == 0x0f and key[1] & 0xf0 == 0x80): return False  # with a prefix it may count otherwise
            if ins.call is not None: call = ins.call - ins.after
            else: jump = ins.jumps[0] - ins.after
        return ins.kind, ins.text, jump, call, ins.dubious, ins.quiet, ins.switch

    def translate_all(self):
        """A large program's listed code, by several processes. It only fills `known`: what at() finds there is what it would have made."""
        size = sum(end - begin for begin, end, _ in self.ranges)
        if size < 0x100000: return
        parts, room, filled = [[]], size // 32, 0
        for begin, end, _ in self.ranges:
            if filled > room: parts, filled = [*parts, []], 0
            parts[-1].append((begin, end))
            filled += end - begin
        # As bytes until their turn comes: the others are quicker than this one, and as tuples what waits takes ten times as much.
        for rows in shared(lambda part: marshal.dumps(self.translate_part(part)), parts):
            last = None
            for at, after, text, *rest in marshal.loads(rows):
                if at == last: at = last    # one number and one text for all who have it
                last = after
                if at not in self.known: self.known[at] = made((at, after, sys.intern(text), *rest))
        self.patterns.clear()

    def relocated_in(self, raw):
        """For the translator: the rva that a full address inside the instruction stands for."""
        if not any(b in self.relocated for b in range(raw.address + 1, raw.address + raw.size - 7)):
            return None
        return lambda offset: self.pointer(raw.address + offset) if raw.address + offset in self.relocated else None

    def translate(self, raw):
        r = Ins64()
        m, ops, a = plain_name(raw), raw.operands, raw.address
        r.at, r.after, r.kind, r.text, r.jumps, r.call, r.slot, r.problem, r.switch = a, a + raw.size, 'plain', '', (), None, None, None, False
        r.dubious = m in NOT_CODE
        direct = ops[0].imm if ops and ops[0].type == x.X86_OP_IMM else None
        try:
            if m in ('jmp', 'call'):
                r.kind = m
                if direct is not None:
                    r.jumps, r.call = ((direct,), None) if m == 'jmp' else ((), direct)
                else:
                    r.text = read(raw, ops[0])
                    slot = raw.address + raw.size + ops[0].mem.disp if ops[0].type == x.X86_OP_MEM and ops[0].mem.base == x.X86_REG_RIP else None
                    if slot in self.imports:
                        r.slot = slot
                    r.switch = m == 'jmp' and slot is None
            elif m in LOOPS or m[0] == 'j':
                if m.startswith('loop') and 0x67 in raw.prefix: raise Unsupported(m)
                r.kind, r.text, r.jumps = 'branch', LOOPS.get(m) or CC[m[1:]], (direct,)
            elif m.split(' ')[-1] == 'ret':
                r.kind, r.text = 'end', f'RETURN({ops[0].imm if ops else 0});'
            else:
                r.text = emit(raw, self.relocated_in(raw))
                if DIVIDES.match(r.text): r.text = f'place=0x{a:x}u; {r.text}'  # it may fault
        except (Unsupported, KeyError):
            r.problem = f'{m} {raw.op_str}'
        if m in ('int3', 'ud2'):
            r.problem, r.kind, r.text, r.dubious = None, 'end', f'place=0x{a:x}u; FAULT({"0x80000003u" if m == "int3" else "0xc000001du"})', False
        elif m == 'int' and ops[0].imm == 0x29:
            r.problem, r.kind, r.text = None, 'end', 'SAVE; guest_end64((uint32_t)rcx); return;'
        elif r.problem or m == 'hlt':
            r.kind, r.text, r.problem = 'end', f'SAVE; unsupported64(IMAGE+0x{a:x}u,"{m} {raw.op_str}"); return;', r.problem or m
        r.mentions = self.mentions(raw) if r.kind == 'plain' else ()
        r.text = sys.intern(r.text)     # one text for all instructions that have it
        r.quiet = r.kind == 'branch' or m in QUIET and (m in ('cmp', 'test') or not ops or ops[0].type == x.X86_OP_REG)
        return made(row_of(r))

    def mentions(self, raw):
        """Places in the code that an instruction takes the address of. Of what a throw describes: the functions that copy and destroy it."""
        out = []
        if raw.mnemonic == 'lea' and raw.operands[1].mem.base == x.X86_REG_RIP:
            out.append(raw.address + raw.size + raw.operands[1].mem.disp)
        elif raw.mnemonic == 'movabs' and raw.operands[1].type == x.X86_OP_IMM:
            if not self.relocated or raw.address + raw.size - 8 in self.relocated:
                out.append((raw.operands[1].imm & 0xffffffffffffffff) - self.base)
        if out and not self.is_code(out[0]):
            return thrown_places(self, out[0])
        return tuple(out)

    @functools.cached_property
    def loaded(self):
        """Every place that some code loads the address of: lea of a 64-bit register, counted from the instruction."""
        found = set()
        for begin, end in self.code:
            for m in re.finditer(rb'(?s)[\x48-\x4f]\x8d(?=[\x05\x0d\x15\x1d\x25\x2d\x35\x3d](....))', self.image[begin:end]):
                found.add(begin + m.start() + 7 + int.from_bytes(m[1], 'little', signed=True))
        return found

    # -- Jump tables --------------------------------------------------------------

    def in_function(self, a, jump):
        """Whether a jump table's entry may belong to the function that holds the jump."""
        if not self.is_code(a):
            return False
        ours = self.owner(jump)
        return self.owner(a) == ours if ours is not None else self.range_at(a) is None and abs(a - jump) < 0x100000

    def entries(self, jump, table, anchor, count, wide):
        """The targets in a table: distances of 32 bits from the anchor, or full addresses. One of unknown size ends where
        another thing begins that the program takes the address of."""
        out, size, holes = [], 8 if wide else 4, 0
        for i in range(min(count or 4096, 4096)):
            at = table + i * size
            if not count and i and (at in self.tables or at in self.loaded):
                break
            if wide:
                value = self.pointer(at) if not self.relocated or at in self.relocated else None
            else:
                value = self.int32(at)
                if value == 0 == anchor and holes < 256:  # a number that the program never has, as Microsoft's compiler marks it
                    holes += 1
                    continue
                value = None if value is None else anchor + value
            if value is None or not self.in_function(value, jump):
                if count and out:
                    continue  # a place that the compiler knew to be out of reach
                break
            holes = 0
            out.append(value)
        return out

    def jump_table(self, jump, body):
        """The places that a jump through a register or a table in memory can go to within its function; () when it is no such table.

        Compilers write: compare the number with the last one, load a distance from a table, add where it counts from, jump.
        The number may go through a table of bytes first. What a register holds may have been loaded far above."""
        order = sorted(body)
        before = order[max(0, bisect.bisect_left(order, jump) - 48):bisect.bisect_left(order, jump)]
        back = []
        follow = {body[a].after for a in before if body[a]}
        for ins in filter(None, map(self.raw, reversed(before))):  # without what a wrong place in another table left between them
            after, last = ins.address + ins.size, back[-1] if back else None
            if last and after == last.address + last.size:  # two that end together: the one that something leads to
                if ins.address in follow or last.address not in follow: back[-1] = ins
            elif after <= (last.address if last else jump): back.append(ins)
        far = {}  # {where a load is: (its register, the place)}
        for a in reversed(order):
            known = body[a]
            if known and known.text and self.image[a] & 0xf0 == 0x40 and self.image[a + 1] == 0x8d and self.image[a + 2] & 0xc7 == 5:
                far[a] = REGISTERS[(self.image[a] & 4) << 1 | self.image[a + 2] >> 3 & 7], a + 7 + self.int32(a + 3)
        name = lambda reg: self.md.reg_name(reg)
        landed = {a for i in body.values() if i for a in i.jumps}
        full, sure = {}, set()  # sure: places that the register itself was loaded with, each on some way to the jump
        def whole(reg):  # rax for eax, r8 for r8d
            n = name(reg) or ''
            if n not in full:
                full[n] = re.sub(r'^(r\d+)[dwb]$', r'\1', 'r' + n[1:] if n.startswith('e') else PARTS.get(n, n))
            return full[n]
        def places(reg, i):
            """Where in the image a register can point to: the nearest load above, or any in the function."""
            for ins in back[i:]:
                if ins.mnemonic == 'lea' and ins.operands[1].mem.base == x.X86_REG_RIP and whole(ins.operands[0].reg) == reg:
                    return [ins.address + ins.size + ins.operands[1].mem.disp]
            same = {a for a, (into, _) in far.items() if into == reg}
            if len(same) > 1: same = self.reaching(jump, body, same) or same
            if same:
                sure.update(far[a][1] for a in same)
                return list(dict.fromkeys(far[a][1] for a in same))
            return list(dict.fromkeys([*(place for _, place in far.values()), 0]))
        def limit(reg, i):
            """How many numbers the comparison above lets through, or None. The number can have been compared in another register
            or in memory, or before something was added to it. It only tells the size of the table when there is no other way in:
            the jump after it goes elsewhere, and none leads to between the two. Without a size the table is read on until it makes
            no sense, which finds too many places and never too few."""
            compared, added = {}, 0  # what was compared, below where we are: the highest number that is let through
            place = lambda op: whole(op.reg) if op.type == x.X86_OP_REG else (op.mem.segment, op.mem.base, op.mem.index, op.mem.scale, op.mem.disp)
            for ins in back[i:i + 32]:
                ops = ins.operands
                if plain_name(ins) in ('jmp', 'ret', 'int3') or ins.address + ins.size in landed: return None
                if not ops or ops[0].type == x.X86_OP_IMM: continue
                to = place(ops[0])
                if ins.mnemonic == 'cmp':
                    after = self.raw(ins.address + ins.size)
                    if after and plain_name(after) in ('je', 'jne'): after = self.raw(after.address + after.size)
                    if after and ops[1].type == x.X86_OP_IMM:
                        then = plain_name(after)
                        n = ops[1].imm  # a negative one is told by its sign, but a byte's or a word's may be meant without it
                        if ops[0].size < 4 and not added: n &= (1 << ops[0].size * 8) - 1
                        high = n if then == 'ja' else n - 1 if then == 'jae' else -1 if then == 'jb' and n < 0 else None
                        if high is not None: compared.setdefault(to, high)
                elif ins.mnemonic == 'test' or plain_name(ins)[0] == 'j': continue
                elif to == reg:
                    if reg in compared: break
                    if ins.mnemonic in ('mov', 'movsxd', 'movzx') and ops[1].type in (x.X86_OP_REG, x.X86_OP_MEM): reg = place(ops[1])
                    elif ins.mnemonic == 'lea' and ops[1].mem.base and not ops[1].mem.index: reg, added = whole(ops[1].mem.base), added + ops[1].mem.disp
                    elif ins.mnemonic in ('add', 'sub') and ops[1].type == x.X86_OP_IMM: added += ops[1].imm if ins.mnemonic == 'add' else -ops[1].imm
                    elif ins.mnemonic not in ('cdqe', 'cwde'): return None  # it was made here, and nothing after that compares it
                elif to in compared:  # a copy of our number, made before that was compared
                    if ins.mnemonic in ('mov', 'movsxd', 'movzx') and place(ops[1]) == reg: compared[reg] = compared[to]
                    else: del compared[to]
                if reg in compared: break
            count = compared.get(reg, -1) + added + 1
            return count if 0 < count <= 4096 else None
        def through_bytes(reg, i, mem):
            """The highest number in the table of bytes that the index came from, or the limit of the index itself."""
            given = reg
            for j, ins in enumerate(back[i:i + 12]):
                ops = ins.operands
                if not ops or ops[0].type != x.X86_OP_REG or whole(ops[0].reg) != reg: continue
                if ins.mnemonic == 'movzx' and ops[1].type == x.X86_OP_MEM and ops[1].size in (1, 2) and ops[1].mem.index:
                    m = ops[1].mem
                    number, start = m.index, m.base  # an instruction can name the two in either order
                    count = limit(whole(number), i + j + 1)
                    if not count and m.scale == 1: number, start, count = start, number, limit(whole(start), i + j + 1)
                    for base in places(whole(start), i + j + 1):
                        at = base + m.disp
                        if count and 0 < at < self.size - count * ops[1].size:
                            numbers = self.image[at:at + count] if ops[1].size == 1 else struct.unpack_from(f'<{count}H', self.image, at)
                            return max(numbers) + 1
                    return None
                if ins.mnemonic not in ('mov', 'movsxd', 'cdqe'): break
                if ins.mnemonic != 'cdqe' and ops[1].type == x.X86_OP_REG: reg = whole(ops[1].reg)
            return limit(given, i)
        raw = self.raw(jump)
        op = raw.operands[0]
        found = []  # (base, table, anchor, count, wide)
        if op.type == x.X86_OP_MEM:
            m = op.mem
            if m.index and m.scale == 8:
                count = through_bytes(whole(m.index), 0, m)
                found = [(base, base + m.disp, 0, count, True) for base in (places(whole(m.base), 0) if m.base else [-self.base])]
        else:
            wanted = {whole(op.reg)}
            for i, ins in enumerate(back[:32]):
                ops = ins.operands
                if not ops or ops[0].type != x.X86_OP_REG or whole(ops[0].reg) not in wanted: continue
                if ins.mnemonic == 'add' and ops[1].type == x.X86_OP_REG:
                    wanted |= {whole(ops[1].reg)}
                elif ins.mnemonic == 'lea' and ops[1].mem.index and ops[1].mem.scale == 1 and not ops[1].mem.disp:
                    wanted = {whole(ops[1].mem.base), whole(ops[1].mem.index)}
                elif ins.mnemonic in ('mov', 'movsxd') and ops[1].type == x.X86_OP_MEM and ops[1].mem.index and ops[1].mem.scale in (4, 8):
                    m, wide = ops[1].mem, ops[1].mem.scale == 8
                    if wide != (ops[1].size == 8): break
                    count = through_bytes(whole(m.index), i + 1, m)
                    others = wanted - {whole(ops[0].reg)}
                    for base in places(whole(m.base), i + 1) if m.base else [-self.base]:
                        found.append((base, base + m.disp, base if m.disp or whole(m.base) in others else 0, count, wide))
                        if m.disp and base: found.append((base, base + m.disp, base + m.disp, count, wide))
                    break
                elif ins.mnemonic in ('mov', 'movsxd') and ops[1].type == x.X86_OP_REG:
                    wanted = wanted - {whole(ops[0].reg)} | {whole(ops[1].reg)}
        best, several = {}, {}  # {base: (its targets, table)}
        for base, table, anchor, count, wide in found:
            if not 0 < table < self.size: continue
            out = self.entries(jump, table, anchor, count, wide)
            into = several if base in sure else best
            before = into.get(base if base in sure else None, ((), 0))
            if len(out) > len(before[0]): into[base if base in sure else None] = out, table
            if count and len(out) == count and base not in sure: break
        out = []
        for targets, table in (several or best).values():
            self.tables[table] = jump
            out += targets
        return tuple(dict.fromkeys(out))

    def reaching(self, jump, body, loads):
        """Which of these instructions are the last of them on some way to the jump."""
        before = {}
        for a, ins in body.items():
            if not ins: continue
            for to in (*self.jumps(ins), *(() if ins.kind in ('jmp', 'end') else (ins.after,))):
                before.setdefault(to, []).append(a)
        seen, todo, found = set(), [jump], set()
        while todo:
            for a in before.get(todo.pop(), ()):
                if a in loads: found.add(a)
                elif a not in seen:
                    seen.add(a)
                    todo.append(a)
        return found

    # -- Functions ----------------------------------------------------------------

    def jumps(self, ins):
        return self.switches.get(ins.at, ()) if ins.switch else ins.jumps

    def walk(self, start):
        """Every instruction reachable from start without entering another function."""
        body, todo, later = {}, [start], []
        while todo or later:
            if not todo:  # a jump table can be told once everything before it is known
                ins = later.pop()
                if ins.at not in self.switches:
                    self.switches[ins.at] = self.jump_table(ins.at, body)
                todo += self.switches[ins.at]
                continue
            a = todo.pop()
            while a not in body and self.is_code(a) and (a == start or a not in self.starts):
                body[a] = ins = self.at(a)
                if not ins:
                    break
                if ins.switch: later.append(ins)
                else: todo += ins.jumps
                if ins.kind in ('jmp', 'end'):
                    break
                a = ins.after
        return body

    def data_pointers(self):
        if self.relocated:
            code = [r for r in self.relocated]
        else:
            code = [a for s in self.pe.sections if not s.Characteristics & 0x20000000 and not s.Name.startswith(b'.rsrc')
                    for a in range(s.VirtualAddress, s.VirtualAddress + min(s.SizeOfRawData, s.Misc_VirtualSize) - 7, 8)]
        for a in code:
            if (v := self.pointer(a)) and self.is_code(v):
                yield v

    def plausible(self, a):
        for _ in range(400):
            ins = self.at(a) if self.is_code(a) else None
            if not ins or ins.dubious or ins.problem:
                return False
            if ins.kind in ('jmp', 'end'):
                return True
            a = ins.after
        return True

    def is_setjmp(self, ins):
        """Whether a call goes to setjmp, whose second return comes from longjmp: the C library's, or the program's own, as Unity's."""
        slot = ins.slot
        if ins.call is not None and self.is_code(ins.call):
            if ins.call not in self.setjmps:
                self.setjmps[ins.call] = setjmp.is_setjmp(self.md.disasm(self.image[ins.call:ins.call + 256], ins.call, setjmp.MOST), wide=True)
            if self.setjmps[ins.call]: return True
            slot = target.slot if (target := self.at(ins.call)) and target.kind == 'jmp' else None
        return slot is not None and self.imports[slot][1] in SETJMP

    def find(self, extra):
        self.translate_all()
        entry = [self.entry] if self.entry else []
        self.starts = {*entry, *self.callbacks, *extra, *self.listed}
        self.setjmps = {}  # by the place of a function: whether it is a setjmp
        self.landings = set()  # places inside functions where exceptions and longjmp come back
        for begin, info in self.parts.items():
            places, landings = code_places(self, begin, info)
            self.starts |= places | landings
            self.landings |= landings
        self.pointed = {*entry, *self.callbacks, *extra, *self.landings}
        pending, reached, bodies = set(self.starts), bytearray(self.size), {}
        mentioned = set(self.data_pointers())
        while pending:
            while pending:
                start = pending.pop()
                body = bodies[start] = self.walk(start)
                for a, ins in body.items():
                    if reached[a]: continue
                    reached[a] = 1
                    if ins:
                        mentioned.update(ins.mentions)
                        if ins.kind == 'call' and self.is_setjmp(ins):
                            mentioned.add(ins.after)
                            self.landings.add(ins.after)
                        if ins.call is not None and self.is_code(ins.call) and ins.call not in self.starts:
                            self.starts.add(ins.call)
                            pending.add(ins.call)
            self.pointed |= mentioned
            for v in mentioned - self.starts:
                if v in self.landings or v not in self.tables and self.plausible(v):
                    self.starts.add(v)
                    pending.add(v)
            mentioned = set()
        self.guessed = len(self.starts - self.listed)
        # Another function that was found in the middle of one since then ends it there.
        self.functions = {a: self.walk(a) if len(self.starts & bodies[a].keys()) > 1 else bodies[a] for a in sorted(self.starts)}
        self.known.clear()  # the functions hold what they need of it
