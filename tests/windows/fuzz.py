#!/usr/bin/env python3
"""fuzz.py [--seed N] [--trials N] [--only mnemonic,...] [--keep folder] [program.exe ...]: does the converter's C do what
the instruction does?

Takes every form of every instruction the converter knows: from the processor's whole table of instructions, and from
the programs given. Each runs with random registers, flags and memory (a) as real 32-bit code, by Rosetta on an Apple Silicon Mac, and
(b) as the converter's C, and what is left in registers, flags and memory is compared. Without Rosetta it ends with 77: skipped.
With --interpreter, (b) is convert/runtime/interpret.c, which runs code that a program wrote itself, and the instructions that it leaves out are listed.
simd.cpp beside this checks chosen packed instructions against recorded answers, on any machine.

Not compared, because Intel leaves it undefined or the converter leaves it out on purpose:
  - flags an instruction leaves undefined, and the auxiliary carry, which only the decimal instructions read;
  - which "not a number" an operation makes: processors differ;
  - x87 numbers beyond a tolerance: the converter keeps them as doubles, not in 80 bits. Also the x87 exception bits and tags,
    and which instruction was the last, that fnstenv and fnsave write;
  - x87 numbers beyond the range of a float while the control word asks for 24 bits: the converter then goes through a float,
    and rounds twice (53 bits, then 24), which --interpreter once found to differ in an exact half;
  - rounding up, down or to zero where it is not a conversion to whole numbers: the converter always rounds arithmetic to nearest;
  - of cmpxchg's flags all but zero: Rosetta compares the wrong way round, Intel's manual says accumulator minus destination;
  - that fnstenv masks all exceptions once it has written: Intel's manual says so, Rosetta does not do it. newer.cpp checks it;
  - the overflow, sign and parity flags after ptest: Rosetta leaves them as they were, Intel's manual clears them;
  - instructions that ask about the machine or the segment registers, and jumps other than conditional ones."""
import argparse, collections, itertools, math, os, random, re, shutil, struct, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path[:0] = [os.path.join(ROOT, 'convert'), os.path.join(ROOT, 'convert', 'translate'), os.path.join(ROOT, 'tests', 'python')]
sys.dont_write_bytecode = True
import capstone
from capstone import x86_const as x
import convert
from test_converter import minimal_pe

SKIPPED = 77
CODE, FIRST, SLOT, SHARED, ARENA, ARENA_SIZE = 0x10000000, 0x10001000, 64, 0x30000000, 0x20001000, 0x1000  # as in fuzz_harness.c
MARK = ARENA + 0xf00  # a taken branch jumps over the instruction that writes here
EMPTY = 0x7ff8dead00000000
PATCH = 112
INPUT = struct.Struct(f'<I8IIIIII16Q8QII{PATCH}sII16Q')
OUTPUT = struct.Struct('<I8IIII16Q8Q16Q')
FLAGS = ('-w -O3 -mcpu=apple-m1 -std=c11 -fsigned-char -ffp-contract=off -fno-strict-aliasing -fwrapv -fno-common').split()  # as app/make_game.py
R32 = 'eax ecx edx ebx esp ebp esi edi'.split()
CF, PF, ZF, SF, DF, OF = 1, 4, 0x40, 0x80, 0x400, 0x800
SHIFTS = ('shl', 'sal', 'shr', 'sar', 'rol', 'ror', 'rcl', 'rcr')
UNDEFINED = {'ptest': OF | SF | PF, 'mul': PF | ZF | SF, 'imul': PF | ZF | SF, 'div': 0x8c5, 'idiv': 0x8c5, 'bsf': 0x885, 'bsr': 0x885, 'tzcnt': OF | SF | PF, 'cmpxchg': 0x885,
             'bt': OF | SF | PF, 'bts': OF | SF | PF, 'btr': OF | SF | PF, 'btc': OF | SF | PF,
             **dict.fromkeys(('vptest', 'vtestps', 'vtestpd', 'lzcnt'), OF | SF | PF), 'andn': PF, 'bextr': SF | PF, 'blsi': PF, 'blsr': PF, 'blsmsk': PF, 'bzhi': PF}
LEFT_OUT = re.compile(r'rdtscp?|xgetbv|rdrand|rdseed|fxsave|fxrstor|cpuid|int|ud2|hlt|call|ljmp|lcall|jmp|.*ret|ldmxcsr|sysenter|syscall|rdpmc')
MOVES = re.compile(r'fld|fstp?$|fxch|fabs|fchs|fcmov|ffree|f(inc|dec)stp|frstor')
STATES = 'fnsave', 'frstor', 'fldenv', 'fnstenv'
STRINGS = re.compile(r'(?:rep\w* )?(movs|stos|lods|scas|cmps)[bwd]$')
MAKES_FLOATS = re.compile(r'v?(add|sub|mul|div|min|max|sqrt|hadd|hsub|addsub|rcp|rsqrt|dp|round|f\w+)[ps][sd]|v?cvt\w+2[ps][sd]')
SLOW_X87 = ('fsin', 'fcos', 'fsincos', 'fptan', 'fpatan', 'f2xm1', 'fyl2x', 'fyl2xp1')
SETS_CODES = re.compile(r'f(u?comp?p?|icomp?|tst|xam|prem1?|sin|cos|sincos|ptan)$')

numbers = lambda kinds: lambda r: r.choice(kinds)(r)
word = numbers([lambda r: r.getrandbits(32)] * 3 + [lambda r: r.randrange(70), lambda r: -r.randrange(1, 1000) & 0xffffffff, lambda r: r.choice(
    (0, 1, 0xffffffff, 0x80000000, 0x7fffffff, 0xffff, 0x8000, 0x7fff, 0xff, 0x80, 0x7f, 0x80008000, 0x01010101))])
EDGES = (0.0, -0.0, 1.0, -1.0, 0.5, 1.5, 2.5, -2.5, 3.0, 32767.5, 32768.0, -32768.0, 65536.0, 2147483647.0, 2147483648.0, -2147483648.0, -2147483649.0,
         4294967296.0, 9.2e18, -9.3e18, 1e10, 1e-30, math.inf, -math.inf, math.nan)
real = numbers([lambda r: r.uniform(-1, 1), lambda r: r.uniform(-1000, 1000), lambda r: float(r.randrange(-40000, 40000)),
                lambda r: r.uniform(-1, 1) * 10.0 ** r.randrange(-20, 20), lambda r: r.choice(EDGES)])


def single(v):
    return struct.pack('<f', v)


def lanes(r, size):
    """Bytes for a packed register: singles, doubles, or whole numbers of every width."""
    kind = r.randrange(6)
    if kind < 2: return b''.join(single(real(r)) for _ in range(size // 4))
    if kind == 2: return struct.pack(f'<{size // 8}d', *(real(r) for _ in range(size // 8)))
    if kind == 3: return bytes(r.choice((0, 1, 0x7f, 0x80, 0xff, r.getrandbits(8))) for _ in range(size))
    if kind == 4: return struct.pack(f'<{size // 8}Q', *(r.randrange(80) for _ in range(size // 8)))  # as shift counts
    return struct.pack(f'<{size // 4}I', *(word(r) for _ in range(size // 4)))


NAN = 0x7ff8000000000000


def not_a_number(r):
    return 0x7ff0000000000001 | r.getrandbits(52) | r.getrandbits(1) << 63


def long_double(v, r):
    if math.isnan(v): return struct.pack('<QH', 1 << 63 | r.getrandbits(62) << 1 | 2, r.choice((0x7fff, 0xffff)))
    sign = 0x8000 if math.copysign(1, v) < 0 else 0
    if math.isinf(v): return struct.pack('<QH', 1 << 63, 0x7fff | sign)
    if not v: return struct.pack('<QH', 0, sign)
    m, e = math.frexp(abs(v))
    return struct.pack('<QH', int(m * 2 ** 64), e + 16382 | sign)


class Test:
    """One instruction. code is what the processor gets, with addresses moved into the arena."""

    def __init__(self, ins, code):
        self.code, self.m, self.text = code, convert.plain_name(ins).replace('lock ', ''), f'{ins.mnemonic} {ins.op_str}'.strip()
        self.ops = [(o.type, o.size) for o in ins.operands]
        self.size = ins.operands[0].size if ins.operands else 4
        self.memory = next((o for o in ins.operands if o.type == x.X86_OP_MEM), None)
        name = lambda register: ins.reg_name(register) if register else ''
        self.names = [name(o.reg) if o.type == x.X86_OP_REG else '' for o in ins.operands]
        if self.memory:
            m = self.memory.mem
            self.base, self.index, self.scale, self.disp, self.memory_size = name(m.base), name(m.index), m.scale, m.disp & 0xffffffff, self.memory.size
        self.imm = ins.operands[-1].imm if ins.operands and ins.operands[-1].type == x.X86_OP_IMM else None
        self.string = STRINGS.match(self.m) and 'xmm' not in ins.op_str
        self.bits = self.m in ('bt', 'bts', 'btr', 'btc')
        opcode = next(b for b in code if b not in (0x26, 0x2e, 0x36, 0x3e, 0x66, 0xf0, 0xf2, 0xf3))
        self.vex = self.m[0] == 'v'
        self.x87 = not self.vex and 0xd8 <= opcode <= 0xdf
        self.gather = 'gather' in self.m
        self.opcode = opcode
        self.mmx = any(re.match(r'mm\d', n) for n in self.names) or self.m == 'emms' or self.m.startswith('cvtpi2')
        self.jumps = self.m[0] == 'j' or self.m.startswith('loop')
        self.count_in_cl = self.m.split()[0] in SHIFTS + ('shld', 'shrd') and self.imm is None and len(self.ops) > 1

    def operand(self, r):
        """Bytes for the operand in memory, or None for whatever lies there."""
        if self.m in STATES:  # exceptions stay masked, and every place counts as in use
            top = r.randrange(8)
            return struct.pack('<7I', 0xffff007f | r.randrange(4) << 8 & 0x200 | r.randrange(4) << 10, 0xffff0000 | top << 11 | r.getrandbits(16) & 0x4700, 0xffff0000, 0, 0, 0, 0) + b''.join(
                long_double(self.number(r), r) for _ in range(8))
        if self.x87:
            group = self.code[self.code.index(self.opcode) + 1] >> 3 & 7
            real_size = {0xd8: 4, 0xdc: 8, 0xd9: 4, 0xdd: 8}.get(self.opcode)
            if (self.opcode, group) == (0xdb, 5): return long_double(self.number(r), r)
            if (self.opcode, group) == (0xdf, 4): return bytes(r.randrange(10) << 4 | r.randrange(10) for _ in range(9)) + bytes([r.choice((0, 0x80))])
            v = self.number(r) if real_size else 0
            if math.isnan(v): return struct.pack('<I', 0x7f800001 | r.getrandbits(23) | r.getrandbits(1) << 31) if real_size == 4 and group != 5 else struct.pack('<Q', not_a_number(r))
            if real_size == 4 and group != 5: return single(v)
            if real_size == 8: return struct.pack('<d', v)
            return struct.pack('<II', word(r), r.choice((0, 0xffffffff, word(r))))
        if self.memory and self.memory_size >= 8 or 'mm' in ''.join(self.names): return lanes(r, 16) + lanes(r, 16)
        return struct.pack('<I', word(r))

    def number(self, r):
        """For the x87 stack: what the instruction is made for, where the processor's own answer is exact or finite."""
        v = real(r)
        if self.m == 'f2xm1': return r.uniform(-1, 1)
        if self.m == 'fyl2xp1': return r.uniform(-0.29, 0.29)
        if self.m in ('fsin', 'fcos', 'fsincos', 'fptan'): return r.uniform(-100, 100)
        if self.m in ('fyl2x', 'fpatan', 'fxtract'): return abs(r.uniform(0.001, 1000)) if self.m == 'fyl2x' else r.uniform(-1000, 1000) or 1.0
        if self.m == 'fscale': return r.uniform(-60, 60)
        if self.m.startswith('fprem'): return r.choice((-1, 1)) * r.uniform(0.01, 5000)
        return v

    def input(self, r, number):
        regs = [word(r) for _ in range(8)]
        if not r.randrange(6): regs = [regs[0]] * 8
        near = lambda: ARENA + 0x800 + r.randrange(-0x180, 0x180)
        regs[4] = near() & ~3
        operand, at = self.operand(r), 0
        if self.string:
            regs[6], regs[7] = near(), near()
            regs[1] = r.randrange(12) if 'rep' in self.m else regs[1]
            at, operand = min(regs[6], regs[7]), bytes([r.choice((0, regs[0] & 255))]) * 64
        elif self.m == 'xlatb': regs[3] = near()
        elif self.m in ('leave', 'enter'): regs[5] = near()
        elif self.m.startswith(('maskmov', 'vmaskmovdqu')): regs[7] = near()
        elif self.m in ('popfd', 'popf'): at, operand = regs[4], struct.pack('<I', r.getrandbits(32) & 0xcd5 | 0x202)
        elif self.m in ('div', 'idiv') and r.randrange(3):
            if self.size == 1: regs[0] = r.randrange(-128, 2000) & 0xffff
            else: regs[2] = 0xffffffff if self.m == 'idiv' and regs[0] >> (self.size * 8 - 1) & 1 else 0
        elif self.m == 'cmpxchg8b' and r.randrange(2): operand = struct.pack('<II', regs[0], regs[2])
        elif self.m == 'cmpxchg' and r.randrange(2):
            operand = struct.pack('<I', regs[0])
            if self.names[0] in R32: regs[R32.index(self.names[0])] = regs[0]
        if self.m in ('jcxz', 'jecxz') or self.jumps and self.m[0] == 'l': regs[1] = r.choice((0, 1, 2, 0x10000, 0x10001, regs[1]))
        if self.bits and self.memory and self.names[-1] in R32: regs[R32.index(self.names[-1])] = r.randrange(-3000, 3000) & 0xffffffff
        if self.m in ('bextr', 'bzhi') and self.names[2] in R32: regs[R32.index(self.names[2])] = r.randrange(40) | r.randrange(40) << 8 | r.getrandbits(8) << 16
        if self.gather:
            at = near()
            regs[R32.index(self.base)] = (at - self.disp) & 0xffffffff
        elif self.memory and not self.string and self.m != 'xlatb' and not self.m.startswith(('maskmov', 'vmaskmovdqu')):
            at = near()
            if self.memory_size == 16 and not self.vex: at &= ~15
            if self.base and self.base == self.index:
                regs[R32.index(self.base)] = ((at - self.disp) & 0xffffffff) // (self.scale + 1)
            elif self.base:
                if self.index: regs[R32.index(self.index)] = i = r.choice((r.randrange(64), word(r)))
                regs[R32.index(self.base)] = (at - self.disp - (i * self.scale if self.index else 0)) & 0xffffffff
            elif self.index:
                regs[R32.index(self.index)] = ((at - self.disp) & 0xffffffff) // self.scale
            else: at = self.disp
            place = lambda name: regs[R32.index(name)] if name else 0
            at = (place(self.base) + place(self.index) * self.scale + self.disp) & 0xffffffff
            if self.memory_size == 16 and not self.vex and at & 15: return None
            if self.bits and self.names[-1] in R32 and self.names[-1] in (self.base, self.index): return None
        if at and not ARENA <= at <= ARENA + ARENA_SIZE - PATCH: return None
        flags = r.getrandbits(32) & (0xcd5 if self.string else 0x8d5)
        fcw = 0x7f | r.choice((0x200, 0x200, 0x300, 0)) | (r.randrange(4) << 10 if self.m.startswith(('fist', 'frndint', 'fbstp')) else 0)
        mxcsr = 0x1f80 | (r.randrange(4) << 13 if re.match(r'v?cvt[ps][sd]2(si|dq|pi)', self.m) else 0)
        packed, upper = [bytearray(b''.join(lanes(r, 16) for _ in range(8))) for _ in range(2)]
        if self.m in ('vpsllvq', 'vpsrlvq', 'vpsllvd', 'vpsrlvd', 'vpsravd'):  # counts, some of them too large. Rosetta looks at 32 bits of one with 64
            wide_count = self.m[-1] == 'q'
            counts = lambda old: struct.pack('<2Q', *(r.choice((v, r.randrange(70))) & 0xffffffff for v in struct.unpack('<2Q', old))) if wide_count else struct.pack(
                '<4I', *(r.choice((v, r.randrange(40))) for v in struct.unpack('<4I', old)))
            for where in packed, upper: where[:] = b''.join(counts(where[16 * i:16 * i + 16]) for i in range(8))
            operand = operand and counts(operand[:16]) + counts(operand[16:])
        if self.gather:  # near places, some before the first
            for where in packed, upper:
                n = 16 * int(self.index[3:])
                where[n:n + 16] = struct.pack('<4i', *(r.randrange(-8, 8) for _ in range(4))) if 'gatherd' in self.m else struct.pack('<2q', *(r.randrange(-8, 8) for _ in range(2)))
        if self.mmx: stack = struct.unpack('<8Q', b''.join(lanes(r, 8) for _ in range(8)))
        else: stack = struct.unpack('<6Q', struct.pack('<6d', *(self.number(r) for _ in range(6)))) + (EMPTY, EMPTY)
        if not self.mmx: stack = tuple(not_a_number(r) | 1 << 51 if v == NAN else v for v in stack)
        if self.m.startswith('fprem') and r.randrange(2):  # near a whole quotient, or a half
            near_it = struct.unpack('<d', struct.pack('<Q', stack[1]))[0] * r.randrange(1, 40) / 2
            stack = struct.unpack('<Q', struct.pack('<d', math.nextafter(near_it, r.choice((-math.inf, near_it, math.inf))))) + stack[1:]
        return (number, *regs, flags, mxcsr, fcw, r.randrange(8), int(self.mmx), *struct.unpack('<16Q', packed), *stack,
                at if operand else 0, r.getrandbits(16) & 0x4500, (operand or b'').ljust(PATCH, b'\x5a'),
                int(self.vex), 0, *struct.unpack('<16Q', upper))

    def undefined(self, given):
        m = self.m.split()[0]
        if m in SHIFTS or m in ('shld', 'shrd'):
            count = (given[2] & 255 if self.count_in_cl else self.imm if self.imm is not None and len(self.ops) > 1 else 1) & 31
            out = OF if count > 1 else 0
            if m in ('shl', 'sal', 'shr') and count >= self.size * 8: out |= CF
            return out
        return UNDEFINED.get(m, 0)

    def differences(self, given, one, two):
        """What is not the same after the instruction: one is the processor's, two is the converter's."""
        out = []
        ends = 'goes on', 'divide error', 'bad address', 'unknown instruction'
        if one[0] != two[0]: return [f'processor: {ends[one[0]]}, C: {ends[two[0]]}']
        if one[0]: return out
        loose = {'lahf': 0x1000}.get(self.m, 0)
        if self.x87 and 'ax' in self.names: loose = 0xffff & ~0x7d00
        for i, name in enumerate(R32):
            if (one[1 + i] ^ two[1 + i]) & ~(loose if i == 0 else 0): out.append(f'{name} {one[1 + i]:x}, not {two[1 + i]:x}')
        if wrong := (one[9] ^ two[9]) & ~self.undefined(given):
            names = ' '.join(n for n, bit in zip('cf pf zf sf df of'.split(), (CF, PF, ZF, SF, DF, OF)) if wrong & bit)
            out.append(f'{names} (flags {one[9]:x}, not {two[9]:x})')
        if not self.mmx:
            codes = 0x3800 | (0x4500 if SETS_CODES.match(self.m) else 0) | (0x200 if self.m in ('fxam', 'fprem', 'fprem1') else 0)
            if self.m in SLOW_X87: codes &= ~0x4100
            if (one[10] ^ two[10]) >> 16 & 0xf3f: out.append(f'x87 control {one[10] >> 16:x}, not {two[10] >> 16:x}')
            if (one[10] ^ two[10]) & codes: out.append(f'x87 status {one[10] & codes:x}, not {two[10] & codes:x}')
        for first, name in ((12, 'xmm'), (36, 'up')) if self.vex else ((12, 'xmm'),):  # SSE leaves the upper halves alone
            for i in range(8):
                a, b = (struct.pack('<2Q', *side[first + 2 * i:first + 2 + 2 * i]) for side in (one, two))
                if a != b and not self.same_lanes(a, b): out.append(f'{name}{i} {a[::-1].hex()}, not {b[::-1].hex()}')
        for i in range(8):
            a, b = one[28 + i], two[28 + i]
            if a == b or not self.mmx and (a == EMPTY or self.same_number(given[11], *struct.unpack('<2d', struct.pack('<2Q', a, b)))): continue
            out.append(f'mm{i} {a:x}, not {b:x}' if self.mmx else 'st%d %r, not %r' % (i, *struct.unpack('<2d', struct.pack('<2Q', a, b))))
        if one[52:] != two[52:] and not self.same_memory(given, one[52:], two[52:]):
            show = lambda changes: ' '.join(f'{ARENA + (c >> 8):x}:{c & 255:02x}' for c in changes[:20]) or 'nothing'
            out.append(f'writes {show(one[52:])}, not {show(two[52:])}')
        return out

    def same_lanes(self, a, b):
        if not MAKES_FLOATS.match(self.m): return False
        kind = 'd' if self.m.rstrip('i')[-1] == 'd' else 'f'
        if re.fullmatch(r'vf\w+(132|213|231)[ps][sd]', self.m): kind = 'd' if self.m[-1] == 'd' else 'f'
        about = 2.0 ** -10 if self.m.startswith(('rcp', 'rsqrt', 'vrcp', 'vrsqrt')) else 0
        for p, q in zip(*(struct.unpack({'f': '<4f', 'd': '<2d'}[kind], v) for v in (a, b))):
            if p != q and not (math.isnan(p) and math.isnan(q)) and not (about and abs(p - q) <= about * abs(q)): return False
            if p == q == 0 and math.copysign(1, p) != math.copysign(1, q): return False
        return True

    def same_number(self, fcw, p, q):
        if not fcw & 0x300 and not 1.2e-38 < abs(p) < 3.4e38: return True
        if math.isnan(p) or math.isnan(q): return math.isnan(p) and math.isnan(q) and (not MOVES.match(self.m) or struct.pack('<d', p) == struct.pack('<d', q))
        if math.isinf(p) or math.isinf(q): return p == q
        if p == q: return math.copysign(1, p) == math.copysign(1, q)
        return abs(p - q) <= (1e-12 if self.m in SLOW_X87 else 3e-16) * max(abs(p), abs(q)) + 1e-300

    def same_memory(self, given, one, two):
        if self.m in STATES: return self.state(given, one) == self.state(given, two)
        ends = [given[5] - 4 - ARENA, {'pushfd': 0x8c5 | DF, 'pushf': (0x8c5 | DF) << 16 | 0xffff}.get(self.m)]
        if self.x87 and self.m in ('fnstsw', 'fstsw'): ends = [given[38] - ARENA, 0x7d00]
        if ends[1] is None: return False
        values = []
        for changes in (one, two):
            memory = bytearray(starting_memory(given))
            for c in changes: memory[c >> 8] = c & 255
            values.append(struct.unpack_from('<I', memory, ends[0])[0] & (ends[1] if ends[0] == given[5] - 4 - ARENA else ends[1] | 0xffff0000))
        return values[0] == values[1]


    def state(self, given, changes):
        """What fnstenv and fnsave wrote, but for what the converter does not keep: tags, exception bits and the last instruction's place."""
        memory, at = bytearray(starting_memory(given)), given[38] - ARENA
        for c in changes: memory[c >> 8] = c & 255
        control, status = struct.unpack_from('<2I', memory, at)
        numbers = [bytes(memory[at + 28 + 10 * i:at + 38 + 10 * i]) for i in range(8)] if self.m == 'fnsave' else []
        for i, number in enumerate(numbers):
            if given[30 + i] == EMPTY: numbers[i] = b''
        return control & 0xf3f, status & 0x7f00, numbers, bytes(memory[:at]), bytes(memory[at + 108:])


ARENA_START = bytearray()


def starting_memory(given):
    memory = bytearray(ARENA_START)
    if given[38]: memory[given[38] - ARENA:given[38] - ARENA + PATCH] = given[40]
    return memory


def usable(ins, translator):
    """The test for an instruction, or None when the converter does not know it or there is nothing to compare."""
    if LEFT_OUT.fullmatch(ins.mnemonic) or ins.size > 12 or 0x67 in ins.prefix: return None  # 16-bit addresses: Rosetta has none
    known = translator.translate(ins)
    if known.problem or known.dubious or known.kind not in ('plain', 'branch'): return None
    code = bytearray(ins.bytes)
    if re.fullmatch(r'cmp[ps][sd]|vcvtps2ph', ins.mnemonic) and 'mm' in ins.op_str: code[-1] &= 7  # the other bits are reserved
    if 'gather' in ins.mnemonic:  # needs a base here, and three different registers always
        mem = ins.operands[1].mem
        if not mem.base or ins.reg_name(mem.base) == 'esp' or len({ins.reg_name(n)[3:] for n in (ins.operands[0].reg, mem.index, ins.operands[2].reg)}) < 3: return None
    for op in ins.operands:
        if op.type == x.X86_OP_REG and re.fullmatch(r'[c-gs]s', ins.reg_name(op.reg)): return None
        if op.type != x.X86_OP_MEM: continue
        if op.mem.segment and ins.reg_name(op.mem.segment) in ('fs', 'gs', 'cs'): return None
        if not op.mem.base and not op.mem.index:  # a fixed address: move it into the arena
            at = ins.disp_offset or next(i for i, b in enumerate(code) if 0xa0 <= b <= 0xa3) + 1
            code[at:at + 4] = struct.pack('<I', ARENA + 0x800)
        elif ins.reg_name(op.mem.base) == 'esp' and abs(op.mem.disp) > 0x200: return None
    if known.kind == 'branch':  # jumps over the instruction that leaves a mark
        if code[0] == 0x66: return None  # cuts the address to 16 bits
        at = next(i for i, b in enumerate(code) if b not in (0x2e, 0x3e, 0xf2))
        code = code[:at + 2] + struct.pack('<i', 7) if code[at] == 0x0f else code[:-1] + b'\x07'
    moved = next(translator.md.disasm(bytes(code), ins.address, 1))
    if ins.mnemonic[0] == 'f' and any(re.search(r'\(([67])\)', n) for n in ins.op_str.split(',')): return None  # those two places are empty
    return Test(moved, bytes(code))


def form(ins):
    """Instructions with the same form differ only in the numbers and the choice of registers."""
    parts, registers = [ins.mnemonic], []
    for op in ins.operands:
        if op.type == x.X86_OP_REG:
            name = ins.reg_name(op.reg)
            parts.append(name if op.size > 16 or name.startswith('st') else f'r{op.size}{"h" if name[-1] == "h" else ""}{"esp" * (name == "esp")}{name[0] * (name[0] in "xm")}')
            registers.append(name)
        elif op.type == x.X86_OP_MEM:
            parts.append(f'm{op.size}{bool(op.mem.base):d}{bool(op.mem.index):d}{"esp" * (ins.reg_name(op.mem.base) == "esp" if op.mem.base else 0)}')
        else: parts.append(f'i{op.size}' + (f'={op.imm & 31}' if ins.mnemonic in SHIFTS else ''))
    if len(registers) > len(set(registers)): parts.append('same')
    return tuple(parts)


def from_table(r, md):
    """Every opcode there is, with random operands: what decodes."""
    registers = lambda: r.randrange(8)
    for before, opcode, group in itertools.product((b'', b'\x66', b'\xf2', b'\xf3'), itertools.chain(
            (bytes([b]) for b in range(256) if b not in (0x0f, 0x26, 0x2e, 0x36, 0x3e, 0x64, 0x65, 0x66, 0x67, 0xf0, 0xf2, 0xf3)),
            (bytes([0x0f, b]) for b in range(256)), (bytes([0x0f, a, b]) for a in (0x38, 0x3a) for b in range(256))), range(8)):
        if before in (b'\xf2', b'\xf3') and len(opcode) == 1 and not 0xa4 <= opcode[0] <= 0xaf: continue  # they repeat, or choose another opcode
        if 0xd8 <= opcode[0] <= 0xdf:  # there each register has a meaning of its own
            for i in range(8):
                if ins := not before and next(md.disasm(opcode + bytes([0xc0 | group << 3 | i]), FIRST, 1), None): yield ins
        if opcode == b'\x0f\xc2':  # and here each number
            for rest in range(8): yield next(md.disasm(before + opcode + bytes([0xc1, rest]), FIRST, 1))
        for way in range(6):
            rest = r.getrandbits(64).to_bytes(8, 'little')
            disp = struct.pack('<i', r.randrange(-8, 8) * 16)
            mod = (bytes([0xc0 | group << 3 | registers()]), bytes([0xc0 | group << 3 | group]), bytes([0x80 | group << 3 | r.choice((0, 1, 2, 3, 5, 6, 7))]) + disp,
                   bytes([0x84 | group << 3, r.randrange(4) << 6 | r.choice((0, 1, 2, 3, 5, 6, 7)) << 3 | registers()]) + disp,
                   bytes([0x05 | group << 3]) + disp, bytes([0x84 | group << 3, 0x24]) + disp)[way]
            code = before + opcode + mod + rest
            ins = next(md.disasm(code[:15], FIRST, 1), None)
            if not ins: continue
            plain = next(md.disasm(code[len(before):15], FIRST, 1), None) if before else None
            if plain and (plain.mnemonic, plain.op_str) == (ins.mnemonic, ins.op_str): continue  # the prefix says nothing here
            yield ins


def from_vex(r, md):
    """Every VEX opcode, for both sizes of register and both of W."""
    for table, prefix, opcode, w, long in itertools.product((1, 2, 3), range(4), range(256), (0, 1), (0, 1)):
        # The instructions with a number of their own in ModRM have the same opcodes everywhere.
        groups = range(8) if (table, opcode) in ((1, 0x71), (1, 0x72), (1, 0x73), (1, 0xae), (2, 0xf3)) else (r.randrange(8),)
        for group in groups:
            disp = struct.pack('<i', r.randrange(-8, 8) * 16)
            base = lambda: r.choice((0, 1, 2, 3, 5, 6, 7))
            for mod in (bytes([0xc0 | group << 3 | r.randrange(8)]), bytes([0xc0 | group << 3 | group]), bytes([0x80 | group << 3 | base()]) + disp,
                        bytes([0x84 | group << 3, r.randrange(4) << 6 | r.randrange(8) << 3 | base()]) + disp, bytes([0x05 | group << 3]) + disp):
                other = r.choice((r.randrange(8), 0 if r.randrange(2) else group))
                start = bytes([0xc4, 7 << 5 | table, w << 7 | (~other & 15) << 3 | long << 2 | prefix, opcode])
                for number in range(32) if (table, opcode) == (1, 0xc2) and mod[0] >> 6 == 3 else (r.getrandbits(8),):
                    ins = next(md.disasm(start + mod + bytes([number]) + bytes(4), FIRST, 1), None)
                    # 32-bit code has no use for W beside a register of 32 bits, and Rosetta reads 64 there all the same.
                    if ins and not (w and (ins.mnemonic == 'vmovd' or any(o.type == x.X86_OP_REG and ins.reg_name(o.reg) in R32 for o in ins.operands) or 'si2s' in ins.mnemonic)): yield ins


def from_program(path, md):
    """One of each kind of instruction in a program's code."""
    lite, seen = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32), set()
    lite.skipdata = True
    program = convert.pefile.PE(path, fast_load=True)
    for section in program.sections:
        if not section.Characteristics & 0x20000000: continue
        data = section.get_data()
        for at, size, mnemonic, operands in lite.disasm_lite(data, 0):
            kind = (mnemonic, re.sub(r'0x[0-9a-f]+|\b\d+\b', '#', operands))
            if kind in seen: continue
            seen.add(kind)
            if ins := next(md.disasm(data[at:at + 16], FIRST, 1), None): yield ins


def choose(r, translator, programs, only, samples):
    found = collections.OrderedDict()
    for source in [from_table(r, translator.md), from_vex(r, translator.md)] + [from_program(p, translator.md) for p in programs]:
        for ins in source:
            if only and ins.mnemonic.split()[-1] not in only: continue
            same = found.setdefault(form(ins), [])
            if len(same) >= samples: continue
            if test := usable(ins, translator):
                if test.code not in [t.code for t in same]: same.append(test)
    return [test for same in found.values() for test in same]


def images(tests):
    """The tests as the processor gets them, with the code that brings registers in and out, and as the converter gets them."""
    at = lambda place: struct.pack('<I', SHARED + place)
    mmx = lambda way: b''.join(bytes([0x0f, way, 5 | i << 3]) + at(1136 + 8 * i) for i in range(8))  # movq
    start = b'\x0f\xae\x0d' + at(0)
    enter = (b'\xbc' + at(1088) + b'\x9d' + b''.join(bytes([0x8b, 5 | i << 3]) + at(1024 + 4 * i) for i in range(8)) +
             b'\xff\x25' + at(1092))  # fxrstor; mov esp, flags; popfd; mov each register; jmp [target]
    leave = (b''.join(bytes([0x89, 5 | i << 3]) + at(1056 + 4 * i) for i in range(8)) + b'\x8b\x25' + at(1096) + b'\x9c\x8f\x05' + at(1104) + b'\xfc\x0f\xae\x05' + at(512) +
             b'\xdb\xe3\x0f\xae\x15' + at(1100) + b'\xbc' + at(0x9000 - 8) + b'\xcb')  # mov each back; pushfd; fxsave; fninit; ldmxcsr; retf
    # vinsertf128 and vextractf128, for the upper halves
    upper = lambda way: b''.join(bytes([0xc4, 0xe3, 0x7d if way == 0x19 else (~i & 15) << 3 | 5, way, 5 | i << 3]) + at(1200 + 16 * i) + b'\x01' for i in range(8))
    parts = start + enter, leave, start + mmx(0x6f) + enter, mmx(0x7f) + leave, start + upper(0x18) + enter, upper(0x19) + b'\xc5\xf8\x77' + leave
    real_code = bytearray(b''.join(part.ljust(0x100, b'\xcc') for part in parts).ljust(FIRST - CODE, b'\xcc'))
    for_converter = bytearray(real_code)
    for i, test in enumerate(tests):
        code = b'\x90' + test.code + (b'\xc6\x05' + struct.pack('<I', MARK) + b'\x01' if test.jumps else b'')
        end = FIRST + i * SLOT + len(code) + 5
        real_code += (code + b'\xe9' + struct.pack('<i', CODE + (0x500 if test.vex else 0x300 if test.mmx else 0x100) - end)).ljust(SLOT, b'\xcc')
        for_converter += (code + b'\xcd\x29').ljust(SLOT, b'\xcc')
    return real_code, for_converter


def build(folder, translator, tests, compiler, interpreter):
    code, translator.image = images(tests)
    with open(f'{folder}/code.bin', 'wb') as f: f.write(code)
    translator.code, translator.known = [(FIRST, CODE + len(code))], {}
    starts = [FIRST + i * SLOT for i in range(len(tests))]
    translator.starts, translator.functions = set(starts), {}
    problems, per_file, files, written = [], 400, [], {}
    for a in starts: translator.functions[a] = translator.walk(a)
    for first in range(0, 0 if interpreter else len(starts), per_file):
        files.append(f'code_{first}.c')
        written[files[-1]] = '#include "guest.h"\n' + '\n'.join('\n'.join(convert.write_function(translator, a, problems)) for a in starts[first:first + per_file])
    convert.newer_to_c.include(written)
    files += ['newer.c'] * ('newer.c' in written)
    for name, text in written.items():
        with open(f'{folder}/{name}', 'w') as f: f.write(text)
    if problems: sys.exit(f'not translated: {problems[:3]}')
    if not interpreter: files.append('tests.c')
    with open(f'{folder}/tests.c', 'w') as f:
        f.write('#include "guest.h"\n' + ''.join(f'void sub_{a:08x}(Cpu *c);\n' for a in starts) + f'void (*const tests[])(Cpu *c)={{{",".join(f"sub_{a:08x}" for a in starts)}}};\n')
    harness, helpers = f'{HERE}/fuzz_harness.c', f'{ROOT}/convert/runtime/processor.c'
    jobs = [[compiler, '-arch', 'x86_64', '-O1', '-w', '-Wl,-pagezero_size,0x1000', harness, '-o', f'{folder}/real']]
    objects = files + [helpers, harness] + ([f'{ROOT}/convert/runtime/interpret.c'] if interpreter else [])
    jobs += [[compiler, '-arch', 'arm64', *FLAGS, *(['-DINTERPRETER'] if interpreter else []), f'-I{ROOT}/convert/runtime', '-c', os.path.join(folder, name), '-o', f'{folder}/{os.path.basename(name)}.o'] for name in objects]
    with ThreadPoolExecutor(3) as pool:
        for done in pool.map(lambda job: subprocess.run(job, capture_output=True, text=True), jobs):
            if done.returncode: sys.exit(done.stderr[-3000:])
    subprocess.run([compiler, '-arch', 'arm64', *(f'{folder}/{os.path.basename(name)}.o' for name in objects), '-o', f'{folder}/converted'], check=True)


def outputs(path):
    with open(path, 'rb') as f: data = f.read()
    at = 0
    while at < len(data):
        values = OUTPUT.unpack_from(data, at)
        at += OUTPUT.size
        yield values + struct.unpack_from(f'<{values[11]}I', data, at)
        at += 4 * values[11]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--seed', type=int, default=1)
    ap.add_argument('--trials', type=int, default=16, help='runs of each instruction (default 16)')
    ap.add_argument('--samples', type=int, default=2, help='instructions of each form (default 2)')
    ap.add_argument('--only', type=lambda s: set(s.split(',')), help='these mnemonics only')
    ap.add_argument('--interpreter', action='store_true', help='try convert/runtime/interpret.c instead of the converter')
    ap.add_argument('--keep', help='leave the code and answers in this folder')
    ap.add_argument('programs', nargs='*', help='take instructions from these too')
    a = ap.parse_args()
    if sys.platform != 'darwin' or subprocess.run(['arch', '-x86_64', '/usr/bin/true'], capture_output=True).returncode:
        print('skipped: this needs Rosetta')
        return SKIPPED
    r = random.Random(a.seed)
    ARENA_START[:] = bytes(r.getrandbits(8) for _ in range(ARENA_SIZE))
    with tempfile.TemporaryDirectory() as scratch:
        folder = a.keep or scratch
        os.makedirs(folder, exist_ok=True)
        with open(f'{scratch}/small.exe', 'wb') as f: f.write(minimal_pe())
        translator = convert.Program(f'{scratch}/small.exe')
        translator.base = CODE
        tests = choose(r, translator, a.programs, a.only, a.samples)
        build(folder, translator, tests, shutil.which('clang') or 'clang', a.interpreter)
        given = [g for i, test in enumerate(tests) for _ in range(a.trials) if (g := test.input(r, i))]
        with open(f'{folder}/inputs.bin', 'wb') as f:
            f.write(ARENA_START)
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
    print(f'{len(tests)} instructions ({len({t.m for t in tests})} names), {count} runs, {faults} at a bad address, {len(wrong)} instructions differ')
    if unknown: print('not known to Rosetta, so not compared:', ', '.join(sorted(unknown)))
    if left_out: print('not known to the interpreter:', ', '.join(sorted(left_out)))
    for i, cases in wrong.items():
        g, found = cases[0]
        print(f'  {tests[i].text} [{tests[i].code.hex()}] {len(cases)} of {ran[i]}: {"; ".join(found)}')
        print('      with ' + ' '.join(f'{n}={v:x}' for n, v in zip(R32, g[1:9])) + f' flags={g[9]:x} fcw={g[11]:x} memory {g[38]:x}: {g[40][:16].hex()}')
    return bool(wrong)


if __name__ == '__main__':
    sys.exit(main())
