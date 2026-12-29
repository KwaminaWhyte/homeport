"""Reads a 64-bit Windows program and finds its code. Every address here is a distance from the start of the image (an rva):
the image may load anywhere, and the converted code adds the place.

Most functions are listed in `.pdata`. Those that keep no stack are not: they are found by following calls and pointers, as
in a 32-bit program."""
import bisect, multiprocessing, operator, os, re, struct, sys
import capstone, pefile
from capstone import x86_const as x
from convert import PACKED_SECTIONS, Program, check_imports, import_name, library_name, module_library
from x64_to_c import CC, LOOPS, Unsupported, emit, read
from unwind64 import code_places, thrown_places, unwind_parts

QUIET = {'mov', 'movabs', 'movzx', 'movsx', 'movsxd', 'cmp', 'test', 'lea', 'and', 'or', 'xor', 'add', 'sub', 'inc', 'dec', 'nop', 'pause'}
# What compilers never write. An address that leads to one of these is no function.
NOT_CODE = {'hlt', 'in', 'out', 'insb', 'insd', 'outsb', 'outsd', 'cli', 'sti', 'iretd', 'iretq', 'retf', 'lgdt', 'lidt', 'sgdt', 'sidt', 'wrmsr', 'rdmsr', 'sysret', 'sysretq', 'fnsetpm'}
THREADS = {'CreateThread', '_beginthread', '_beginthreadex', 'timeSetEvent', 'CreateThreadpoolWork', 'CreateThreadpoolTimer', 'QueueUserWorkItem', 'CreateTimerQueueTimer'}
SETJMP = {'_setjmp', '_setjmpex', '__intrinsic_setjmp', '__intrinsic_setjmpex', 'setjmp'}
DIVIDES = re.compile(r'I?DIV\d')

MACHINE = 0x8664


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


class Ins64:
    """What the converter keeps of one instruction."""
    __slots__ = 'at after kind text jumps call slot mentions problem dubious quiet switch'.split()


ROW = operator.attrgetter(*Ins64.__slots__)
WORKERS = min(os.cpu_count() or 1, 8)


def shared(work, items):
    """work(item) for each item, in their order, by several processes. Each starts as a copy of this one, so work may use whatever is
    in memory by now, and only what it returns has to travel."""
    if WORKERS < 2 or len(items) < 2:
        yield from map(work, items)
        return
    global task
    task = work  # the copies find it here
    with multiprocessing.get_context('fork').Pool(min(WORKERS, len(items))) as pool:
        yield from pool.imap(run_task, items)


def run_task(item): return task(item)


class Program64(Program):
    def __init__(self, path):
        self.path, self.folder, self.library = path, os.path.dirname(os.path.abspath(path)), module_library(path)
        with open(path, 'rb') as f:
            data = f.read()
        if machine_of(path) != MACHINE:
            sys.exit(f'{path}: not a 64-bit x86 program')
        pe = self.pe = pefile.PE(data=data, fast_load=True)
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
        self.base, self.entry, self.size = o.ImageBase, o.AddressOfEntryPoint, o.SizeOfImage
        self.module = bool(pe.FILE_HEADER.Characteristics & 0x2000)
        self.image = bytes(pe.get_memory_mapped_image().ljust(o.SizeOfImage, b'\0'))
        self.code = [(s.VirtualAddress, s.VirtualAddress + max(s.Misc_VirtualSize, s.SizeOfRawData)) for s in pe.sections if s.Characteristics & 0x20000000]
        # A 64-bit slot in the image holds a full address: the reader takes the image's own base off where it can.
        def slots(entries):
            return {i.address - self.base: (library_name(d.dll), import_name(d.dll, i)) for d in entries for i in d.imports}
        self.imports = slots(getattr(pe, 'DIRECTORY_ENTRY_IMPORT', []))
        check_imports(path, self.imports.values(), data)
        self.imports.update(slots(getattr(pe, 'DIRECTORY_ENTRY_DELAY_IMPORT', [])))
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
        return self.known[a]

    def translate_part(self, ranges):
        """The instructions of some .pdata ranges, one after the other. Behind a table among them they are wrong, and nobody asks for those."""
        rows, texts = [], {}
        for begin, end in ranges:
            for raw in self.md.disasm(self.image[begin:end], begin):
                ins = self.translate(raw)
                ins.text = texts.setdefault(ins.text, ins.text)  # what is the same object travels once
                rows.append(ROW(ins))
        return rows

    def translate_all(self):
        """A large program's listed code, by several processes. It only fills `known`: what at() finds there is what it would have made."""
        size = sum(end - begin for begin, end, _ in self.ranges)
        if size < 0x100000: return
        parts, room, filled = [[]], size // (WORKERS * 4), 0
        for begin, end, _ in self.ranges:
            if filled > room: parts, filled = [*parts, []], 0
            parts[-1].append((begin, end))
            filled += end - begin
        for rows in shared(self.translate_part, parts):
            for row in rows:
                ins = Ins64()
                (ins.at, ins.after, ins.kind, ins.text, ins.jumps, ins.call, ins.slot, ins.mentions, ins.problem, ins.dubious, ins.quiet, ins.switch) = row
                self.known.setdefault(ins.at, ins)

    def relocated_in(self, raw):
        """For the translator: the rva that a full address inside the instruction stands for."""
        if not any(b in self.relocated for b in range(raw.address + 1, raw.address + raw.size - 7)):
            return None
        return lambda offset: self.pointer(raw.address + offset) if raw.address + offset in self.relocated else None

    def translate(self, raw):
        r = Ins64()
        m, ops, a = raw.mnemonic, raw.operands, raw.address
        r.at, r.after, r.kind, r.text, r.jumps, r.call, r.slot, r.problem, r.switch = a, a + raw.size, 'plain', '', (), None, None, None, False
        r.dubious = m in NOT_CODE
        direct = ops[0].imm if ops and ops[0].type == x.X86_OP_IMM else None
        bare = m.split(' ')[-1]  # without `notrack`, `bnd` and the like
        try:
            if bare in ('jmp', 'call'):
                r.kind = bare
                if direct is not None:
                    r.jumps, r.call = ((direct,), None) if bare == 'jmp' else ((), direct)
                else:
                    r.text = read(raw, ops[0])
                    slot = raw.address + raw.size + ops[0].mem.disp if ops[0].type == x.X86_OP_MEM and ops[0].mem.base == x.X86_REG_RIP else None
                    if slot in self.imports:
                        r.slot = slot
                    r.switch = bare == 'jmp' and slot is None
            elif m in LOOPS or m[0] == 'j':
                if m.startswith('loop') and 0x67 in raw.prefix: raise Unsupported(m)
                r.kind, r.text, r.jumps = 'branch', LOOPS.get(m) or CC[m[1:]], (direct,)
            elif bare == 'ret':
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
        r.quiet = r.kind == 'branch' or m in QUIET and (m in ('cmp', 'test') or not ops or ops[0].type == x.X86_OP_REG)
        return r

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

    # -- Jump tables --------------------------------------------------------------

    def in_function(self, a, jump):
        """Whether a jump table's entry may belong to the function that holds the jump."""
        if not self.is_code(a):
            return False
        ours = self.owner(jump)
        return self.owner(a) == ours if ours is not None else self.range_at(a) is None and abs(a - jump) < 0x100000

    def entries(self, jump, table, anchor, count, wide):
        """The targets in a table: distances of 32 bits from the anchor, or full addresses."""
        out, size, holes = [], 8 if wide else 4, 0
        for i in range(min(count or 4096, 4096)):
            at = table + i * size
            if not count and i and at in self.tables:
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
        back = [i for i in (self.raw(a) for a in reversed(before)) if i]
        name = lambda reg: self.md.reg_name(reg)
        full = {}
        def whole(reg):  # rax for eax, r8 for r8d
            n = name(reg) or ''
            if n not in full:
                full[n] = re.sub(r'^(r\d+)[dwb]$', r'\1', 'r' + n[1:] if n.startswith('e') else n)
            return full[n]
        def places(reg, i):
            """Where in the image a register can point to: the nearest load above, or any in the function."""
            for ins in back[i:]:
                if ins.mnemonic == 'lea' and ins.operands[1].mem.base == x.X86_REG_RIP and whole(ins.operands[0].reg) == reg:
                    return [ins.address + ins.size + ins.operands[1].mem.disp]
            far = []
            for a in reversed(order):
                known = body[a]
                if known and known.text and self.image[a] & 0xf0 == 0x40 and self.image[a + 1] == 0x8d and self.image[a + 2] & 0xc7 == 5:
                    far.append(a + 7 + self.int32(a + 3))
            return list(dict.fromkeys([*far, 0]))
        def limit(reg, i):
            """How many numbers the comparison above lets through, or None."""
            for ins in back[i:i + 24]:
                ops = ins.operands
                if ins.mnemonic == 'cmp' and ops[0].type == x.X86_OP_REG and ops[1].type == x.X86_OP_IMM and 0 < ops[1].imm < 4096:
                    if whole(ops[0].reg) == reg:
                        after = [self.raw(ins.address + ins.size)]
                        if after[0] and after[0].mnemonic in ('ja', 'jbe'): return ops[1].imm + 1
                        if after[0] and after[0].mnemonic in ('jae', 'jb'): return ops[1].imm
                elif ins.mnemonic in ('mov', 'movsxd', 'movzx') and ops[0].type == x.X86_OP_REG and whole(ops[0].reg) == reg and ops[1].type == x.X86_OP_REG:
                    reg = whole(ops[1].reg)
                elif ops and ops[0].type == x.X86_OP_REG and whole(ops[0].reg) == reg and ins.mnemonic not in ('cmp', 'test'):
                    return None  # it was made here, and nothing after that compares it
            return None
        def through_bytes(reg, i, mem):
            """The highest number in the table of bytes that the index came from, or the limit of the index itself."""
            for j, ins in enumerate(back[i:i + 12]):
                ops = ins.operands
                if not ops or ops[0].type != x.X86_OP_REG or whole(ops[0].reg) != reg: continue
                if ins.mnemonic == 'movzx' and ops[1].type == x.X86_OP_MEM and ops[1].size in (1, 2) and ops[1].mem.index:
                    m = ops[1].mem
                    count = limit(whole(m.index), i + j + 1) or limit(whole(m.base), i + j + 1)
                    for base in places(whole(m.base), i + j + 1):
                        at = base + m.disp
                        if count and 0 < at < self.size - count * ops[1].size:
                            numbers = self.image[at:at + count] if ops[1].size == 1 else struct.unpack_from(f'<{count}H', self.image, at)
                            return max(numbers) + 1
                    return None
                if ins.mnemonic not in ('mov', 'movsxd', 'cdqe'): break
                if ins.mnemonic != 'cdqe' and ops[1].type == x.X86_OP_REG: reg = whole(ops[1].reg)
            return limit(reg, i)
        raw = self.raw(jump)
        op = raw.operands[0]
        found = []  # (table, anchor, count, wide)
        if op.type == x.X86_OP_MEM:
            m = op.mem
            if m.index and m.scale == 8:
                count = through_bytes(whole(m.index), 0, m)
                found = [(base + m.disp, 0, count, True) for base in (places(whole(m.base), 0) if m.base else [-self.base])]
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
                        found.append((base + m.disp, base if m.disp or whole(m.base) in others else 0, count, wide))
                        if m.disp and base: found.append((base + m.disp, base + m.disp, count, wide))
                    break
                elif ins.mnemonic in ('mov', 'movsxd') and ops[1].type == x.X86_OP_REG:
                    wanted = wanted - {whole(ops[0].reg)} | {whole(ops[1].reg)}
        best = ()
        for table, anchor, count, wide in found:
            if not 0 < table < self.size: continue
            out = self.entries(jump, table, anchor, count, wide)
            if len(out) > len(best):
                best, place = out, table
            if count and len(out) == count: break
        if best:
            self.tables[place] = jump
        return tuple(dict.fromkeys(best))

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
        """Whether a call goes to setjmp, whose second return comes from longjmp."""
        slot = ins.slot
        if ins.call is not None and self.is_code(ins.call):
            slot = target.slot if (target := self.at(ins.call)) and target.kind == 'jmp' else None
        return slot is not None and self.imports[slot][1] in SETJMP

    def find(self, extra):
        self.translate_all()
        entry = [self.entry] if self.entry else []
        self.starts = {*entry, *self.callbacks, *extra, *self.listed}
        self.landings = set()  # places inside functions where exceptions and longjmp come back
        for begin, info in self.parts.items():
            places, landings = code_places(self, begin, info)
            self.starts |= places | landings
            self.landings |= landings
        self.pointed = {*entry, *self.callbacks, *extra, *self.landings}
        pending, reached = set(self.starts), set()
        mentioned = set(self.data_pointers())
        while pending:
            while pending:
                body = self.walk(pending.pop())
                fresh = body.keys() - reached
                reached |= fresh
                for a in fresh:
                    if ins := body[a]:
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
        self.functions = {a: self.walk(a) for a in sorted(self.starts)}
