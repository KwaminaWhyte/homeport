"""interpret_cases.py [--check]: writes what interpret.c does for MMX and SSE (interpret_packed.inc, interpret_packed64.inc) and for
the x87 (interpret_x87.inc).

The converter knows what these instructions do. Here each of them goes through the converter once, with registers 3 and 5 and memory
at [esi], and the text that comes out gets the interpreter's variables in their place: one and two are the numbers of the registers, at is
the address and number the number in the instruction. So both do the same thing. Run it again when sse_to_c.py, packed_to_c.py,
vectors_to_c.py, x64_to_c.py or x87_to_c.py change; --check only says whether the files are what it would write.

Left out, and so not run step by step: AVX, and what compares strings (SSE4.2), whose meaning is chosen by each bit of its number."""
import os, re, sys
from types import SimpleNamespace
import capstone
from capstone import x86_const as x
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'translate'))
import x64_to_c, x86_to_c
from sse_to_c import sse
from x87_to_c import x87

HERE = os.path.dirname(os.path.abspath(__file__))
PREFIXES = (b'', b'\x66', b'\xf2', b'\xf3')
MAPS = (b'\x0f', b'\x0f\x38', b'\x0f\x3a')
GROUPS = (0x71, 0x72, 0x73, 0xae)  # the middle register's number chooses the instruction
NUMBERED = (0x70, 0x71, 0x72, 0x73, 0xc2, 0xc4, 0xc5, 0xc6)  # a number follows, as in all of the third map
NAMES = {32: {'ebx': 'registers(c)[one]', 'ebp': 'registers(c)[two]', 'esi': 'at'}, 64: {'rbx': 'registers(c)[one]', 'rbp': 'registers(c)[two]', 'rsi': 'at'}}
NAMES[32].update({n: f'registers(c)[{i}]' for i, n in enumerate(x86_to_c.R32) if n not in NAMES[32]})
NAMES[64].update({n: f'registers(c)[{i}]' for i, n in enumerate(x64_to_c.R64) if n not in NAMES[64]})


class Number(str):
    """The number in the instruction while it is not known. Where the converter's text turns on it, it raises TypeError."""
    def __new__(cls, text='number'): return str.__new__(cls, text)
    def _with(op): return lambda self, other: Number(f'({self}{op}{int(other)})')
    __and__, __rshift__, __mul__, __add__ = _with('&'), _with('>>'), _with('*'), _with('+')
    def _no(self, *_): raise TypeError
    __bool__ = __index__ = __int__ = __lt__ = __gt__ = __le__ = __ge__ = __rsub__ = __sub__ = __eq__ = __radd__ = _no
    __hash__ = None


def text_of(ins, bits, number):
    """The converter's C, or None. number stands for the instruction's own, if it has one."""
    ops = [SimpleNamespace(type=o.type, reg=o.reg, mem=o.mem, size=o.size, imm=o.imm) for o in ins.operands]
    if number is not None and ops: ops[-1].imm = number
    own = SimpleNamespace(mnemonic=ins.mnemonic, operands=ops, reg_name=ins.reg_name, prefix=ins.prefix, bytes=ins.bytes, rex=ins.rex, address=0, size=ins.size)
    m = ins.mnemonic
    try:
        if bits == 32: return sse(own, m, ops, lambda o: x86_to_c.address(own, o), lambda i: x86_to_c.read(own, ops[i]), lambda i, v: x86_to_c.write(own, ops[i], v))
        try: text = x64_to_c.sse_text(own, m, ops)
        except TypeError: text = 'shufflevector number'
        if text and 'shufflevector' in text and 'number' in text:  # its places cannot wait for the number: lane by lane, then
            text = sse(own, m, ops, lambda o: x64_to_c.address(own, o), lambda i: x64_to_c.read(own, ops[i], ops[0].size), lambda i, v: x64_to_c.write(own, ops[i], v))
        return text and re.sub(r'(\(number[^,;]*\))u\b', r'\1', text)
    except x86_to_c.Unsupported: return None


def own_names(text, bits):
    text = re.sub(r'\bxmm(\d+)\b', r'c->x[\1]', text)
    for old, new in (('c->x[3]', 'c->x[one]'), ('c->x[5]', 'c->x[two]'), ('c->mm[3]', 'c->mm[one&7]'), ('c->mm[5]', 'c->mm[two&7]')): text = text.replace(old, new)
    return re.sub(r'\b[er][a-ds][xpi]\b', lambda k: NAMES[bits].get(k[0], k[0]), text)


def body(md, code, bits):
    """The lines for one instruction, or None: code without the number that may follow it."""
    numbered = lambda n: next(md.disasm(code + bytes([n]), 0, 1), None)
    ins = numbered(0)
    if not ins or ins.mnemonic[0] == 'v' or re.search(r'nop|prefetch', ins.mnemonic): return None
    if re.match(r'cmp\w*[ps][sd]$', ins.mnemonic):  # each number has a name of its own
        return choices({n: text_of(numbered(n), bits, None) for n in range(8)}, bits, '&7')
    if not (ins.operands and ins.operands[-1].type == x.X86_OP_IMM):
        if ins.size != len(code): return None
        text = text_of(ins, bits, None)
        return None if text is None else own_names(text, bits)
    try:
        text = text_of(ins, bits, Number())
        if text is not None: return own_names(text, bits)
    except TypeError: pass
    return choices({n: text_of(ins, bits, n) for n in range(256)}, bits)


def choices(texts, bits, part=''):
    same = {}
    for n, text in texts.items(): same.setdefault(text, []).append(n)
    if None in same or len(same) > 70: return None
    most = max(same, key=lambda t: len(same[t]))
    cases = ' '.join(' '.join(f'case {n}:' for n in numbers) + f' {own_names(text, bits)} break;' for text, numbers in same.items() if text != most)
    return f'switch (number{part}) {{ {cases} default: {own_names(most, bits)} }}'


def forms(md, bits, before, opcode, group):
    """What to do with a register and with memory; for 64 bits also with REX.W."""
    middle, tail = 3 if group is None else group, b''
    def one(rex, mode):
        return body(md, before + rex + opcode + bytes([mode << 6 | middle << 3 | (5 if mode == 3 else 6)]), bits)
    out = []
    for mode in (3, 0):
        text = one(b'', mode)
        wide = one(b'\x48', mode) if bits == 64 and text is not None else text
        out.append(text if wide == text else None if None in (text, wide) else f'if (s->size == 8) {{ {wide} }} else {{ {text} }}')
    return out


def cases(bits):
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64 if bits == 64 else capstone.CS_MODE_32)
    md.detail = True
    lines = [f'/* Written by interpret_cases.py. */']
    def both(texts):
        if texts == [None, None]: return None
        whole = [('return false;' if t is None else t) for t in texts]
        return whole[0] if whole[0] == whole[1] else f'if (two >= 0) {{ {whole[0]} }} else {{ {whole[1]} }}'
    for m, first in enumerate(MAPS):
        for p, before in enumerate(PREFIXES):
            for code in range(256):
                if first == b'\x0f' and code in (0x38, 0x3a): continue
                opcode = first + bytes([code])
                if m == 0 and code in GROUPS:
                    parts = [both(forms(md, bits, before, opcode, g)) for g in range(8)]
                    if not any(t is not None for t in parts): continue
                    text = 'switch (m >> 3 & 7) { ' + ' '.join(f'case {g}: {t} break;' for g, t in enumerate(parts) if t is not None) + ' default: return false; }'
                else:
                    text = both(forms(md, bits, before, opcode, None))
                    if text is None: continue
                lines.append(f'case 0x{m << 10 | p << 8 | code:x}: {text} break;')
    return '\n'.join(lines) + '\n'


def x87_cases():
    lines = ['/* Written by interpret_cases.py. */']
    for op in range(0xd8, 0xe0):
        for group in range(8):
            memory = x87(bytes([op, group << 3 | 6]), lambda: 'at')
            texts = {i: x87(bytes([op, 0xc0 | group << 3 | i]), None) for i in range(8) if (op, group, i) != (0xdf, 4, 0)}  # fnstsw ax: by hand
            any_place = texts[5] and texts[5].replace('ST(5)', 'ST(two)')
            if texts == {i: any_place and any_place.replace('ST(two)', f'ST({i})') for i in range(8)}: places = any_place
            else: places = 'switch (two) { ' + ' '.join(f'case {i}: {t} break;' for i, t in texts.items() if t is not None) + ' default: return false; }'
            if memory is None and not any(t is not None for t in texts.values()): continue
            one, other = ('return false;' if t is None else t for t in (places, memory))
            lines.append(f'case 0x{(op & 7) << 3 | group:x}: if (two >= 0) {{ {one} }} else {{ {other} }} break;')
    return '\n'.join(lines) + '\n'


def main():
    stale = False
    for name, make in (('interpret_packed.inc', lambda: cases(32)), ('interpret_packed64.inc', lambda: cases(64)), ('interpret_x87.inc', x87_cases)):
        text, path = make(), os.path.join(HERE, name)
        before = open(path).read() if os.path.exists(path) else ''
        print(f'{name}: {text.count(chr(10)) - 1} instructions')
        if text == before: continue
        if '--check' in sys.argv: stale = True; print(f'{name} is not what the converter does now')
        else:
            with open(path, 'w') as f: f.write(text)
    if stale: sys.exit('Run convert/runtime/interpret_cases.py and check the files in.')


if __name__ == '__main__': main()
