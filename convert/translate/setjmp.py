"""Finds setjmp in a program that has its own: longjmp comes back to the place behind a call of it, so that must be a start.

setjmp is known by what it does, whoever compiled it: its first instructions put the caller's registers, the stack pointer and
the address it returns to in a buffer that the caller gave it, on the stack or in a register."""
from capstone import x86_const as x

KEPT = {'ebx', 'esi', 'edi', 'ebp'}
PARTS = {part: 'e' + part[0] + 'x' for part in ('al', 'ah', 'cl', 'ch', 'dl', 'dh', 'bl', 'bh')} | {part: 'e' + part for part in ('ax', 'cx', 'dx', 'bx', 'si', 'di', 'bp', 'sp')}
PLAIN = 'eax', 'ecx', 'edx', 'ebx', 'esi', 'edi', 'ebp'
# The same for 64 bits
NUMBERED = tuple(f'r{n}' for n in range(8, 16))
WIDE = *('r' + name[1:] for name in PLAIN), *NUMBERED
WIDE_KEPT = {'rbx', 'rsi', 'rdi', 'rbp', 'r12', 'r13', 'r14', 'r15'}
WIDE_PARTS = {part: 'r' + whole[1:] for part, whole in PARTS.items()} | {name: 'r' + name[1:] for name in (*PLAIN, 'esp')} \
    | {name[1:] + 'l': 'r' + name[1:] for name in ('esi', 'edi', 'ebp', 'esp')} | {name + end: name for name in NUMBERED for end in 'bwd'}
MOST = 40  # instructions to look at; Microsoft's needs 8, and 13 for 64 bits


def is_setjmp(instructions, wide=False):
    """Follows them in a straight line. A value is ('stack', n): n bytes above where the return address is, ('caller', register),
    ('word', n): what the caller left at that place of the stack, or None when nothing is known."""
    parts, keeps, stack, size = (WIDE_PARTS, WIDE_KEPT, 'rsp', 8) if wide else (PARTS, KEPT, 'esp', 4)
    registers = {r: ('caller', r) for r in (WIDE if wide else PLAIN)} | {stack: ('stack', 0)}
    pushed, buffers = {}, {}

    def place(op, raw):
        base = registers.get(raw.reg_name(op.mem.base)) if op.mem.base else None
        return None if op.mem.index or op.mem.segment or not base else (base, op.mem.disp)

    def value(op, raw):
        if op.type == x.X86_OP_REG: return registers.get(raw.reg_name(op.reg))
        if op.type != x.X86_OP_MEM or not (at := place(op, raw)) or at[0][0] != 'stack': return None
        n = at[0][1] + at[1]
        return pushed.get(n) if n < 0 else ('word', n)

    def store(op, raw, what):
        if op.type == x.X86_OP_REG:
            if (name := raw.reg_name(op.reg)) in registers: registers[name] = what
            elif name in parts: registers[parts[name]] = None
        elif at := place(op, raw):
            if at[0][0] == 'stack': pushed[at[0][1] + at[1]] = what
            elif what: buffers.setdefault(at[0], set()).add(what)

    for raw in instructions:
        name, ops, top = raw.mnemonic, raw.operands, registers[stack]
        if name in ('push', 'pop') and (not top or top[0] != 'stack'): return False
        if name == 'mov': store(ops[0], raw, value(ops[1], raw))
        elif name == 'lea':
            at = place(ops[1], raw)
            store(ops[0], raw, ('stack', at[0][1] + at[1]) if at and at[0][0] == 'stack' else None)
        elif name == 'push':
            registers[stack] = 'stack', top[1] - size
            pushed[top[1] - size] = value(ops[0], raw)
        elif name == 'pop':
            what = pushed.get(top[1]) if top[1] < 0 else ('word', top[1])
            registers[stack] = 'stack', top[1] + size
            store(ops[0], raw, what)
        elif name in ('add', 'sub') and ops[0].type == x.X86_OP_REG and ops[1].type == x.X86_OP_IMM and (old := value(ops[0], raw)) and old[0] == 'stack':
            store(ops[0], raw, ('stack', old[1] + (ops[1].imm if name == 'add' else -ops[1].imm)))
        elif name == 'call' or name.startswith(('ret', 'jmp', 'int')): return False
        elif ops and name not in ('cmp', 'test'): store(ops[0], raw, None)
        for kept in buffers.values():
            if ('word', 0) in kept and any(k[0] == 'stack' for k in kept) and len(keeps & {k[1] for k in kept if k[0] == 'caller'}) >= 3: return True
    return False
