"""One x86 instruction to C. Registers and flags are locals of the generated function."""
from capstone import x86_const as x
from sse_to_c import sse
from x87_to_c import x87

R32 = 'eax ecx edx ebx esp ebp esi edi'.split()
R16 = dict(zip('ax cx dx bx sp bp si di'.split(), R32))
R8 = {'al': ('eax', 0), 'cl': ('ecx', 0), 'dl': ('edx', 0), 'bl': ('ebx', 0),
      'ah': ('eax', 8), 'ch': ('ecx', 8), 'dh': ('edx', 8), 'bh': ('ebx', 8)}
CC = {'o': 'of', 'no': '!of', 'b': 'cf', 'ae': '!cf', 'e': 'zf', 'ne': '!zf', 'be': '(cf|zf)', 'a': '!(cf|zf)',
      's': 'sf', 'ns': '!sf', 'p': 'PF', 'np': '!PF', 'l': '(sf!=of)', 'ge': '(sf==of)', 'le': '(zf|(sf!=of))', 'g': '!(zf|(sf!=of))'}
TO_FLAGS = 'cf=v&1; pr=(v>>2&1)?0:1; zf=v>>6&1; sf=v>>7&1; df=v>>10&1; of=v>>11&1;'
TO_KEPT_FLAGS = 'c->kept_flags=v&0x240000;'  # AC and ID: only popfd and popfq reach them
LOOPS = {'jecxz': '!ecx', 'jcxz': '!(ecx&0xffff)', 'loop': '--ecx', 'loope': '(--ecx && zf)', 'loopne': '(--ecx && !zf)'}


PREFIXES = {0x26, 0x2e, 0x36, 0x3e, 0x64, 0x65, 0x66, 0x67, 0xf0, 0xf2, 0xf3, 0x9b}


class Unsupported(Exception):
    pass


# What 32-bit Windows programs find in the segment registers. They all reach the same memory, so changing one does nothing.
SEGMENTS = {'cs': 0x23, 'ds': 0x2b, 'es': 0x2b, 'ss': 0x2b, 'fs': 0x53, 'gs': 0x2b}


def mask(size):
    return {1: '0xffu', 2: '0xffffu', 4: '0xffffffffu'}[size]


def address(ins, op):
    m, parts = op.mem, []
    if m.segment == x.X86_REG_FS:
        parts.append('TEB')
    elif m.segment not in (0, x.X86_REG_DS, x.X86_REG_SS, x.X86_REG_ES, x.X86_REG_CS):
        raise Unsupported('segment')
    if m.base:
        parts.append(ins.reg_name(m.base))
    if m.index:
        parts.append(f'{ins.reg_name(m.index)}*{m.scale}u')
    if m.disp or not parts:
        parts.append(f'0x{m.disp & 0xffffffff:x}u')
    if any(p.split('*')[0] not in R32 and not p.startswith(('0x', 'TEB')) for p in parts):
        raise Unsupported('16-bit address')
    return '(uint32_t)(' + '+'.join(parts) + ')'


def read(ins, op):
    if op.type == x.X86_OP_IMM:
        return f'0x{op.imm & (1 << op.size * 8) - 1:x}u'
    if op.type == x.X86_OP_MEM:
        return f'M{op.size * 8}({address(ins, op)})'
    name = ins.reg_name(op.reg)
    if name in R32:
        return name
    if name in R16:
        return f'(uint16_t){R16[name]}'
    if name in R8:
        reg, shift = R8[name]
        return f'(uint8_t)({reg}>>{shift})'
    if name in SEGMENTS:
        return f'0x{SEGMENTS[name]:x}u'
    raise Unsupported('register ' + name)


def write(ins, op, value):
    if op.type == x.X86_OP_MEM:
        return f'M{op.size * 8}({address(ins, op)})={value};'
    name = ins.reg_name(op.reg)
    if name in R32:
        return f'{name}={value};'
    if name in R16:
        return f'{R16[name]}=({R16[name]}&0xffff0000u)|(uint16_t)({value});'
    if name in ('ds', 'es', 'ss'):
        return f'(void)({value});'
    if name in R8:
        reg, shift = R8[name]
        return f'{reg}=({reg}&0x{0xffffffff ^ 0xff << shift:x}u)|(uint32_t)(uint8_t)({value})<<{shift};'
    raise Unsupported('register ' + name)


def string_op(m):
    rep, base = '', m
    for p in ('repne ', 'repe ', 'repz ', 'rep '):
        if m.startswith(p):
            rep, base = p.strip(), m[len(p):]
    kind, size = base[:-1], {'b': 1, 'w': 2, 'd': 4}.get(base[-1])
    if kind not in ('movs', 'stos', 'lods', 'scas', 'cmps') or not size:
        return None
    step, bits, acc = f'(df?-{size}:{size})', size * 8, {1: '(uint8_t)eax', 2: '(uint16_t)eax', 4: 'eax'}[size]
    body = {'movs': f'M{bits}(edi)=M{bits}(esi); esi+={step}; edi+={step};',
            'stos': f'M{bits}(edi)={acc}; edi+={step};',
            'lods': (f'eax=M32(esi);' if size == 4 else f'eax=(eax&~{mask(size)})|M{bits}(esi);') + f' esi+={step};',
            'scas': f'SUB({bits},{acc},M{bits}(edi)); edi+={step};',
            'cmps': f'SUB({bits},M{bits}(esi),M{bits}(edi)); esi+={step}; edi+={step};'}[kind]
    if not rep:
        return body
    stop = {'scas': 1, 'cmps': 1}.get(kind) and (' if(zf) break;' if rep == 'repne' else ' if(!zf) break;') or ''
    return f'while(ecx){{ --ecx; {body}{stop} }}'


def emit(ins):
    """C for everything except jumps, calls and returns, which the caller lays out."""
    m, ops = ins.mnemonic, ins.operands
    text = string_op(m)
    if text and 0x67 in ins.prefix: raise Unsupported('16-bit address')
    if text and not any(ins.reg_name(o.reg).startswith('xmm') for o in ops if o.type == x.X86_OP_REG):
        return text
    if any(p in m for p in ('prefetch', 'fence', 'endbr', 'rdssp')) or m == 'emms': return ''  # rdssp changes nothing without a shadow stack
    if m == 'pause': return 'PAUSE;'
    if m in ('rdtsc', 'cpuid'): return f'{m.upper()}();'
    skip = next((i for i, b in enumerate(ins.bytes) if b not in PREFIXES), 0)
    if 0xd8 <= ins.bytes[skip] <= 0xdf:
        text = x87(ins.bytes[skip:], lambda: address(ins, ops[0]))
        if text is None: raise Unsupported(m)
        return text
    text = sse(ins, m, ops, lambda o: address(ins, o), lambda i: read(ins, ops[i]), lambda i, v: write(ins, ops[i], v))
    if text is not None: return text
    size = ops[0].size if ops else 4
    bits = size * 8
    rd, wr = (lambda i: read(ins, ops[i])), (lambda i, v: write(ins, ops[i], v))
    m = m.removeprefix('lock ')
    if m in ('nop', 'fwait', 'wait'): return ''
    if m == 'mov' and size == 4 and ops[0].type == x.X86_OP_MEM and ins.reg_name(ops[0].mem.base) == 'ebp' and ops[0].mem.disp == -4:
        return f'MV32({address(ins, ops[0])})={rd(1)};'  # where compilers keep which try block they are in
    if m == 'mov': return wr(0, rd(1))
    if m == 'lea': return wr(0, address(ins, ops[1]))
    if m == 'movzx': return wr(0, rd(1))
    if m == 'movsx': return wr(0, f'(uint32_t)(int32_t)(int{ops[1].size * 8}_t){rd(1)}')
    if 0x66 in ins.prefix and m in ('push', 'pop', 'pushf', 'popf'):  # two bytes
        if m == 'push': return f'{{ uint32_t v={rd(0)}; esp-=2; M16(esp)=(uint16_t){"(int8_t)" if size == 1 else ""}v; }}'
        if m == 'pushf': return 'esp-=2; M16(esp)=(uint16_t)FLAGS;'
        return '{ uint32_t v=M16(esp); esp+=2; ' + (wr(0, 'v') if m == 'pop' else TO_FLAGS) + ' }'
    if m == 'push': return f'{{ uint32_t v={rd(0)}; PUSH({"(uint32_t)(int32_t)(int8_t)v" if ops[0].size == 1 else "v"}); }}'
    if m == 'pop': return f'{{ uint32_t v; POP(v); {wr(0, "v")} }}'
    if m == 'leave': return 'esp=ebp; POP(ebp);'
    if m in ('add', 'sub', 'and', 'or', 'xor', 'adc', 'sbb'): return f'{{ uint{bits}_t r={m.upper()}({bits},{rd(0)},{rd(1)}); {wr(0, "r")} }}'
    if m == 'cmp': return f'SUB({bits},{rd(0)},{rd(1)});'
    if m == 'test': return f'AND({bits},{rd(0)},{rd(1)});'
    if m in ('inc', 'dec'): return f'{{ uint32_t keep=cf; uint{bits}_t r={"ADD" if m == "inc" else "SUB"}({bits},{rd(0)},1u); cf=keep; {wr(0, "r")} }}'
    if m == 'neg': return f'{{ uint{bits}_t r=SUB({bits},0u,{rd(0)}); {wr(0, "r")} }}'
    if m == 'not': return wr(0, f'(uint{bits}_t)~{rd(0)}')
    if m in ('shl', 'sal', 'shr', 'sar', 'rol', 'ror', 'rcl', 'rcr'):
        count = rd(1) if len(ops) > 1 and ops[1].size else '1u'  # capstone gives rcl and rcr by 1 an operand with no size
        return f'{{ uint{bits}_t r={"SHL" if m == "sal" else m.upper()}({bits},{rd(0)},{count}); {wr(0, "r")} }}'
    if m in ('shld', 'shrd') and size == 4: return f'{{ uint32_t r={m.upper()}({rd(0)},{rd(1)},{rd(2)}); {wr(0, "r")} }}'
    if m == 'xchg': return f'{{ uint{bits}_t a={rd(0)}, b={rd(1)}; {wr(0, "b")} {wr(1, "a")} }}'
    if m == 'bswap': return wr(0, f'__builtin_bswap32({rd(0)})')
    if m == 'cdq': return 'edx=(uint32_t)((int32_t)eax>>31);'
    if m == 'cwde': return 'eax=(uint32_t)(int32_t)(int16_t)eax;'
    if m == 'cbw': return 'eax=(eax&0xffff0000u)|(uint16_t)(int16_t)(int8_t)eax;'
    if m == 'cwd': return 'edx=(edx&0xffff0000u)|(uint16_t)((int16_t)eax>>15);'
    if m == 'imul' and len(ops) > 1:
        a, b = (rd(0), rd(1)) if len(ops) == 2 else (rd(1), rd(2))
        return f'{{ int64_t p=(int64_t)(int{bits}_t){a}*(int{bits}_t){b}; cf=of=(p!=(int{bits}_t)p); {wr(0, f"(uint{bits}_t)p")} }}'
    if m in ('mul', 'imul', 'div', 'idiv') and size in (1, 2, 4): return f'{m.upper()}{bits}({rd(0)});'
    if m.startswith('set') and m[3:] in CC: return wr(0, f'({CC[m[3:]]}?1u:0u)')
    if m.startswith('cmov') and m[4:] in CC: return f'if({CC[m[4:]]}) {{ {wr(0, rd(1))} }}'
    if m in ('cld', 'std', 'clc', 'stc', 'cmc'): return {'cld': 'df=0;', 'std': 'df=1;', 'clc': 'cf=0;', 'stc': 'cf=1;', 'cmc': 'cf=!cf;'}[m]
    if m == 'enter' and not ops[1].imm: return f'{{ uint32_t v=ebp; PUSH(v); ebp=esp; esp-=0x{ops[0].imm & 0xffff:x}u; }}'
    if m == 'tzcnt' and size == 4: return f'{{ uint32_t s={rd(1)}, r=s?(uint32_t)__builtin_ctz(s):32u; cf=!s; zf=!r; {wr(0, "r")} }}'
    if m == 'popcnt' and size == 4: return f'{{ uint32_t s={rd(1)}; cf=of=sf=0; pr=1; zf=!s; {wr(0, "(uint32_t)__builtin_popcount(s)")} }}'
    if m in ('pushfd', 'pushf'): return 'PUSH(FLAGS);'
    if m in ('popfd', 'popf'): return f'{{ uint32_t v; POP(v); {TO_FLAGS} {TO_KEPT_FLAGS} }}'
    if m == 'pushal': return '{ uint32_t s=esp; PUSH(eax); PUSH(ecx); PUSH(edx); PUSH(ebx); PUSH(s); PUSH(ebp); PUSH(esi); PUSH(edi); }'
    if m == 'popal': return '{ uint32_t s; POP(edi); POP(esi); POP(ebp); POP(s); POP(ebx); POP(edx); POP(ecx); POP(eax); (void)s; }'
    if m == 'pushaw': return '{ uint32_t s=esp, r[8]={eax,ecx,edx,ebx,s,ebp,esi,edi}; for(int i=0;i<8;++i){esp-=2; M16(esp)=(uint16_t)r[i];} }'
    if m == 'popaw': return '{ uint32_t r[8]; for(int i=7;i>=0;--i){r[i]=M16(esp); esp+=2;} eax=(eax&0xffff0000u)|(uint16_t)r[0]; ecx=(ecx&0xffff0000u)|(uint16_t)r[1]; edx=(edx&0xffff0000u)|(uint16_t)r[2]; ebx=(ebx&0xffff0000u)|(uint16_t)r[3]; ebp=(ebp&0xffff0000u)|(uint16_t)r[5]; esi=(esi&0xffff0000u)|(uint16_t)r[6]; edi=(edi&0xffff0000u)|(uint16_t)r[7]; }'
    if m in ('bt', 'bts', 'btr', 'btc') and (ops[0].type == x.X86_OP_REG or ops[1].type == x.X86_OP_IMM):
        change = {'bt': '', 'bts': 'v|b', 'btr': 'v&~b', 'btc': 'v^b'}[m]
        return f'{{ uint{bits}_t v={rd(0)}, b=(uint{bits}_t)(1u<<({rd(1)}&{bits - 1})); cf=(v&b)!=0; {wr(0, change) if change else ""} }}'
    if m in ('bt', 'bts', 'btr', 'btc') and size == 4:  # in memory the register can point past the first word
        change = {'bt': '', 'bts': 'M32(a)|=b;', 'btr': 'M32(a)&=~b;', 'btc': 'M32(a)^=b;'}[m]
        return f'{{ uint32_t n={rd(1)}, a={address(ins, ops[0])}+(uint32_t)((int32_t)n>>5)*4u, b=1u<<(n&31); cf=(M32(a)&b)!=0; {change} }}'
    if m == 'cmpxchg':
        accumulator = {1: '(uint8_t)eax', 2: '(uint16_t)eax', 4: 'eax'}[size]
        load = {1: 'eax=(eax&~0xffu)|v;', 2: 'eax=(eax&~0xffffu)|v;', 4: 'eax=v;'}[size]
        return f'{{ uint{bits}_t v={rd(0)}, n={rd(1)}; SUB({bits},{accumulator},v); if(zf) {{ {wr(0, "n")} }} else {{ {load} }} }}'
    if m == 'cmpxchg8b':
        a = address(ins, ops[0])
        return f'{{ uint64_t v=M64({a}); zf=v==((uint64_t)edx<<32|eax); if(zf) M64({a})=(uint64_t)ecx<<32|ebx; else {{ eax=(uint32_t)v; edx=(uint32_t)(v>>32); }} }}'
    if m == 'xadd':  # memory first: the register may be part of its address
        both = [wr(1, 'a'), wr(0, 'r')]
        return f'{{ uint{bits}_t a={rd(0)}, b={rd(1)}, r=ADD({bits},a,b); {" ".join(both[::-1] if ops[0].type == x.X86_OP_MEM else both)} }}'
    if m == 'xlatb': return 'eax=(eax&~0xffu)|M8(ebx+(uint8_t)eax);'
    if m == 'sahf': return '{ uint32_t v=eax>>8; cf=v&1; pr=(v>>2&1)?0:1; zf=v>>6&1; sf=v>>7&1; }'
    if m == 'lahf': return 'eax=(eax&0xffff00ffu)|(FLAGS&0xd7u)<<8;'
    if m in ('bsf', 'bsr') and size == 4:
        return f'{{ uint32_t s={rd(1)}; zf=!s; if(s) {{ {wr(0, "(uint32_t)__builtin_ctz(s)" if m == "bsf" else "31u-(uint32_t)__builtin_clz(s)")} }} }}'
    import newer_to_c   # which needs this file
    return newer_to_c.newer(ins)
