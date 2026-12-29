"""AVX, AVX2, FMA and half precision to C, for 64-bit programs. A 32-byte register is two halves: xmm0, the same local that SSE
uses, and up0. Nearly every instruction does to each half what its SSE namesake does to an xmm register, so its C is made by the
code for that, for registers named low and high (the destination) and from and from2 (the last source).

Every VEX instruction with an xmm register for destination clears the upper half; SSE instructions leave it alone."""
import re
from capstone import x86_const as x
from packed_to_c import each

LOW, FROM, HIGH, FROM2 = 'xmm90', 'xmm91', 'xmm92', 'xmm93'
NAMES = {LOW: 'low', FROM: 'from', HIGH: 'high', FROM2: 'from2'}
ONLY_READ = re.compile(r'u?comis[sd]|maskmovdqu|ptest|pcmp[ei]str[im]')
UNORDERED = '((a.{f}!=a.{f})|(b.{f}!=b.{f}))'
# The 16 ways to compare; 16 more differ only in when they raise an exception.
COMPARE = ('a.{f}==b.{f}', 'a.{f}<b.{f}', 'a.{f}<=b.{f}', UNORDERED, 'a.{f}!=b.{f}', '~(a.{f}<b.{f})', '~(a.{f}<=b.{f})', '~' + UNORDERED,
           '(a.{f}==b.{f})|' + UNORDERED, '~(a.{f}>=b.{f})', '~(a.{f}>b.{f})', 'a.{f}!=a.{f}&a.{f}==a.{f}', '(a.{f}<b.{f})|(a.{f}>b.{f})',
           'a.{f}>=b.{f}', 'a.{f}>b.{f}', '(a.{f}==a.{f})|(a.{f}!=a.{f})')
KINDS = {'s': ('f', 'd', 32, 4, 'float', 'MF32'), 'd': ('g', 'q', 64, 2, 'double', 'MF64')}
SIZES = {'b': 8, 'w': 16, 'd': 32, 'q': 64}


class Op:
    """An operand that the instruction does not have itself."""
    def __init__(self, reg=None, imm=None, size=16):
        self.type, self.reg, self.imm, self.size = x.X86_OP_REG if reg else x.X86_OP_IMM, reg, imm, size


class Renamed:
    """The instruction, where made-up operands know their names."""
    def __init__(self, ins): self.ins = ins
    def __getattr__(self, name): return getattr(self.ins, name)
    def reg_name(self, reg): return reg if isinstance(reg, str) else self.ins.reg_name(reg)


def finish(text):
    return re.sub(r'xmm9[0-3]', lambda k: NAMES[k[0]], text)


def avx(ins, address, sse_text, write):
    """C for the instruction, or None. sse_text(ins, name, operands) writes the SSE instruction of that name."""
    m, ops = ins.mnemonic[1:], ins.operands
    if m == 'zeroupper': return ' '.join(f'up{i}=(Xmm){{0}};' for i in range(16))
    if m == 'zeroall': return ' '.join(f'xmm{i}=up{i}=(Xmm){{0}};' for i in range(16))
    if m in ('ldmxcsr', 'stmxcsr'): return sse_text(ins, m, ops)
    names = [ins.reg_name(o.reg) if o.type == x.X86_OP_REG else '' for o in ops]
    number = [n[3:] if n[1:3] == 'mm' else None for n in names]
    imm = ops[-1].imm & 0xff if ops[-1].type == x.X86_OP_IMM else None
    wide = any(n.startswith('ymm') for n in names) or any(o.type == x.X86_OP_MEM and o.size == 32 for o in ops)
    values = [i for i in range(len(ops)) if i and (number[i] is not None or ops[i].type == x.X86_OP_MEM)]  # the sources
    place = lambda i, more=0: address(ins, ops[i]) + (f'+{more}' if more else '')

    def low(i): return f'xmm{number[i]}' if number[i] is not None else f'MX({place(i)})'
    def high(i): return f'up{number[i]}' if number[i] is not None else f'MX({place(i, 16)})'
    def put(first, second=None): return f'xmm{number[0]}={first}; up{number[0]}={second or "(Xmm){0}"};'

    if number[0] is not None:
        for own in (moves, compares, shuffles, broadcasts, masked, fused, half_precision):
            if text := own(ins, m, ops, number, imm, wide, low, high, put, place): return text
    elif text := stores(ins, m, ops, number, imm, wide, place, write): return text

    renamed = Renamed(ins)
    numbers = lambda v: [Op(imm=v, size=1)] if v is not None else []

    if m in ('ptest', 'testps', 'testpd'):
        signs = {'ptest': '', 'testps': '&0x8000000080000000ull', 'testpd': '&(1ull<<63)'}[m]
        halves = [('xmm' + number[0], low(1))] + [('up' + number[0], high(1))] * wide
        loads = ' '.join(f'const Xmm a{i}={a}, b{i}={b};' for i, (a, b) in enumerate(halves))
        both = lambda no: '|'.join(f'({no}a{i}.q[{j}]&b{i}.q[{j}])' for i in range(len(halves)) for j in (0, 1))
        return f'{{ {loads} zf=!(({both("")}){signs}); cf=!(({both("~")}){signs}); of=sf=0; pr=1; }}'
    if wide and m in ('movmskps', 'movmskpd', 'pmovmskb'):
        n = {'movmskps': 4, 'movmskpd': 2, 'pmovmskb': 16}[m]
        bits = {4: 'v|=xmmN.d[i]>>31<<i; v|=upN.d[i]>>31<<(i+4);', 2: 'v|=(uint32_t)(xmmN.q[i]>>63)<<i; v|=(uint32_t)(upN.q[i]>>63)<<(i+2);'}
        value = f'uint32_t v=sse_movmsk(xmm{number[1]})|sse_movmsk(up{number[1]})<<16;' if n == 16 else 'uint32_t v=0; ' + each(n, bits[n].replace('N', number[1]))
        return f'{{ {value} {write(ins, ops[0], "v")} }}'
    if number[0] is None or not wide and ONLY_READ.fullmatch(m):  # nothing to clear
        if wide: return None
        text = sse_text(ins, m, ops)
        return text + f' up0=(Xmm){{0}};' if text and m.endswith('strm') else text

    if wide and (k := re.fullmatch(r'cvtt?pd2(ps|dq)', m)):  # four numbers become half as long
        halves = [sse_text(renamed, m, [Op(d), Op(s)]) for d, s in ((LOW, FROM), (HIGH, FROM2))]
        if None in halves: return None
        return finish(f'{{ const Xmm {FROM}={low(1)}, {FROM2}={high(1)}; Xmm {LOW}={{{{0}}}}, {HIGH}={{{{0}}}}; {halves[0]} {halves[1]} '
                      f'{LOW}.q[1]={HIGH}.q[0]; {put(LOW)} }}')
    if wide and (k := re.fullmatch(r'pmov([sz])x([bwd])([wdq])|cvt(ps|dq)2pd', m)):  # half as many become longer
        size = 32 * SIZES[k[2]] // SIZES[k[3]] if k[2] else 16  # bytes read
        if number[1] is not None: loads = f'const Xmm {FROM}=xmm{number[1]}, {FROM2}={{.q={{{FROM}.q[{int(size == 16)}]{f">>{size * 4}" if size < 16 else ""}}}}};'
        else: loads = f'const Xmm {FROM}={{.q={{M{size * 4}({place(1)})}}}}, {FROM2}={{.q={{M{size * 4}({place(1, size // 2)})}}}};'
        halves = [sse_text(renamed, m, [Op(d), Op(s)]) for d, s in ((LOW, FROM), (HIGH, FROM2))]
        return finish(f'{{ {loads} Xmm {LOW}, {HIGH}; {halves[0]} {halves[1]} {put(LOW, HIGH)} }}') if None not in halves else None

    mask = number[3] if m in ('pblendvb', 'blendvps', 'blendvpd') and len(ops) == 4 else None
    general = next((o for i, o in enumerate(ops) if i and o.type == x.X86_OP_REG and number[i] is None), None)  # a whole register
    vectors = values[:2]
    shift = re.fullmatch(r'ps(rl|ll|ra)(w|d|q|dq)', m) and imm is not None
    two = len(vectors) + (general is not None) == 2
    # The destination starts as the first of two sources, which SSE writes over; or as what is shifted.
    first = vectors[0] if two or shift else None
    last = None if shift or general else vectors[-1]

    def half(into, source, v, masks):
        text = sse_text(renamed, m, [Op(into)] + [source] * (not shift) + numbers(v))
        return re.sub(r'\bxmm0\b', masks + mask, text) if text and mask is not None else text
    if not wide:
        in_register = last is not None and number[last] is not None
        text = half(LOW, general or (Op(FROM) if in_register else ops[last] if last is not None else None), imm, 'xmm')
        load = f'const Xmm {FROM}={low(last)}; ' if in_register else ''
        return text and finish(f'{{ {load}Xmm {LOW}={low(first) if first else "{{0}}"}; {text} {put(LOW)} }}')
    if general is not None: return None
    upper = {'shufpd': 2, 'blendpd': 2, 'blendps': 4, 'mpsadbw': 3}.get(m, 0)  # where the number for the upper half begins
    halves = half(LOW, Op(FROM), imm, 'xmm'), half(HIGH, Op(FROM2), imm >> upper if imm is not None else None, 'up')
    if None in halves: return None
    by_register = re.fullmatch(r'ps(rl|ll|ra)[wdq]', m) and not shift  # both halves shift by the same one
    load = f'const Xmm {FROM}={low(last)}, {FROM2}={FROM if by_register else high(last)}; ' if last else ''
    start = f'Xmm {LOW}={low(first)}, {HIGH}={high(first)};' if first else f'Xmm {LOW}={{{{0}}}}, {HIGH}={{{{0}}}};'
    return finish(f'{{ {load}{start} {halves[0]} {halves[1]} {put(LOW, HIGH)} }}')


def compares(ins, m, ops, number, imm, wide, low, high, put, place):
    k = re.fullmatch(r'cmp\w*?([ps])([sd])', m)
    if not k: return None
    f, d, bits, n, t, kind = KINDS[k[2]]
    test = COMPARE[ins.bytes[-1] & 15].format(f=f)  # its name says it too, but with four spellings
    result = f'(LANES16(uint{bits}_t))({test})'
    if k[1] == 's':
        b = low(2) if number[2] is not None else f'{{.{f}={{{kind}({place(2)})}}}}'
        return f'{{ const Xmm a={low(1)}, b={b}; Xmm low=a, all; all.{d}={result}; low.{d}[0]=all.{d}[0]; {put("low")} }}'
    half = lambda name, a, b: f'{{ const Xmm a={a}, b={b}; {name}.{d}={result}; }}'
    return f'{{ Xmm low, high; {half("low", low(1), low(2))} {half("high", high(1), high(2)) if wide else ""} {put("low", "high" if wide else None)} }}'


def moves(ins, m, ops, number, imm, wide, low, high, put, place):
    if m in ('movaps', 'movups', 'movapd', 'movupd', 'movdqa', 'movdqu', 'lddqu', 'movntdqa'): return put(low(1), high(1) if wide else None)
    k = re.fullmatch(r'maskmovp([sd])|pmaskmov([dq])', m)
    if k:
        f, d, bits, n, _, _ = KINDS[k[1] or {'d': 's', 'q': 'd'}[k[2]]]
        half = lambda name, mask, more: each(n, f'{name}.{d}[i]={mask}.{d}[i]>>{bits - 1}?M{bits}({place(2, more)}+i*{bits // 8}):0;')
        halves = [half('low', 'xmm' + number[1], 0)] + [half('high', 'up' + number[1], 16)] * wide
        return f'{{ Xmm low{", high" * wide}; {" ".join(halves)} {put("low", "high" if wide else None)} }}'
    return None


def shuffles(ins, m, ops, number, imm, wide, low, high, put, place):
    """What moves numbers between the halves, or by places that a register gives."""
    if m in ('perm2f128', 'perm2i128'):
        parts = [low(1), high(1), low(2), high(2)]
        pick = lambda v: '(Xmm){0}' if v & 8 else parts[v & 3]
        return f'{{ const Xmm low={pick(imm)}, high={pick(imm >> 4)}; {put("low", "high")} }}'
    if m in ('insertf128', 'inserti128'):
        return f'{{ const Xmm low={low(2) if not imm & 1 else low(1)}, high={high(1) if not imm & 1 else low(2)}; {put("low", "high")} }}'
    if m in ('extractf128', 'extracti128'): return f'{{ const Xmm low={"up" if imm & 1 else "xmm"}{number[1]}; {put("low")} }}'
    if m in ('permq', 'permpd'):
        return (f'{{ const Xmm s={low(1)}, t={high(1)}; const Xmm low={{.q={{{", ".join(f"{chr(115 + (imm >> i & 3) // 2)}.q[{imm >> i & 1}]" for i in (0, 2))}}}}}, '
                f'high={{.q={{{", ".join(f"{chr(115 + (imm >> i & 3) // 2)}.q[{imm >> i & 1}]" for i in (4, 6))}}}}}; {put("low", "high")} }}')
    if m in ('permd', 'permps'):
        pick = 'const uint32_t n=k.d[i]&7; {}.d[i]=n<4?s.d[n&3]:t.d[n&3];'
        return (f'{{ const Xmm s={low(2)}, t={high(2)}; Xmm k=xmm{number[1]}, low, high; {each(4, pick.format("low"))} k=up{number[1]}; '
                f'{each(4, pick.format("high"))} {put("low", "high")} }}')
    k = re.fullmatch(r'permilp([sd])', m)
    if k:
        d = KINDS[k[1]][1]
        def half(name, s, n):
            if imm is not None:
                if d == 'd': return each(4, f'{name}.d[i]={s}.d[{imm}>>i*2&3];')
                return f'{name}.q=(V2Q){{{s}.q[{imm >> n & 1}],{s}.q[{imm >> n + 1 & 1}]}};'
            return each(4, f'{name}.d[i]={s}.d[k.d[i]&3];') if d == 'd' else each(2, f'{name}.q[i]={s}.q[k.q[i]>>1&1];')
        by = imm is None
        out = f'{{ const Xmm s={low(1)}{f", t={high(1)}" * wide}{f", by={low(2)}" * by}{f", by2={high(2)}" * (by and wide)}; Xmm low, high, k; '
        out += 'k=by; ' * by + half('low', 's', 0)
        if wide: out += ' ' + 'k=by2; ' * by + half('high', 't', 2)
        return out + f' {put("low", "high" if wide else None)} }}'
    if m == 'pblendd':
        pick = lambda first, second, n: f'{{.d={{{",".join(f"{second if imm >> n + i & 1 else first}.d[{i}]" for i in range(4))}}}}}'
        return (f'{{ const Xmm a={low(1)}, b={low(2)}{f", a2={high(1)}, b2={high(2)}" * wide}; const Xmm low={pick("a", "b", 0)}'
                f'{(", high=" + pick("a2", "b2", 4)) * wide}; {put("low", "high" if wide else None)} }}')
    k = re.fullmatch(r'ps(ll|rl|ra)v([dq])', m)
    if k:
        f, bits, n = k[2], SIZES[k[2]], 128 // SIZES[k[2]]
        def half(name, a, b):
            if k[1] == 'ra': return each(n, f'{name}.{f}[i]=(uint{bits}_t)((int{bits}_t){a}.{f}[i]>>({b}.{f}[i]<{bits}?{b}.{f}[i]:{bits - 1}));')
            return each(n, f'{name}.{f}[i]={b}.{f}[i]<{bits}?{a}.{f}[i]{"<<" if k[1] == "ll" else ">>"}{b}.{f}[i]:0;')
        return (f'{{ const Xmm a={low(1)}, b={low(2)}{f", a2={high(1)}, b2={high(2)}" * wide}; Xmm low, high; {half("low", "a", "b")} '
                f'{half("high", "a2", "b2") if wide else ""} {put("low", "high" if wide else None)} }}')
    return None


def broadcasts(ins, m, ops, number, imm, wide, low, high, put, place):
    k = re.fullmatch(r'broadcast(ss|sd|[fi]128)|pbroadcast([bwdq])', m)
    if not k: return None
    if k[1] and k[1].endswith('128'): return f'{{ const Xmm low={low(1)}; {put("low", "low")} }}'
    f = {'ss': 'd', 'sd': 'q'}.get(k[1]) or k[2]
    bits, n = SIZES[f], 128 // SIZES[f]
    value = f'xmm{number[1]}.{f}[0]' if number[1] is not None else f'M{bits}({place(1)})'
    return f'{{ const uint{bits}_t v={value}; const Xmm low={{.{f}={{{",".join("v" * n)}}}}}; {put("low", "low" if wide else None)} }}'


def masked(ins, m, ops, number, imm, wide, low, high, put, place):
    """vgather*: reads a number for each lane whose mask has its highest bit set, from addresses in a register."""
    k = re.fullmatch(r'p?gather([dq])(ps|pd|d|q)', m)
    if not k: return None
    lane, index = ('d', 32) if k[2] in ('ps', 'd') else ('q', 64), k[1]
    f, bits = lane
    vector = ins.reg_name(ops[1].mem.index)
    count = min(ops[0].size * 8 // bits, (256 if vector[0] == 'y' else 128) // SIZES[index])
    vector = vector[3:]
    per, per_index = 128 // bits, 128 // SIZES[index]
    out = [f'const Xmm at[2]={{xmm{vector},up{vector}}}, on[2]={{xmm{number[2]},up{number[2]}}}; Xmm to[2]={{xmm{number[0]},up{number[0]}}};']
    where = f'(uint64_t)(int{SIZES[index]}_t)at[i/{per_index}].{index}[i%{per_index}]'
    out.append(each(count, f'if(on[i/{per}].{f}[i%{per}]>>{bits - 1}) to[i/{per}].{f}[i%{per}]=M{bits}({place(1).replace("AT", where)});'))
    if count * bits < 128: out.append('to[0].q[1]=0;')
    out.append(f'{put("to[0]", "to[1]" if count * bits > 128 else None)} xmm{number[2]}=up{number[2]}=(Xmm){{0}};')
    return '{ ' + ' '.join(out) + ' }'


def fused(ins, m, ops, number, imm, wide, low, high, put, place):
    """FMA: a*b+c, rounded once. The three digits say which operands are a, b and c."""
    k = re.fullmatch(r'f(n?)m(add|sub|addsub|subadd)(132|213|231)([ps])([sd])', m)
    if not k: return None
    f, d, bits, n, t, kind = KINDS[k[5]]
    order = [int(i) - 1 for i in k[3]]
    sign = '0x80000000u' if n == 4 else '(1ull<<63)'

    def half(name, read):
        a, b, c = (f'v[{i}]' for i in order)
        lines = f'const Xmm v[3]={{{read(0)},{read(1)},{read(2)}}}; Xmm a={a}, c={c}; '
        if k[1]: lines += f'a.{d}^={sign}; '
        if k[2] == 'sub': lines += f'c.{d}^={sign}; '
        if len(k[2]) == 6: lines += f'for(int i={int(k[2] == "subadd")};i<{n};i+=2) c.{d}[i]^={sign}; '
        return '{ ' + lines + f'{name}.{f}=__builtin_elementwise_fma(a.{f},{b}.{f},c.{f}); }}'
    if k[4] == 's':
        value = f'xmm{number[2]}.{f}[0]' if number[2] is not None else f'{kind}({place(2)})'
        a, b, c = (f'v[{i}]' for i in order)
        fma = '__builtin_fma' + 'f' * (n == 4)
        return (f'{{ const {t} v[3]={{xmm{number[0]}.{f}[0],xmm{number[1]}.{f}[0],{value}}}; '
                f'xmm{number[0]}.{f}[0]={fma}({"-" if k[1] else ""}{a},{b},{"-" if k[2] == "sub" else ""}{c}); up{number[0]}=(Xmm){{0}}; }}')
    return f'{{ Xmm low, high; {half("low", low)} {half("high", high) if wide else ""} {put("low", "high" if wide else None)} }}'


def half_precision(ins, m, ops, number, imm, wide, low, high, put, place):
    if m == 'cvtph2ps':
        source = low(1) if wide or number[1] is not None else f'(Xmm){{.q={{M64({place(1)}),0}}}}'
        part = lambda name, first: each(4, f'{name}.f[i]=guest_half(s.w[{first}i]);')
        return f'{{ const Xmm s={source}; Xmm low, high; {part("low", "")} {part("high", "4+") if wide else ""} {put("low", "high" if wide else None)} }}'
    if m == 'cvtps2ph':
        return f'{{ const Xmm low=guest_halves(c,xmm{number[1]},{f"up{number[1]}" if wide else "(Xmm){0}"},{imm}u); {put("low")} }}'
    return None


def stores(ins, m, ops, number, imm, wide, place, write):
    if ops[0].type != x.X86_OP_MEM: return None
    if m in ('movaps', 'movups', 'movapd', 'movupd', 'movdqa', 'movdqu', 'movntps', 'movntpd', 'movntdq'):
        if not wide: return None  # as SSE does
        return f'{{ const uint64_t a={place(0)}; MX(a)=xmm{number[1]}; MX(a+16)=up{number[1]}; }}'
    if m in ('extractf128', 'extracti128'): return f'MX({place(0)})={"up" if imm & 1 else "xmm"}{number[1]};'
    if m == 'cvtps2ph':
        value = f'guest_halves(c,xmm{number[1]},{f"up{number[1]}" if wide else "(Xmm){0}"},{imm}u)'
        return f'MX({place(0)})={value};' if wide else f'M64({place(0)})={value}.q[0];'
    k = re.fullmatch(r'maskmovp([sd])|pmaskmov([dq])', m)
    if k:
        f, d, bits, n, _, _ = KINDS[k[1] or {'d': 's', 'q': 'd'}[k[2]]]
        half = lambda name, more: each(n, f'if({name}{number[1]}.{d}[i]>>{bits - 1}) M{bits}(a+{more}+i*{bits // 8})={name}{number[2]}.{d}[i];')
        return f'{{ const uint64_t a={place(0)}; {half("xmm", 0)} {half("up", 16) if wide else ""} }}'
    return None
