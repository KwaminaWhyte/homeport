#!/usr/bin/env python3
"""fuzz.py [--seed N] [--trials N] [--only mnemonic,...] [--keep folder] [program.exe ...]: does x64_to_c.py's C do what the
instruction does?

The 64-bit twin of tests/windows/fuzz.py, which says how it works and what is not compared. Here also not compared:
  - places reached through fs or gs, and memory with addresses of 32 bits or without any register: a Mac program has none there;
  - what is left after shld and shrd of 16 bits by more than 16: Intel leaves it undefined.
  - the upper half of rax after a cmpxchg of 32 bits that found its value: Rosetta clears it, Intel's manual leaves rax alone;
  - movsxd without REX.W, which nobody writes: Rosetta copies the sign into all 64 bits.
  - vpsllvq and vpsrlvq by 2 ** 32 or more: Rosetta looks at half of the count only, so they get none of those;
  - vcvtps2ph with bits 3 to 7 set, which the processor ignores: Rosetta then mixes up rounding down and up;
  - the VEX forms of AES and pclmulqdq, movbe, adcx and adox: Rosetta does not have them.
A flag that flags.py says an instruction always sets, and never reads, starts out wrong in the C: that checks flags.py too.
--missing lists the instructions that the converter does not know."""
import argparse, collections, importlib.util, itertools, math, os, random, re, shutil, struct, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.dont_write_bytecode = True
spec = importlib.util.spec_from_file_location('fuzz32', os.path.join(ROOT, 'tests', 'windows', 'fuzz.py'))
fuzz32 = sys.modules['fuzz32'] = importlib.util.module_from_spec(spec)
spec.loader.exec_module(fuzz32)  # it also finds convert/
import capstone, flags, pefile
from capstone import x86_const as x
from fuzz32 import ARENA_SIZE, CF, DF, EMPTY, FLAGS, OF, PF, SF, SHIFTS, SKIPPED, SLOT, ZF, lanes, real, word
from x64_to_c import CC, LOOPS, MACROS64, PLACES, R64, Unsupported, emit, register_lines

CODE, FIRST, ARENA = 0x200010000000, 0x1000, 0x200020001000  # as in fuzz_harness.c. FIRST counts from CODE
MARK = ARENA + 0xf00  # a taken branch jumps over the instruction that writes here
MASK = (1 << 64) - 1
INPUT = struct.Struct('<8I16Q32Q32Q8QQ64s')
OUTPUT = struct.Struct('<4I16Q32Q32Q8Q')
STRINGS = re.compile(r'(?:rep\w* )?(movs|stos|lods|scas|cmps)[bwdq]$')
UNDEFINED = {**fuzz32.UNDEFINED, **dict.fromkeys(('vptest', 'vtestps', 'vtestpd'), OF | SF | PF), 'lzcnt': OF | SF | PF, 'andn': PF, 'bextr': SF | PF, 'blsi': PF, 'blsr': PF, 'blsmsk': PF, 'bzhi': PF}
LEFT_OUT = re.compile(r'rdtscp?|cpuid|xgetbv|int\w*|ud\d?|hlt|call|ljmp|lcall|jmp|.*ret|iretq?|fn?save|frstor|fldenv|fn?stenv|ldmxcsr|sysenter|syscall|rdpmc|fxsave\w*|fxrstor\w*|xsave\w*|xrstor\w*|rdrand|rdseed')
MAKES_FLOATS = re.compile(r'v?(' + fuzz32.MAKES_FLOATS.pattern + r'|(dp|round|f\w+)[ps][sd])')


POOL = []  # numbers for the registers that an instruction does not name


def word64(r):
    return r.choice((lambda: r.getrandbits(64), lambda: word(r), lambda: (word(r) ^ 1 << 31) - (1 << 31) & MASK, lambda: r.choice(
        (1 << 63, (1 << 63) - 1, 1 << 32, (1 << 32) - 1, MASK, 0x8080808080808080))))()


class Test(fuzz32.Test):
    """One instruction. code is what the processor gets; a place in it that holds an address is filled in later."""

    def __init__(self, ins, code):
        opcode = code.lstrip(b'\x26\x2e\x36\x3e\x64\x65\x66\xf0\xf2\xf3')
        rex = opcode[0] >> 4 == 4
        super().__init__(ins, code)
        self.opcode = opcode[rex]
        self.vex = opcode[0] in (0xc4, 0xc5)
        self.x87 = not self.vex and 0xd8 <= self.opcode <= 0xdf
        self.wide = self.vex or any(n.startswith('xmm') for n in self.names)  # SSE leaves the upper halves alone
        self.string = STRINGS.match(self.m) and 'mm' not in ins.op_str
        self.places = [PLACES.get(n) for n in self.names]
        if self.memory: self.disp, self.index = self.memory.mem.disp, self.index.replace('riz', '')
        self.near_code = self.memory and self.base in ('rip', 'eip')
        self.fixed = self.memory and not self.base and not self.index  # movabs
        self.disp_offset = ins.disp_offset
        self.count_in_cl = self.m.split()[0] in SHIFTS + ('shld', 'shrd') and self.imm is None and len(self.ops) > 1

    def operand(self, r):
        if self.x87: return super().operand(r)
        if any(n.startswith(('xmm', 'ymm', 'mm')) for n in self.names) and not (self.m.startswith(('cvtsi2', 'vcvtsi2'))): return lanes(r, 16) + lanes(r, 16)
        return struct.pack('<QQ', word64(r), word64(r))

    def input(self, r, number):
        regs = [word64(r) for _ in range(16)]
        if not r.randrange(6): regs = [regs[0]] * 16
        near = lambda: ARENA + 0x800 + r.randrange(-0x180, 0x180)
        regs[4] = near() & ~7
        operand, at, m = self.operand(r), 0, self.m
        if self.string:
            regs[6], regs[7] = near(), near()
            regs[1] = r.randrange(12) if 'rep' in m else regs[1]
            at, operand = min(regs[6], regs[7]), bytes([r.choice((0, regs[0] & 255))]) * 64
        elif m == 'xlatb': regs[3] = near()
        elif m in ('leave', 'enter'): regs[5] = near()
        elif m in ('maskmovq', 'maskmovdqu', 'vmaskmovdqu'): regs[7] = near()
        elif m in ('popfq', 'popf'): at, operand = regs[4], struct.pack('<Q', r.getrandbits(32) & 0xcd5 | 0x202)
        elif m in ('div', 'idiv') and r.randrange(3):
            if self.size == 1: regs[0] = r.randrange(-128, 2000) & 0xffff
            elif r.randrange(4) or self.size < 8: regs[2] = MASK if m == 'idiv' and regs[0] >> (self.size * 8 - 1) & 1 else 0
            else: regs[2] = r.getrandbits(r.randrange(1, 60)) * r.choice((1, -1)) & MASK  # a true 128-bit number
        elif m in ('cmpxchg8b', 'cmpxchg16b') and r.randrange(2):
            operand = struct.pack('<II', regs[0] & 0xffffffff, regs[2] & 0xffffffff) if m[-2] == 'g' else struct.pack('<QQ', regs[0], regs[2])
        elif m == 'cmpxchg' and r.randrange(2):
            operand = struct.pack('<Q', regs[0])
            if self.places[0]: regs[R64.index(self.places[0][0])] = regs[0]
        if m in ('jrcxz', 'jecxz') or self.jumps and m[0] == 'l': regs[1] = r.choice((0, 1, 2, 1 << 32, 1 << 32 | 1, regs[1]))
        far = self.bits and self.memory and self.places[-1]
        if far: regs[R64.index(self.places[-1][0])] = r.randrange(-3000, 3000) & MASK
        if m in ('bextr', 'bzhi') and self.places[2]: regs[R64.index(self.places[2][0])] = r.randrange(70) | r.randrange(70) << 8 | r.getrandbits(8) << 16
        if self.memory and not self.string and m != 'xlatb' and not m.endswith('maskmovdqu'):
            at = near()
            if self.near_code or self.fixed: at = ARENA + 0x800
            elif self.index.startswith(('xmm', 'ymm')): regs[R64.index(self.base)] = (at - self.disp) & MASK  # a gather
            else:
                if self.memory_size == 16 and not self.vex: at &= ~15
                own = lambda name: R64.index(PLACES[name][0])
                if self.base and self.base == self.index:
                    regs[own(self.base)] = (at - self.disp) // (self.scale + 1)
                elif self.base:
                    if self.index: regs[own(self.index)] = i = r.choice((r.randrange(64), word64(r)))
                    regs[own(self.base)] = (at - self.disp - (i * self.scale if self.index else 0)) & MASK
                else: regs[own(self.index)] = (at - self.disp) // self.scale
                place = lambda name: regs[own(name)] if name else 0
                at = (place(self.base) + place(self.index) * self.scale + self.disp) & MASK
                if self.memory_size == 16 and not self.vex and at & 15: return None
                if far and self.places[-1][0] in (self.base, self.index): return None
        if m == 'lea': at = operand = None
        if at and not ARENA <= at <= ARENA + ARENA_SIZE - 64: return None
        if m in ('shld', 'shrd') and self.size == 2 and ((regs[1] if self.count_in_cl else self.imm) & 31) > 16: return None
        flags = r.getrandbits(32) & (0xcd5 if self.string else 0x8d5)
        fcw = 0x7f | r.choice((0x200, 0x200, 0x300, 0)) | (r.randrange(4) << 10 if m.startswith(('fist', 'frndint', 'fbstp')) else 0)
        mxcsr = 0x1f80 | (r.randrange(4) << 13 if re.match(r'v?(cvt[ps][sd]2(si|dq|pi)|round)', m) else 0)
        packed = [v for pair in r.choices(POOL, k=32) for v in pair]
        for n in {int(n[3:]) for n in self.names if n[1:3] == 'mm'}:  # those it uses have new numbers every time
            packed[2 * n:2 * n + 2], packed[2 * n + 32:2 * n + 34] = struct.unpack('<2Q', lanes(r, 16)), struct.unpack('<2Q', lanes(r, 16))
        if m in ('vpsllvq', 'vpsrlvq'):
            packed = [v & 0xffffffff if i & 1 or r.randrange(2) else v % 70 for i, v in enumerate(packed)]
            operand = operand and struct.pack('<4Q', *(v & 0xffffffff for v in struct.unpack('<4Q', operand)))
        if self.memory and self.index[1:3] == 'mm':  # near places, some before the first
            lane = 'i' if 'gatherd' in m else 'q'
            spots = lambda: struct.unpack('<2Q', struct.pack('<4i' if lane == 'i' else '<2q', *(r.randrange(-8, 8) for _ in range(4 if lane == 'i' else 2))))
            n = 2 * int(self.index[3:])
            packed[n:n + 2], packed[n + 32:n + 34] = spots(), spots()
        if self.mmx: stack = struct.unpack('<8Q', b''.join(lanes(r, 8) for _ in range(8)))
        else: stack = struct.unpack('<6Q', struct.pack('<6d', *(self.number(r) for _ in range(6)))) + (EMPTY, EMPTY)
        if m.startswith('fprem') and r.randrange(2):  # near a whole quotient, or a half
            near_it = struct.unpack('<d', struct.pack('<Q', stack[1]))[0] * r.randrange(1, 40) / 2
            stack = struct.unpack('<Q', struct.pack('<d', math.nextafter(near_it, r.choice((-math.inf, near_it, math.inf))))) + stack[1:]
        return (number, flags, mxcsr, fcw, r.randrange(8), int(self.mmx), int(self.wide), r.getrandbits(16) & 0x4500, *regs, *packed, *stack,
                at if operand else 0, (operand or b'').ljust(64, b'\x5a'))

    def undefined(self, given):
        m = self.m.split()[0]
        if m not in SHIFTS and m not in ('shld', 'shrd'): return UNDEFINED.get(m, 0)
        count = (given[9] & 255 if self.count_in_cl else self.imm if self.imm is not None and len(self.ops) > 1 else 1) & (63 if self.size == 8 else 31)
        return (OF if count > 1 else 0) | (CF if m in ('shl', 'sal', 'shr') and count >= self.size * 8 else 0)

    def differences(self, given, one, two):
        """What is not the same after the instruction: one is the processor's, two is the converter's."""
        out = []
        ends = 'goes on', 'divide error', 'bad address', 'unknown instruction'
        if one[0] != two[0]: return [f'processor: {ends[one[0]]}, C: {ends[two[0]]}']
        if one[0]: return out
        loose = {'lahf': 0x1000}.get(self.m, 0)
        if self.x87 and 'ax' in self.names: loose = 0xffff & ~0x7d00
        if self.m == 'cmpxchg' and self.size == 4 and one[1] & ZF: loose = MASK ^ 0xffffffff
        for i, name in enumerate(R64):
            if (one[4 + i] ^ two[4 + i]) & ~(loose if i == 0 else 0): out.append(f'{name} {one[4 + i]:x}, not {two[4 + i]:x}')
        if wrong := (one[1] ^ two[1]) & ~self.undefined(given):
            names = ' '.join(n for n, bit in zip('cf pf zf sf df of'.split(), (CF, PF, ZF, SF, DF, OF)) if wrong & bit)
            out.append(f'{names} (flags {one[1]:x}, not {two[1]:x})')
        if not self.mmx:
            codes = 0x3800 | (0x4500 if fuzz32.SETS_CODES.match(self.m) else 0) | (0x200 if self.m in ('fxam', 'fprem', 'fprem1') else 0)
            if self.m in fuzz32.SLOW_X87: codes &= ~0x4100
            if (one[2] ^ two[2]) & codes: out.append(f'x87 status {one[2] & codes:x}, not {two[2] & codes:x}')
        for i in range(32):
            a, b = struct.pack('<2Q', *one[20 + 2 * i:22 + 2 * i]), struct.pack('<2Q', *two[20 + 2 * i:22 + 2 * i])
            if a != b and not self.same_lanes(a, b): out.append(f'{"up" if i > 15 else "xmm"}{i & 15} {a[::-1].hex()}, not {b[::-1].hex()}')
        for i in range(8):
            a, b = one[84 + i], two[84 + i]
            if a == b or not self.mmx and (a == EMPTY or self.same_number(given[3], *struct.unpack('<2d', struct.pack('<2Q', a, b)))): continue
            out.append(f'mm{i} {a:x}, not {b:x}' if self.mmx else 'st%d %r, not %r' % (i, *struct.unpack('<2d', struct.pack('<2Q', a, b))))
        if one[92:] != two[92:] and not self.same_memory(given, one[92:], two[92:]):
            show = lambda changes: ' '.join(f'{(c >> 8):x}:{c & 255:02x}' for c in changes[:20]) or 'nothing'
            out.append(f'writes {show(one[92:])}, not {show(two[92:])}')
        return out

    def same_lanes(self, a, b):
        if not MAKES_FLOATS.match(self.m): return False
        kept, self.m = self.m, self.m.removeprefix('v')
        try:
            if re.fullmatch(r'(dp|round|f\w+)[ps][sd]', self.m):  # the 32-bit twin does not know these names
                kind, size = ('d', 8) if self.m[-1] == 'd' else ('f', 4)
                for p, q in zip(*(struct.unpack(f'<{16 // size}{kind}', v) for v in (a, b))):
                    if not (math.isnan(p) and math.isnan(q)) and (p != q or math.copysign(1, p) != math.copysign(1, q)): return False
                return True
            return fuzz32.MAKES_FLOATS.match(self.m) and super().same_lanes(a, b)
        finally: self.m = kept

    def same_memory(self, given, one, two):
        """Flags pushed, and an x87 status word stored, have bits that are not compared."""
        if self.m in ('pushfq', 'pushf'): place, mask = given[12] - (8 if self.code[0] != 0x66 or self.code[-2] >> 3 == 9 else 2) - ARENA, 0x8c5 | DF
        elif self.x87 and self.m in ('fnstsw', 'fstsw'): place, mask = given[-2] - ARENA, 0x7d00
        else: return False
        values = []
        for changes in (one, two):
            memory = bytearray(starting_memory(given))
            for c in changes: memory[c >> 8] = c & 255
            values.append((struct.unpack_from('<H', memory, place)[0] & mask, bytes(memory[:place] + memory[place + 2:])))
        return values[0] == values[1]

    def same_number(self, fcw, p, q):
        """With 24 bits asked for, a sum that a double cannot hold is rounded twice. The two are then neighbours."""
        short = lambda v: abs(v) < 3e38 and struct.unpack('<f', struct.pack('<f', v))[0] == v
        return super().same_number(fcw, p, q) or not fcw & 0x300 and short(p) and short(q) and abs(p - q) <= 2 ** -23 * abs(p)


def starting_memory(given):
    memory = bytearray(fuzz32.ARENA_START)
    if given[-2]: memory[given[-2] - ARENA:given[-2] - ARENA + 64] = given[-1]
    return memory


def translated(ins):
    """The C for an instruction in a test, or None for what is left out or not known."""
    m = fuzz32.convert.plain_name(ins)
    if m in LOOPS: return LOOPS[m]
    if m[0] == 'j' and m[1:] in CC: return CC[m[1:]]
    try:
        return emit(ins)
    except Unsupported:
        return None


def usable(ins, md, missing):
    """The test for an instruction, or None when the converter does not know it or there is nothing to compare."""
    if LEFT_OUT.fullmatch(ins.mnemonic) or ins.size > 13: return None
    if 0x67 in ins.prefix and ins.mnemonic != 'lea' or ins.mnemonic == 'movsxd' and not ins.rex & 8: return None
    code = bytearray(ins.bytes)
    if re.fullmatch(r'cmp[ps][sd]', ins.mnemonic) and 'xmm' in ins.op_str: code[-1] &= 7  # the other bits are reserved
    if ins.mnemonic == 'vcvtps2ph': code[-1] &= 7
    for op in ins.operands:
        if op.type == x.X86_OP_REG and re.fullmatch(r'[c-gs]s|[cd]r\d+|k\d|st\([67]\)', ins.reg_name(op.reg)): return None
        if op.type != x.X86_OP_MEM: continue
        if op.mem.segment and ins.reg_name(op.mem.segment) in ('fs', 'gs', 'cs'): return None
        if not op.mem.base and ins.reg_name(op.mem.index) in (None, '', 'riz', 'eiz'):
            if ins.mnemonic != 'movabs' and ins.mnemonic != 'lea': return None
        elif op.mem.base and ins.reg_name(op.mem.base) in ('rsp', 'esp') and abs(op.mem.disp) > 0x200: return None
    if 'gather' in ins.mnemonic:  # needs a base here, and three different registers always
        mem = ins.operands[1].mem
        if not mem.base or ins.reg_name(mem.base) == 'rsp' or len({ins.reg_name(n)[3:] for n in (ins.operands[0].reg, mem.index, ins.operands[2].reg)}) < 3: return None
    if translated(ins) is None:
        missing[ins.mnemonic] += 1
        return None
    if fuzz32.convert.plain_name(ins)[0] == 'j' or ins.mnemonic.startswith('loop'):  # jumps over the instruction that leaves a mark
        if 0x66 in ins.prefix: return None
        at = next(i for i, b in enumerate(code) if b >> 4 != 4 and b not in (0x2e, 0x3e, 0xf2))
        code = code[:at + 2] + struct.pack('<i', 7) if code[at] == 0x0f else code[:-1] + b'\x07'
    moved = next(md.disasm(bytes(code), ins.address, 1), None)
    return moved and Test(moved, bytes(code))


def form(ins):
    """Instructions with the same form differ only in the numbers and the choice of registers."""
    parts, registers = [ins.mnemonic], []
    for op in ins.operands:
        if op.type == x.X86_OP_REG:
            name = ins.reg_name(op.reg)
            kind = f'h{name[1] == "h"}' if name in PLACES and op.size == 1 else 'sp' if name in ('rsp', 'esp', 'sp') else name if name.startswith('st') else re.sub(r'\d+', '', name)[:1] if op.size >= 8 else ''
            parts.append(f'r{op.size}{kind}')
            registers.append(name)
        elif op.type == x.X86_OP_MEM:
            base = ins.reg_name(op.mem.base) if op.mem.base else ''
            parts.append(f'm{op.size}{base if base in ("rsp", "rip") else bool(base):}{bool(op.mem.index):d}')
        else: parts.append(f'i{op.size}' + (f'={op.imm & 63}' if ins.mnemonic in SHIFTS and op.imm & 63 in (0, 1, 8, 16, 31, 32, 33, 63) else
                              f'={op.imm & 127}' if re.match(r'v?pcmp[ei]str', ins.mnemonic) else ''))
    if 0x67 in ins.prefix: parts.append('short')
    if len(registers) > len(set(registers)): parts.append('same')
    return tuple(parts)


def places(r, group):
    """The bytes after an opcode, for every way to name operands: ModRM, SIB, distance and numbers. Then what REX holds beside W."""
    disp = struct.pack('<i', r.randrange(-8, 8) * 16)
    any_but_sp = lambda: r.choice((0, 1, 2, 3, 5, 6, 7))
    yield bytes([0xc0 | group << 3 | r.randrange(8)]), r.randrange(8)
    yield bytes([0xc0 | group << 3 | group]), r.choice((0, 5))
    yield bytes([0x80 | group << 3 | any_but_sp()]) + disp, r.choice((0, 1, 4, 5))
    yield bytes([0x84 | group << 3, r.randrange(4) << 6 | r.randrange(8) << 3 | any_but_sp()]) + disp, r.randrange(8)
    yield bytes([0x05 | group << 3]) + disp, r.choice((0, 4))
    yield bytes([0x84 | group << 3, 0x24]) + disp, r.choice((0, 4))


def from_table(r, md, quick):
    """Every opcode there is, with random operands: what decodes."""
    prefixes = (0x0f, 0x26, 0x2e, 0x36, 0x3e, 0x64, 0x65, 0x66, 0x67, 0xc4, 0xc5, 0xf0, 0xf2, 0xf3, *range(0x40, 0x50))
    decode = lambda code: next(md.disasm(code[:15], FIRST, 1), None)
    for before, opcode, group in itertools.product((b'', b'\x66', b'\xf2', b'\xf3'), itertools.chain((bytes([b]) for b in range(256) if b not in prefixes),
            (bytes([0x0f, b]) for b in range(256)), (bytes([0x0f, a, b]) for a in (0x38, 0x3a) for b in range(256))), range(8)):
        if before in (b'\xf2', b'\xf3') and len(opcode) == 1 and not 0xa4 <= opcode[0] <= 0xaf: continue  # they repeat, or choose another opcode
        if 0xd8 <= opcode[0] <= 0xdf:  # there each register has a meaning of its own
            for i in range(8):
                if ins := not before and decode(opcode + bytes([0xc0 | group << 3 | i])): yield ins
        if opcode == b'\x0f\xc2':  # and here each number
            for rest in range(8): yield decode(before + opcode + bytes([0xc1, rest]))
        if opcode == b'\x8d':
            for rex in b'', b'\x48':
                for mod, _ in places(r, group):
                    if ins := decode(b'\x67' + rex + opcode + mod): yield ins
        for mod, high in places(r, group):
            for w in 0, 8:
                if quick and (before or len(opcode) == 1) and r.randrange(2): continue
                rex = bytes([0x40 | w | high]) if w or high or r.randrange(2) else b''
                code = before + rex + opcode + mod + r.getrandbits(64).to_bytes(8, 'little')
                if not (ins := decode(code)): continue
                plain = decode(code[len(before):]) if before else None
                if plain and (plain.mnemonic, plain.op_str) == (ins.mnemonic, ins.op_str): continue  # the prefix says nothing here
                yield ins


def from_vex(r, md):
    """Every VEX opcode, for both sizes of register and both of REX.W."""
    for table, prefix, opcode, w, long in itertools.product((1, 2, 3), range(4), range(256), (0, 1), (0, 1)):
        # The instructions with a number of their own in ModRM have the same opcodes everywhere.
        groups = range(8) if (table, opcode) in ((1, 0x71), (1, 0x72), (1, 0x73), (1, 0xae), (2, 0xf3)) else (r.randrange(8),)
        for group in groups:
            for mod, high in places(r, group):
                other = r.choice((r.randrange(16), 15 if r.randrange(2) else group))
                start = bytes([0xc4, (~high & 7) << 5 | table, w << 7 | (~other & 15) << 3 | long << 2 | prefix, opcode])
                for number in range(32) if (table, opcode) == (1, 0xc2) and mod[0] >> 6 == 3 else (r.getrandbits(8),):
                    if ins := next(md.disasm(start + mod + bytes([number]) + bytes(4), FIRST, 1), None): yield ins


def from_program(path, md):
    """One of each kind of instruction in a program's code."""
    lite, seen = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64), set()
    lite.skipdata = True
    for section in pefile.PE(path, fast_load=True).sections:
        if not section.Characteristics & 0x20000000: continue
        data = section.get_data()
        for at, size, mnemonic, operands in lite.disasm_lite(data, 0):
            kind = (mnemonic, re.sub(r'0x[0-9a-f]+|\b\d+\b', '#', operands))
            if kind in seen: continue
            seen.add(kind)
            if ins := next(md.disasm(data[at:at + 16], FIRST, 1), None): yield ins


def choose(r, md, a, missing):
    found = collections.OrderedDict()
    for source in [from_table(r, md, not a.all), from_vex(r, md)] + [from_program(p, md) for p in a.programs]:
        for ins in source:
            if a.only and ins.mnemonic.split()[-1] not in a.only: continue
            same = found.setdefault(form(ins), [])
            if len(same) >= a.samples: continue
            if test := usable(ins, md, missing):
                if test.code not in [t.code for t in same]: same.append(test)
    return [test for same in found.values() for test in same], sum(map(bool, found.values()))


def flags_loaded(text):
    reads, sets = flags.effect(text)
    return ' '.join(f'{name}={"!" * (sets & ~reads & bit > 0)}c->{name};' for name, bit in flags.NAMES.items())


def build(folder, md, tests, compiler, interpreter):
    """The tests as the processor gets them, each ending in a jump to the harness, and as C."""
    code, functions = bytearray(FIRST), []
    for i, test in enumerate(tests):
        at, own = FIRST + i * SLOT, bytearray(test.code)
        if test.near_code: own[test.disp_offset:test.disp_offset + 4] = struct.pack('<i', ARENA + 0x800 - (CODE + at + 1 + len(own)))
        if test.fixed and test.m == 'movabs':
            place = next(i for i, b in enumerate(own) if 0xa0 <= b <= 0xa3) + 1
            own[place:place + 8] = struct.pack('<Q', ARENA + 0x800)
        text = translated(next(md.disasm(bytes(own), at + 1, 1)))
        slot = b'\x90' + own
        if test.jumps:
            text = f'if(!({text})) M8(0x{MARK:x}ull)=1;'
            slot += b'\xc6\x05' + struct.pack('<i', MARK - (CODE + at + len(slot) + 7)) + b'\x01'
        slot += b'\xff\x25' + struct.pack('<i', -(at + len(slot) + 6))  # jmp [CODE]
        code += slot.ljust(SLOT, b'\xcc')
        functions.append(f'/* {test.text} */\n' + '\n'.join(register_lines([text])) + f'\nvoid test_{i}(Cpu64 *c)\n{{\n    LOCALS; LOAD_REGISTERS; {flags_loaded(text)}\n'
                         f'    {text}\n    SAVE;\n}}\n')
    with open(f'{folder}/code.bin', 'wb') as f: f.write(code)
    head = (f'#include "guest64.h"\n#define IMAGE 0x{CODE:x}ull\n#define PAUSE\n'
            '#define SAVE SAVE_REGISTERS; c->cf=cf, c->zf=zf, c->sf=sf, c->of=of, c->pr=pr\n#define FAULT(code) { SAVE; guest_fault64(c, code); return; }\n')
    files, per_file = [], 600
    for first in range(0, 0 if interpreter else len(tests), per_file):
        files.append(f'code_{first}.c')
        with open(f'{folder}/{files[-1]}', 'w') as f: f.write(head + '\n'.join(functions[first:first + per_file]))
    with open(f'{folder}/tests.c', 'w') as f:
        f.write(head + ''.join(f'void test_{i}(Cpu64 *c);\n' for i in range(len(tests))) + f'void (*const tests[])(Cpu64 *c)={{{",".join(f"test_{i}" for i in range(len(tests)))}}};\n')
    harness, helpers = f'{HERE}/fuzz_harness.c', f'{ROOT}/convert/runtime64/processor64.c'
    jobs = [[compiler, '-arch', 'x86_64', '-O1', '-w', harness, '-o', f'{folder}/real']]
    objects = files + [helpers, harness, f'{ROOT}/convert/runtime64/interpret64.c' if interpreter else 'tests.c']
    includes = [f'-I{ROOT}/convert/runtime64', f'-I{ROOT}/convert/runtime', f'-I{ROOT}/convert/shared', f'-I{ROOT}/kit/src/platform/posix/include']
    jobs += [[compiler, '-arch', 'arm64', *FLAGS, *(['-DINTERPRETER'] if interpreter else []), *includes, '-c', os.path.join(folder, name), '-o', f'{folder}/{os.path.basename(name)}.o'] for name in objects]
    with ThreadPoolExecutor(4) as pool:
        for done in pool.map(lambda job: subprocess.run(job, capture_output=True, text=True), jobs):
            if done.returncode: sys.exit(done.stderr[:3000])
    with open(f'{folder}/clock.c', 'w') as f: f.write('int QueryPerformanceCounter(long long *v) { *v = 0; return 1; }\n')
    subprocess.run([compiler, '-arch', 'arm64', *(f'{folder}/{os.path.basename(name)}.o' for name in objects), f'{folder}/clock.c', '-o', f'{folder}/converted'], check=True)


def outputs(path):
    with open(path, 'rb') as f: data = f.read()
    at = 0
    while at < len(data):
        values = OUTPUT.unpack_from(data, at)
        at += OUTPUT.size
        yield values + struct.unpack_from(f'<{values[3]}I', data, at)
        at += 4 * values[3]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--seed', type=int, default=1)
    ap.add_argument('--trials', type=int, default=16, help='runs of each instruction (default 16)')
    ap.add_argument('--samples', type=int, default=2, help='instructions of each form (default 2)')
    ap.add_argument('--all', action='store_true', help='try every way to write an instruction, not a random half')
    ap.add_argument('--only', type=lambda s: set(s.split(',')), help='these mnemonics only')
    ap.add_argument('--missing', action='store_true', help='list what the converter does not know')
    ap.add_argument('--brief', action='store_true', help='leave out the registers of what differs')
    ap.add_argument('--interpreter', action='store_true', help='try convert/runtime64/interpret64.c instead of the converter, and list what it leaves out')
    ap.add_argument('--keep', help='leave the code and answers in this folder')
    ap.add_argument('programs', nargs='*', help='take instructions from these too')
    a = ap.parse_args()
    if sys.platform != 'darwin' or subprocess.run(['arch', '-x86_64', '/usr/bin/true'], capture_output=True).returncode:
        print('skipped: this needs Rosetta')
        return SKIPPED
    r, md, missing = random.Random(a.seed), capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64), collections.Counter()
    md.detail = True
    flags.learn(MACROS64)
    POOL[:] = [struct.unpack('<2Q', lanes(r, 16)) for _ in range(5000)]
    fuzz32.ARENA_START[:] = bytes(r.getrandbits(8) for _ in range(ARENA_SIZE))
    with tempfile.TemporaryDirectory() as scratch:
        folder = a.keep or scratch
        os.makedirs(folder, exist_ok=True)
        tests, forms = choose(r, md, a, missing)
        build(folder, md, tests, shutil.which('clang') or 'clang', a.interpreter)
        given = [g for i, test in enumerate(tests) for _ in range(a.trials) if (g := test.input(r, i))]
        with open(f'{folder}/inputs.bin', 'wb') as f:
            f.write(fuzz32.ARENA_START)
            f.writelines(INPUT.pack(*g) for g in given)

        def run(side):
            with open(f'{folder}/{side}.out', 'wb') as f:
                return subprocess.run([f'{folder}/{side}', folder], stdout=f, stderr=subprocess.PIPE, text=True)
        with ThreadPoolExecutor(2) as pool:
            for side, done in zip(('real', 'converted'), pool.map(run, ('real', 'converted'))):
                if done.returncode: sys.exit(f'{side}: ended with {done.returncode}: {done.stderr}')
        wrong, unknown, left_out, count, faults = collections.OrderedDict(), set(), set(), 0, 0
        for g, one, two in zip(given, outputs(f'{folder}/real.out'), outputs(f'{folder}/converted.out')):
            count, faults = count + 1, faults + (one[0] == 2)
            if one[0] == 3: unknown.add(tests[g[0]].m)
            elif a.interpreter and two[0] == 3: left_out.add(tests[g[0]].m)
            elif one != two and (found := tests[g[0]].differences(g, one, two)): wrong.setdefault(g[0], []).append((g, found))
        if count != len(given): sys.exit(f'only {count} of {len(given)} answers')
    ran = collections.Counter(g[0] for g in given)
    print(f'{len(tests)} instructions ({len({t.m for t in tests})} names, {forms} forms), {count} runs, {faults} at a bad address, {len(wrong)} instructions differ')
    if unknown: print('not known to Rosetta, so not compared:', ', '.join(sorted(unknown)))
    if left_out: print('not known to the interpreter:', ', '.join(sorted(left_out)))
    if a.missing: print('not known to the converter:', ', '.join(sorted(missing)))
    for i, cases in wrong.items():
        g, found = cases[0]
        print(f'  {tests[i].text} [{tests[i].code.hex()}] {len(cases)} of {ran[i]}: {"; ".join(found)}')
        if a.brief: continue
        print('      with ' + ' '.join(f'{n}={v:x}' for n, v in zip(R64, g[8:24])) + f' flags={g[1]:x} fcw={g[3]:x} memory {g[-2]:x}: {g[-1][:16].hex()}')
    return bool(wrong)


if __name__ == '__main__':
    sys.exit(main())
