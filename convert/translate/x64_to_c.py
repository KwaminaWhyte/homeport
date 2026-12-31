"""One x86-64 instruction to C, the 64-bit twin of x86_to_c.py. Registers, xmm registers and flags are locals of the generated
function. Instructions are read as if the image began at address 0, so an address in it is written IMAGE+rva."""
import functools, re
from capstone import x86_const as x
from avx_to_c import avx
from flags import CF, OF
from sse_to_c import sse
from vectors_to_c import vector
from x86_to_c import CC, PREFIXES, TO_FLAGS, TO_KEPT_FLAGS, Unsupported
from x87_to_c import x87

R64 = 'rax rcx rdx rbx rsp rbp rsi rdi r8 r9 r10 r11 r12 r13 r14 r15'.split()
KEPT = [*R64, *(f'{kind}{n}' for kind in ('xmm', 'up') for n in range(32)), 'df']  # what a function keeps in locals, in the order it declares them
BIT = {name: 1 << i for i, name in enumerate(KEPT)}
PLACES = {name: (name, 8, 0) for name in R64}  # a register's name: the whole register, bytes, shift
PLACES.update({old: (new, 4, 0) for old, new in zip('eax ecx edx ebx esp ebp esi edi'.split(), R64)})
PLACES.update({old: (new, 2, 0) for old, new in zip('ax cx dx bx sp bp si di'.split(), R64)})
PLACES.update({old: (new, 1, 0) for old, new in zip('al cl dl bl spl bpl sil dil'.split(), R64)})
PLACES.update({old: (new, 1, 8) for old, new in zip('ah ch dh bh'.split(), R64)})
PLACES.update({f'r{n}{end}': (f'r{n}', size, 0) for n in range(8, 16) for end, size in (('d', 4), ('w', 2), ('b', 1))})
LOOPS = {'jrcxz': '!rcx', 'jecxz': '!(uint32_t)rcx', 'loop': '--rcx', 'loope': '(--rcx && zf)', 'loopne': '(--rcx && !zf)'}
SEGMENTS = {'cs': 0x33, 'ds': 0x2b, 'es': 0x2b, 'ss': 0x2b, 'fs': 0x53, 'gs': 0x2b}
# What flags.py's table lacks: the flags each macro of guest64.h reads, and what it always sets.
MACROS64 = {'MUL64': (0, CF | OF), 'IMUL64': (0, CF | OF), 'IMUL': (0, CF | OF)}

# Which registers a piece of C uses and changes is read from its text, but these macros do not name theirs.
HIDDEN = {'rax rdx': re.compile(r'\bI?(?:MUL|DIV)\d+\(|\bRDTSC\('), 'rax rbx rcx rdx': re.compile(r'\bCPUID\(')}
WORD = re.compile(r'\b(?:(r(?:[abcd]x|[sb]p|[sd]i|8|9|1[0-5])|df)|(xmm|up)(\d+))\b')
CHANGED = re.compile(r'(?:--|\+\+|\b(?:POP|SET8|SET16)\()(\w+)|\b(\w+)(?:\.\w+(?:\[[^\]]*\])?)?(?:[-+*|&^]|<<|>>)?=(?!=)|\bREP_\w+\(([^;]*)\);')


@functools.lru_cache(None)
def registers(text):
    """The registers that a piece of C uses, and those it changes, as numbers with a bit for each of KEPT. Most pieces come many times."""
    used, changed = {m[0] for m in WORD.finditer(text)}, set()
    for before, assigned, macro in CHANGED.findall(text):
        changed.update(WORD.findall(macro) and [m[0] for m in WORD.finditer(macro)] or [before or assigned])
    for names, macro in HIDDEN.items():
        if macro.search(text):
            used.update(names.split())
            changed.update(names.split())
    if 'FLAGS' in text: used.add('df')
    return sum(BIT[n] for n in used), sum(BIT.get(n, 0) for n in changed)


def register_lines(texts):
    """Lines to write before a function with these pieces of C: how it declares, loads and stores its registers."""
    used = changed = BIT['rsp']
    for text in texts:
        uses, changes = registers(text)
        used |= uses
        changed |= changes
    names, stored = ([n for n in KEPT if BIT[n] & some] for some in (used, changed & used))
    kept = lambda n: f'c->x[{n[3:]}]' if n[0] == 'x' else f'c->up[{n[2:]}]' if n[0] == 'u' else f'c->{n}'
    whole, wide = [n for n in names if n in R64], [n for n in names if n not in R64 and n != 'df']
    return ['#undef LOCALS', '#undef LOAD_REGISTERS', '#undef SAVE_REGISTERS',
            f'#define LOCALS uint64_t {", ".join(whole)}; uint32_t cf, zf, sf, of, pr, df' + (f'; Xmm {", ".join(wide)}' if wide else ''),
            f'#define LOAD_REGISTERS ({", ".join(f"{n}={kept(n)}" for n in names)})',
            f'#define SAVE_REGISTERS ({", ".join(f"{kept(n)}={n}" for n in stored)})']


def number(value, size=8):
    value &= (1 << size * 8) - 1
    return f'0x{value:x}u' + 'll' * (value >> 32 > 0)


def address(ins, op):
    """Where the operand is, as 64 bits. AT stands for an index in an xmm register, which avx_to_c.py fills in."""
    m, parts = op.mem, []
    segment, base, index = (ins.reg_name(r) if r else '' for r in (m.segment, m.base, m.index))
    if segment == 'fs': raise Unsupported('segment')
    if base in ('rip', 'eip'):
        rva = ins.address + ins.size + m.disp  # may lie in front of the program
        return '(uint32_t)' * (base == 'eip') + f'(IMAGE{"-" if rva < 0 else "+"}0x{abs(rva):x}u)'
    for name, scale in ((base, 1), (index, m.scale)):
        if name in ('', 'riz', 'eiz'): continue
        parts.append((PLACES[name][0] if name in PLACES else 'AT') + (f'*{scale}' if scale > 1 else ''))
    if segment != 'gs' and not parts: return f'({number(m.disp)}ll)' if m.disp >> 32 == 0 else f'({number(m.disp)})'
    text = '+'.join(parts) + (f'{"-" if m.disp < 0 else "+"}0x{abs(m.disp):x}' if m.disp else '')
    if parts and 0x67 in ins.prefix: text = f'(uint32_t)({text})'  # addresses of 32 bits: only the distance, not where the segment starts
    if segment == 'gs': text = 'c->teb' + ('+' if text and text[0] not in '+-' else '') + text
    return f'({text})'


def read(ins, op, size=None):
    """The operand's value. A number is as wide as the instruction: size, or the operand's own."""
    if op.type == x.X86_OP_IMM: return number(op.imm, size or op.size)
    if op.type == x.X86_OP_MEM: return f'M{op.size * 8}({address(ins, op)})'
    name = ins.reg_name(op.reg)
    if name in PLACES:
        reg, size, shift = PLACES[name]
        return reg if size == 8 else f'(uint{size * 8}_t)' + (f'({reg}>>8)' if shift else reg)
    if name in SEGMENTS: return f'0x{SEGMENTS[name]:x}u'
    raise Unsupported('register ' + name)


def write(ins, op, value):
    if op.type == x.X86_OP_MEM: return f'M{op.size * 8}({address(ins, op)})={value};'
    name = ins.reg_name(op.reg)
    if name in ('ds', 'es', 'ss'): return f'(void)({value});'
    if name not in PLACES: raise Unsupported('register ' + name)
    reg, size, shift = PLACES[name]
    if size == 8: return f'{reg}={value};'
    if size == 4: return f'{reg}=(uint32_t)({value});'  # clears the upper half
    if shift: return f'{reg}=({reg}&~0xff00ull)|(uint32_t)(uint8_t)({value})<<8;'
    return f'SET{size * 8}({reg},{value});'


def string_op(m):
    rep, base = '', m
    for p in ('repne ', 'repe ', 'repz ', 'rep '):
        if m.startswith(p):
            rep, base = p.strip(), m[len(p):]
    kind, size = base[:-1], {'b': 1, 'w': 2, 'd': 4, 'q': 8}.get(base[-1])
    if kind not in ('movs', 'stos', 'lods', 'scas', 'cmps') or not size: return None
    step, bits = f'(df?-{size}ll:{size}ll)', size * 8
    acc = 'rax' if size == 8 else f'(uint{bits}_t)rax'
    if rep and kind == 'movs': return f'REP_MOVS({bits},rdi,rsi,rcx,df);'
    if rep and kind == 'stos': return f'REP_STOS({bits},rdi,rcx,df,{acc});'
    body = {'movs': f'M{bits}(rdi)=M{bits}(rsi); rsi+={step}; rdi+={step};',
            'stos': f'M{bits}(rdi)={acc}; rdi+={step};',
            'lods': {8: 'rax=M64(rsi);', 4: 'rax=M32(rsi);'}.get(size, f'SET{bits}(rax,M{bits}(rsi));') + f' rsi+={step};',
            'scas': f'SUB({bits},{acc},M{bits}(rdi)); rdi+={step};',
            'cmps': f'SUB({bits},M{bits}(rsi),M{bits}(rdi)); rsi+={step}; rdi+={step};'}[kind]
    if not rep: return body
    stop = {'scas': 1, 'cmps': 1}.get(kind) and (' if(zf) break;' if rep == 'repne' else ' if(!zf) break;') or ''
    return f'while(rcx){{ --rcx; {body}{stop} }}'


def bits_op(m, bits, rd, wr):
    """BMI1, BMI2 and the other newer instructions on whole registers, or None."""
    t = f'uint{bits}_t'
    if m == 'popcnt': return f'{{ {t} s={rd(1)}; cf=of=sf=0; pr=1; zf=!s; {wr(0, "(uint32_t)__builtin_popcountll(s)")} }}'
    if m == 'tzcnt': return f'{{ {t} s={rd(1)}; uint32_t r=s?(uint32_t)__builtin_ctzll(s):{bits}u; cf=!s; zf=!r; {wr(0, "r")} }}'
    if m == 'lzcnt': return f'{{ {t} s={rd(1)}; uint32_t r=s?(uint32_t)__builtin_clzll(s)-{64 - bits}u:{bits}u; cf=!s; zf=!r; {wr(0, "r")} }}'
    if m == 'andn': return f'{{ {t} r=AND({bits},~{rd(1)},{rd(2)}); {wr(0, "r")} }}'
    if m in ('blsi', 'blsr', 'blsmsk'):
        value = {'blsi': 's&(0-s)', 'blsr': 's&(s-1)', 'blsmsk': 's^(s-1)'}[m]
        return f'{{ {t} s={rd(1)}, r=LOGIC({bits},{value}); cf={"!!s" if m == "blsi" else "!s"}; {wr(0, "r")} }}'
    if m == 'bextr':
        return (f'{{ {t} s={rd(1)}; uint32_t n=(uint32_t){rd(2)}, a=n&255, k=n>>8&255; s=a<{bits}?s>>a:0; if(k<{bits}) s&=(({t})1<<k)-1; '
                f's=LOGIC({bits},s); {wr(0, "s")} }}')
    if m == 'bzhi':
        return f'{{ {t} s={rd(1)}; uint32_t n={rd(2)}&255; if(n<{bits}) s&=(({t})1<<n)-1; s=LOGIC({bits},s); cf=n>={bits}; {wr(0, "s")} }}'
    if m == 'rorx': return f'{{ {t} s={rd(1)}; uint32_t n={rd(2)}&{bits - 1}; {wr(0, f"n?s>>n|s<<({bits}-n):s")} }}'
    if m in ('shlx', 'shrx', 'sarx'):
        value = {'shlx': f'({t}){rd(1)}<<n', 'shrx': f'({t}){rd(1)}>>n', 'sarx': f'({t})((int{bits}_t){rd(1)}>>n)'}[m]
        return f'{{ uint32_t n={rd(2)}&{bits - 1}; {wr(0, value)} }}'
    if m == 'mulx':
        if bits == 64: return f'{{ unsigned __int128 p=(unsigned __int128)rdx*{rd(2)}; {wr(1, "(uint64_t)p")} {wr(0, "(uint64_t)(p>>64)")} }}'
        return f'{{ uint64_t p=(uint64_t)(uint32_t)rdx*{rd(2)}; {wr(1, "(uint32_t)p")} {wr(0, "p>>32")} }}'
    if m in ('pdep', 'pext'): return wr(0, f'guest_{m}({rd(1)},{rd(2)})')
    if m in ('adcx', 'adox'):
        flag = 'cf' if m == 'adcx' else 'of'
        return f'{{ {t} t, r; uint32_t k=__builtin_add_overflow({rd(0)},{rd(1)},&t); k|=__builtin_add_overflow(t,({t}){flag},&r); {flag}=k; {wr(0, "r")} }}'
    return None


def vector_registers(text):
    """The text of sse_to_c.py, with locals for the registers. Conversion cuts a fraction off by itself."""
    return re.sub(r'c->x\[(\d+)\]', r'xmm\1', text).replace('fpu_int(__builtin_trunc(', 'fpu_int((')


def wide_sse(ins, m, ops, name, rd, wr):
    """What SSE instructions do with whole registers of 64 bits, and with rdi."""
    size = max((o.size for o in ops if o.type == x.X86_OP_REG and ins.reg_name(o.reg) in PLACES), default=0)
    if m == 'pmovmskb' and name(1)[0] == 'x': return wr(0, f'sse_movmsk({name(1)})')
    if m == 'maskmovdqu': return f'for(int i=0;i<16;++i) {{ if({name(1)}.b[i]&128) M8(rdi+i)={name(0)}.b[i]; }}'
    if m == 'maskmovq': return f'for(int i=0;i<8;++i) {{ if({name(1)}>>(i*8+7)&1) M8(rdi+i)=(uint8_t)({name(0)}>>i*8); }}'
    if m in ('movq', 'movd') and size == 8:
        if name(0)[0] == 'x': return f'{name(0)}.q=(V2Q){{{rd(1)},0}};'
        return f'{name(0)}={rd(1)};' if name(0)[0] == 'c' else wr(0, name(1) + ('.q[0]' if name(1)[0] == 'x' else ''))
    if m in ('cvtsi2sd', 'cvtsi2ss') and ops[1].size == 8:
        lane, t = ('g', 'double') if m[-1] == 'd' else ('f', 'float')
        return f'{name(0)}.{lane}[0]=({t})(int64_t){rd(1)};'
    if size == 8 and re.fullmatch(r'cvtt?s[sd]2si', m):
        source = ('MF64' if 'sd2' in m else 'MF32') if ops[1].type == x.X86_OP_MEM else ''
        value = f'{source}({address(ins, ops[1])})' if source else f'{name(1)}.{"g" if "sd2" in m else "f"}[0]'
        whole = f'__builtin_trunc({value})' if m.startswith('cvtt') else f'sse_round(c,{value})'
        return wr(0, f'(uint64_t)fpu_int({whole},64)')
    return None


def newer_sse(ins, m, ops, name):
    """SSE4.2's string comparisons, AES, SHA and carryless multiplication. guest64.h has the functions."""
    if not re.match(r'aes|sha|pclmul|pcmp[ei]str', m): return None
    d, s = name(0), name(1)
    if s == ' ' and len(ops) > 1: s = f'MX({address(ins, ops[1])})'
    imm = ops[-1].imm & 0xff if ops and ops[-1].type == x.X86_OP_IMM else 0
    k = re.fullmatch(r'pcmp([ei])str([im])', m)
    if k:
        if imm & 1: count, lane = 8, 'w'
        else: count, lane = 16, 'b'
        cut = '' if ins.rex & 8 else '(int32_t)'
        la, lb = (f'guest_length({cut}{r},{count})' if k[1] == 'e' else f'guest_end_{lane}({v})' for r, v in (('rax', 'a'), ('rdx', 'b')))
        start = (f'{{ const Xmm a={d}, b={s}; const uint32_t la={la}, lb={lb}, r=guest_strings(a,b,la,lb,0x{imm:x}); '
                 f'cf=r!=0; zf=lb<{count}; sf=la<{count}; of=r&1; pr=1; ')
        if k[2] == 'i': return start + f'rcx=r?{"31u-(uint32_t)__builtin_clz(r)" if imm & 64 else "(uint32_t)__builtin_ctz(r)"}:{count}u; }}'
        ones = f'for(int i=0;i<{count};++i) {{ xmm0.{lane}[i]=(uint{16 // count * 8}_t)-(r>>i&1); }}'
        return start + (ones if imm & 64 else 'xmm0.q=(V2Q){r,0};') + ' }'
    if m in ('aesenc', 'aesenclast', 'aesdec', 'aesdeclast'): return f'{d}=guest_{m}({d},{s});'
    if m == 'aesimc': return f'{d}=guest_aesimc({s});'
    if m == 'aeskeygenassist': return f'{d}=guest_aeskeygenassist({s},{imm}u);'
    if m == 'sha256rnds2': return f'{d}=guest_{m}({d},{s},xmm0);'
    if m.startswith('sha'): return f'{d}=guest_{m}({d},{s}{f",{imm & 3}u" if m == "sha1rnds4" else ""});'
    if m == 'pclmulqdq': return f'{{ const Xmm s={s}; {d}=guest_pclmul({d}.q[{imm & 1}],s.q[{imm >> 4 & 1}]); }}'
    return None


def whole_vectors(ins, m, ops, name):
    """Packed instructions on two xmm registers, or one and memory, and moves of a single number."""
    if len(ops) < 2 or name(0)[0] != 'x' and name(1)[0] != 'x' or 'c' in name(0)[0] + name(1)[0]: return None
    if m in ('movss', 'movsd'):
        f, t = ('f', 'MF32') if m[-1] == 's' else ('g', 'MF64')
        if name(0) == ' ': return f'{t}({address(ins, ops[0])})={name(1)}.{f}[0];'
        if name(1) == ' ': return f'{name(0)}.{f}=(LANES16({"float" if f == "f" else "double"})){{{t}({address(ins, ops[1])})}};'
        return f'{name(0)}.{f}[0]={name(1)}.{f}[0];'
    if name(0) == ' ': return None
    imm = ops[-1].imm & 0xff if ops[-1].type == x.X86_OP_IMM else None
    text = vector(m, imm)
    if not text: return None
    if imm is not None and len(ops) == 2: return re.sub(r'\bD\b', name(0), text)
    if name(1) != ' ' and name(1) != name(0): return re.sub(r'\bs\b', name(1), re.sub(r'\bD\b', name(0), text))
    source = name(1) if name(1) != ' ' else f'MX({address(ins, ops[1])})'
    return f'{{ const Xmm s={source}; ' + re.sub(r'\bD\b', name(0), text) + ' }'


def sse_text(ins, m, ops):
    """C for the SSE or MMX instruction m with these operands, or None if it is not one."""
    def name(i):
        """An xmm register's local, or an MMX register's place."""
        n = ins.reg_name(ops[i].reg) if i < len(ops) and ops[i].type == x.X86_OP_REG else ''
        return n if n.startswith('xmm') else f'c->mm[{n[2:]}]' if n.startswith('mm') else ' '
    if not ops or all(name(i) == ' ' for i in range(len(ops))) and m[0] not in 'clms': return None
    rd, wr = (lambda i: read(ins, ops[i], ops[0].size)), (lambda i, v: write(ins, ops[i], v))
    text = (wide_sse(ins, m, ops, name, rd, wr) or newer_sse(ins, m, ops, name) or whole_vectors(ins, m, ops, name)
            or sse(ins, m, ops, lambda o: address(ins, o), rd, wr))
    return None if text is None else vector_registers(text)


def emit(ins, relocated=None):
    """C for everything except jumps, calls and returns, which the caller lays out. relocated(offset) tells which rva the
    64-bit number at that offset in the instruction stands for, if the program lists it for relocation."""
    m, ops = ins.mnemonic, ins.operands
    text = string_op(m)
    if text and 0x67 in ins.prefix: raise Unsupported('32-bit address')
    if text and not any(o.type == x.X86_OP_REG and ins.reg_name(o.reg).startswith('xmm') for o in ops): return text
    if any(p in m for p in ('prefetch', 'fence', 'endbr', 'clflush', 'clwb', 'rdssp')) or m == 'emms': return ''  # rdssp changes nothing without a shadow stack
    if m == 'pause': return 'PAUSE;'
    if m in ('rdtsc', 'cpuid'): return f'{m.upper()}();'
    if m == 'rdtscp': return 'RDTSC(); rcx=0;'
    if m == 'xgetbv': return 'rax=7; rdx=0;'
    size = ops[0].size if ops else 4
    bits = size * 8
    rd, wr = (lambda i: read(ins, ops[i], size)), (lambda i, v: write(ins, ops[i], v))
    skip = next((i for i, b in enumerate(ins.bytes) if b not in PREFIXES and b >> 4 != 4), 0)
    if ins.rex & 8 and {0x66, 0xf2} & set(ins.bytes[:skip]) and m in ('bsf', 'bsr', 'push', 'pop', 'movbe', 'movnti'):
        raise Unsupported('a prefix that REX.W overrules')  # nobody writes these, and capstone gets their size wrong
    if 0xd8 <= ins.bytes[skip] <= 0xdf:
        if ins.bytes[skip:skip + 2] == b'\xdf\xe0': return 'SET16(rax,FSW);'
        text = x87(ins.bytes[skip:], lambda: address(ins, ops[0]))
        if text is None: raise Unsupported(m)
        return text

    if ins.bytes[skip] in (0xc4, 0xc5) and m[0] == 'v':
        text = avx(ins, address, sse_text, write)
        if text is None: raise Unsupported(m)
        return text
    if (text := sse_text(ins, m, ops)) is not None: return text
    m = m.removeprefix('lock ')
    if m in ('nop', 'fwait', 'wait'): return ''
    if m in ('mov', 'movabs'):
        rva = relocated and size == 8 and ops[1].type == x.X86_OP_IMM and relocated(ins.imm_offset)
        return wr(0, rd(1) if rva in (None, False) else f'(IMAGE+0x{rva:x}u)')
    if m == 'lea': return wr(0, address(ins, ops[1]))
    if m == 'movzx': return wr(0, read(ins, ops[1]))
    if m in ('movsx', 'movsxd'): return wr(0, f'(uint{bits}_t)(int{ops[1].size * 8}_t){read(ins, ops[1])}')
    if m in ('push', 'pop', 'pushf', 'popf', 'pushfq', 'popfq') and 0x66 in ins.prefix and not ins.rex & 8:  # two bytes
        if m == 'push': return f'{{ uint16_t v=(uint16_t){read(ins, ops[0], 2)}; rsp-=2; M16(rsp)=v; }}'
        if m == 'pop': return f'{{ uint16_t v=M16(rsp); rsp+=2; {wr(0, "v")} }}'
        return 'rsp-=2; M16(rsp)=(uint16_t)FLAGS;' if m.startswith('push') else f'{{ uint32_t v=M16(rsp); rsp+=2; {TO_FLAGS} }}'
    if m == 'push': return f'{{ uint64_t v={read(ins, ops[0], 8)}; PUSH(v); }}'
    if m == 'pop': return f'{{ uint64_t v; POP(v); {wr(0, "v")} }}'
    if m == 'leave': return 'rsp=rbp; POP(rbp);'
    if m == 'enter' and not ops[1].imm: return f'{{ uint64_t v=rbp; PUSH(v); rbp=rsp; rsp-=0x{ops[0].imm & 0xffff:x}; }}'
    if m in ('pushfq', 'pushf'): return 'PUSH(FLAGS);'
    if m in ('popfq', 'popf'): return f'{{ uint32_t v; POP(v); {TO_FLAGS} {TO_KEPT_FLAGS} }}'
    if m in ('add', 'sub', 'and', 'or', 'xor', 'adc', 'sbb'): return f'{{ uint{bits}_t r={m.upper()}({bits},{rd(0)},{rd(1)}); {wr(0, "r")} }}'
    if m == 'cmp': return f'SUB({bits},{rd(0)},{rd(1)});'
    if m == 'test': return f'AND({bits},{rd(0)},{rd(1)});'
    if m in ('inc', 'dec'): return f'{{ uint32_t keep=cf; uint{bits}_t r={"ADD" if m == "inc" else "SUB"}({bits},{rd(0)},1u); cf=keep; {wr(0, "r")} }}'
    if m == 'neg': return f'{{ uint{bits}_t r=SUB({bits},0u,{rd(0)}); {wr(0, "r")} }}'
    if m == 'not': return wr(0, f'(uint{bits}_t)~{rd(0)}')
    if m in ('shl', 'sal', 'shr', 'sar', 'rol', 'ror', 'rcl', 'rcr'):
        count = read(ins, ops[1], 1) if len(ops) > 1 and ops[1].size else '0x1u'
        return f'{{ uint{bits}_t r={"SHL" if m == "sal" else m.upper()}({bits},{rd(0)},{count}); {wr(0, "r")} }}'
    if m in ('shld', 'shrd'): return f'{{ uint{bits}_t r={m.upper()}({bits},{rd(0)},{rd(1)},{read(ins, ops[2], 1)}); {wr(0, "r")} }}'
    if m == 'xchg': return f'{{ uint{bits}_t a={rd(0)}, b={rd(1)}; {wr(0, "b")} {wr(1, "a")} }}'
    if m == 'bswap' and size > 2: return wr(0, f'__builtin_bswap{bits}({rd(0)})')
    if m == 'movbe': return wr(0, f'__builtin_bswap{bits}({rd(1)})')
    if m == 'cqo': return 'rdx=(uint64_t)((int64_t)rax>>63);'
    if m == 'cdq': return 'rdx=(uint32_t)((int32_t)rax>>31);'
    if m == 'cwd': return 'SET16(rdx,(int16_t)rax>>15);'
    if m == 'cdqe': return 'rax=(uint64_t)(int32_t)rax;'
    if m == 'cwde': return 'rax=(uint32_t)(int16_t)rax;'
    if m == 'cbw': return 'SET16(rax,(int8_t)rax);'
    if m == 'imul' and len(ops) > 1:
        a, b = (rd(0), rd(1)) if len(ops) == 2 else (rd(1), rd(2))
        return f'{{ uint{bits}_t r=IMUL({bits},{a},{b}); {wr(0, "r")} }}'
    if m in ('mul', 'imul', 'div', 'idiv'): return f'{m.upper()}{bits}({rd(0)});'
    if m.startswith('set') and m[3:] in CC: return wr(0, f'({CC[m[3:]]}?1u:0u)')
    if m.startswith('cmov') and m[4:] in CC: return f'{{ uint{bits}_t v={rd(1)}; {wr(0, f"{CC[m[4:]]}?v:{rd(0)}")} }}'
    if m in ('cld', 'std', 'clc', 'stc', 'cmc'): return {'cld': 'df=0;', 'std': 'df=1;', 'clc': 'cf=0;', 'stc': 'cf=1;', 'cmc': 'cf=!cf;'}[m]
    if m in ('bt', 'bts', 'btr', 'btc'):
        change = {'bt': '', 'bts': 'v|b', 'btr': 'v&~b', 'btc': 'v^b'}[m]
        bit = f'b=(uint{bits}_t)1<<({{}}&{bits - 1})'
        if ops[0].type == x.X86_OP_REG or ops[1].type == x.X86_OP_IMM:
            return f'{{ uint{bits}_t v={rd(0)}, {bit.format(rd(1))}; cf=(v&b)!=0; {wr(0, change) if change else ""} }}'
        store = f'M{bits}(a)={change};' if change else ''  # in memory the register can point past the first word
        return (f'{{ uint{bits}_t n={rd(1)}; uint64_t a={address(ins, ops[0])}+(uint64_t)((int{bits}_t)n>>{bits.bit_length() - 1})*{size}; '
                f'uint{bits}_t v=M{bits}(a), {bit.format("n")}; cf=(v&b)!=0; {store} }}')
    if m == 'cmpxchg':
        accumulator = 'rax' if size == 8 else f'(uint{bits}_t)rax'
        load = {8: 'rax=v;', 4: 'rax=v;'}.get(size, f'SET{bits}(rax,v);')
        keep = ' ' + wr(0, 'v') if ops[0].type == x.X86_OP_REG and size == 4 else ''  # written either way, so its upper half is cleared
        return f'{{ uint{bits}_t v={rd(0)}, n={rd(1)}; SUB({bits},{accumulator},v); if(zf) {{ {wr(0, "n")} }} else {{ {load}{keep} }} }}'
    if m == 'cmpxchg8b':
        return (f'{{ uint64_t a={address(ins, ops[0])}, v=M64(a); zf=v==(rdx<<32|(uint32_t)rax); '
                'if(zf) M64(a)=rcx<<32|(uint32_t)rbx; else { rax=(uint32_t)v; rdx=v>>32; } }')
    if m == 'cmpxchg16b':
        return (f'{{ uint64_t a={address(ins, ops[0])}, v=M64(a), w=M64(a+8); zf=v==rax&&w==rdx; '
                'if(zf) { M64(a)=rbx; M64(a+8)=rcx; } else { rax=v; rdx=w; } }')
    if m == 'xadd':  # memory first: the register may be part of its address
        both = [wr(1, 'a'), wr(0, 'r')]
        return f'{{ uint{bits}_t a={rd(0)}, b={rd(1)}, r=ADD({bits},a,b); {" ".join(both[::-1] if ops[0].type == x.X86_OP_MEM else both)} }}'
    if m == 'xlatb': return 'SET8(rax,M8(rbx+(uint8_t)rax));'
    if m == 'sahf': return '{ uint32_t v=(uint32_t)rax>>8; cf=v&1; pr=(v>>2&1)?0:1; zf=v>>6&1; sf=v>>7&1; }'
    if m == 'lahf': return 'rax=(rax&~0xff00ull)|(FLAGS&0xd7u)<<8;'
    if m in ('bsf', 'bsr'):
        value = '(uint32_t)__builtin_ctzll(s)' if m == 'bsf' else '63u-(uint32_t)__builtin_clzll(s)'
        return f'{{ uint{bits}_t s={rd(1)}; zf=!s; if(s) {{ {wr(0, value)} }} }}'
    if m == 'crc32':
        kind, of = {1: ('b', 'uint8_t'), 2: ('h', 'uint16_t'), 4: ('w', 'uint32_t'), 8: ('d', 'uint64_t')}[ops[1].size]
        return wr(0, f'__builtin_arm_crc32c{kind}({"(uint32_t)" * (size == 8)}{rd(0)},({of}){read(ins, ops[1])})')
    if m in ('fxsave', 'fxrstor', 'fxsave64', 'fxrstor64'):
        return f'WHOLE(guest_{m.removesuffix("64")}64(c,{address(ins, ops[0])}{f",{int(m[-1] == chr(52))}" if "save" in m else ""}));'
    if k := re.fullmatch(r'x(save|savec|saveopt|rstor)(64)?', m):  # the parts are in edx:eax; there are none above the third
        if k[1] == 'rstor': return f'WHOLE(guest_xrstor64(c,{address(ins, ops[0])},(uint32_t)rax));'
        return f'WHOLE(guest_xsave64(c,{address(ins, ops[0])},(uint32_t)rax,{int(k[1] == "savec")}));'
    if m in ('rdrand', 'rdseed'): return f'cf=1; of=sf=zf=0; pr=1; {wr(0, f"(uint{bits}_t)guest_random64()")}'
    text = bits_op(m, bits, rd, wr)
    if text is None: raise Unsupported(m)
    return text
