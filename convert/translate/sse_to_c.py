"""SSE to SSE4.1 to C. D is the destination register, S the source: a register or 16 bytes of memory."""
import re
from capstone import x86_const as x
from packed_to_c import each, packed, when

OPS = {'add': '+', 'sub': '-', 'mul': '*', 'div': '/'}
PREDICATE = {'eq': 'a==b', 'lt': 'a<b', 'le': 'a<=b', 'unord': 'UNORDERED(a,b)', 'neq': 'a!=b', 'nlt': '!(a<b)', 'nle': '!(a<=b)', 'ord': '!UNORDERED(a,b)'}
FULL = 'movaps movups movapd movupd movdqa movdqu lddqu movntps movntpd movntdq movntdqa'.split()


def mmx(ins, m, ops, address, read, write):
    """MMX, and the SSE instructions that also use an MMX register."""
    def register(i):
        k = re.fullmatch(r'(x?mm)(\d+)', ins.reg_name(ops[i].reg)) if ops[i].type == x.X86_OP_REG else None
        return (f'c->mm[{k[2]}]' if k[1] == 'mm' else f'c->x[{k[2]}].q[0]') if k else None
    first = register(0)
    source = register(1) if len(ops) > 1 else None
    wide = lambda: source or f'M64({address(ops[1])})'
    imm = ops[-1].imm & 0xff if ops[-1].type == x.X86_OP_IMM else None

    if m == 'movdq2q': return f'{first}={source};'
    if m == 'movq2dq': return f'{{ uint64_t v={source}; {first[:-5]}=(Xmm){{0}}; {first}=v; }}'
    if m in ('movq', 'movntq'): return f'{first}={wide()};' if first else f'M64({address(ops[0])})={source};'
    if m == 'movd': return f'{first}=(uint32_t)({read(1)});' if first else write(0, f'(uint32_t){source}')
    if m == 'pmovmskb': return '{ uint32_t v=0; ' + each(8, f'v|=(uint32_t)({source}>>(i*8+7)&1)<<i;') + ' ' + write(0, 'v') + ' }'
    if m == 'pextrw': return write(0, f'(uint32_t)({source}>>{(imm & 3) * 16}&0xffff)')
    if m == 'pinsrw': return f'{first}=({first}&~(0xffffull<<{(imm & 3) * 16}))|(uint64_t)(uint16_t){read(1)}<<{(imm & 3) * 16};'
    if m == 'maskmovq': return each(8, f'if({source}>>(i*8+7)&1) M8(edi+(uint32_t)i)=(uint8_t)({first}>>i*8);')
    start = f'Xmm D={{.q={{{first},0}}}}; '
    if m == 'cvtpi2ps': return f'{{ const Xmm s={{.q={{{wide()}}}}}; Xmm D; {each(2, "D.f[i]=(float)(int32_t)s.d[i];")} {first}=D.q[0]; }}'
    if m == 'cvtpi2pd': return f'{{ const Xmm s={{.q={{{wide()}}}}}; {each(2, f"{first[:-5]}.g[i]=(int32_t)s.d[i];")} }}'
    if m in ('cvtps2pi', 'cvttps2pi', 'cvtpd2pi', 'cvttpd2pi'):
        lane = 'f' if 'ps2' in m else 'g'
        both = f'{{.q={{{wide()}}}}}' if lane == 'f' else source[:-5] if source else f'MX({address(ops[1])})'
        numbers = each(2, f'D.d[i]={whole_number(m, f"s.{lane}[i]")};')
        return f'{{ const Xmm s={both}; {start}{numbers} {first}=D.q[0]; }}'
    if not first: return None
    text = packed(m, 8, imm)
    if not text: return None
    count_only = imm is not None and m.startswith('ps') and len(ops) == 2
    return f'{{ const Xmm s={{.q={{{0 if count_only else wide()}}}}}; (void)s; {start}{text} {first}=D.q[0]; }}'


def whole_number(m, value):
    whole = f'__builtin_trunc({value})' if m.startswith('cvtt') else f'sse_round(c,{value})'
    return f'(uint32_t)fpu_int({whole},32)'


def rounded(value, t, imm):
    """round* and its number: how, or as mxcsr says."""
    if imm & 4: return f'({t})sse_round(c,{value})'
    return f'__builtin_{("roundeven", "floor", "ceil", "trunc")[imm & 3]}{"f" * (t == "float")}({value})'


def sse4(m, ops, regs, d, imm, address, read, write, low, body):
    """What SSE4.1 added, except the packed instructions of packed_to_c.py."""
    k = re.fullmatch(r'round(ss|sd|ps|pd)', m)
    if k:
        f, t, n = ('g', 'double', 2) if k[1][1] == 'd' else ('f', 'float', 4)
        if k[1][0] == 's': return f'{{ {t} b={low(f, "MF64" if n == 2 else "MF32")}; {d}.{f}[0]={rounded("b", t, imm)}; }}'
        return body(each(n, f'D.{f}[i]={rounded(f"s.{f}[i]", t, imm)};'))
    k = re.fullmatch(r'pmov([sz])x([bwd])([wdq])', m)
    if k:
        f, g = k[2], k[3]
        bits, wide = {'b': 8, 'w': 16, 'd': 32}[f], {'w': 16, 'd': 32, 'q': 64}[g]
        n = 128 // wide
        size = n * bits
        source = f'c->x[{regs[1]}]' if regs[1] is not None else f'{{.q={{M{size}({address(ops[1])}),0}}}}'
        value = f's.{f}[i]' if k[1] == 'z' else f'(uint{wide}_t)(int{bits}_t)s.{f}[i]'
        return f'{{ const Xmm s={source}; {each(n, f"{d}.{g}[i]={value};")} }}'
    if m in ('pblendvb', 'blendvps', 'blendvpd'):
        f, bits, n = {'b': ('b', 8, 16), 's': ('d', 32, 4), 'd': ('q', 64, 2)}[m[-1]]
        return body(f'const Xmm t=c->x[0]; ' + each(n, f'D.{f}[i]=t.{f}[i]>>{bits - 1}?s.{f}[i]:D.{f}[i];'))
    if m == 'ptest': return body('zf=!((D.q[0]&s.q[0])|(D.q[1]&s.q[1])); cf=!((~D.q[0]&s.q[0])|(~D.q[1]&s.q[1])); of=sf=0; pr=1;')
    if m in ('dpps', 'dppd'):
        f, t, n = ('f', 'float', 4) if m[-1] == 's' else ('g', 'double', 2)
        pick = lambda bit, yes, no: f'({bit}?{yes}:{no})' if isinstance(bit, str) else yes if bit else no
        parts = [pick(imm >> 4 + i & 1, f'D.{f}[{i}]*s.{f}[{i}]', '0.0' + 'f' * (n == 4)) for i in range(n)]
        total = f'({parts[0]}+{parts[1]})' + (f'+({parts[2]}+{parts[3]})' if n == 4 else '')
        return body(f'const {t} v={total}; ' + ' '.join(f'D.{f}[{i}]={pick(imm >> i & 1, "v", 0)};' for i in range(n)))
    if m == 'insertps':
        value = f'c->x[{regs[1]}].d[{imm >> 6}]' if regs[1] is not None else f'M32({address(ops[1])})'
        return f'{{ uint32_t v={value}; {d}.d[{imm >> 4 & 3}]=v; ' + ' '.join(t for i in range(4) if (t := when(imm >> i & 1, f'{d}.d[{i}]=0;'))) + ' }'
    if m == 'extractps': return write(0, f'c->x[{regs[1]}].d[{imm & 3}]')
    k = re.fullmatch(r'p(ext|ins)r([bdq])', m)
    if k:
        bits = {'b': 8, 'd': 32, 'q': 64}[k[2]]
        lane = f'{k[2]}[{imm & 128 // bits - 1}]'
        return write(0, f'c->x[{regs[1]}].{lane}') if k[1] == 'ext' else f'{d}.{lane}=(uint{bits}_t){read(1)};'
    return None


def sse(ins, m, ops, address, read, write):
    """C for the instruction, or None if it is not one of these."""
    def number(op):
        name = ins.reg_name(op.reg) if op.type == x.X86_OP_REG else ''
        return int(name[3:]) if name.startswith('xmm') else None
    regs = [number(o) for o in ops]
    if any(o.type == x.X86_OP_REG and re.match(r'y?mm[0-7]$|zmm', ins.reg_name(o.reg)) for o in ops) or m in ('cvtpi2ps', 'cvtpi2pd'):
        return mmx(ins, m, ops, address, read, write)
    if any(o.type == x.X86_OP_REG and re.match(r'[yz]mm', ins.reg_name(o.reg)) for o in ops) or m[0] == 'v':
        return None
    if m == 'movnti': return write(0, read(1))
    if m in ('ldmxcsr', 'stmxcsr'):
        return f'c->mxcsr=M32({address(ops[0])});' if m[0] == 'l' else f'M32({address(ops[0])})=c->mxcsr;'
    if not ops or all(r is None for r in regs) and not re.fullmatch(r'cvtt?s[sd]2si', m):
        return None
    d = f'c->x[{regs[0]}]' if regs[0] is not None else None
    src = ops[1]

    def low(field, kind):  # a single number from a register or memory
        return f'c->x[{regs[1]}].{field}[0]' if regs[1] is not None else f'{kind}({address(src)})'

    def whole():
        return f'const Xmm s={f"c->x[{regs[1]}]" if regs[1] is not None else f"MX({address(src)})"};'

    def body(text):
        return '{ ' + whole() + ' ' + text.replace('D.', d + '.') + ' }'
    imm = ops[-1].imm & 0xff if ops[-1].type == x.X86_OP_IMM else None

    if m in FULL:
        return f'{d}={f"c->x[{regs[1]}]" if regs[1] is not None else f"MX({address(src)})"};' if d else f'MX({address(ops[0])})=c->x[{regs[1]}];'
    if m in ('movsd', 'movss', 'movq', 'movd'):
        f, kind, bits = {'movsd': ('q', 'M64', 64), 'movq': ('q', 'M64', 64), 'movss': ('d', 'M32', 32), 'movd': ('d', 'M32', 32)}[m]
        if d and regs[1] is not None and m != 'movq':
            return f'{d}.{f}[0]=c->x[{regs[1]}].{f}[0];'
        if d:
            value = read(1) if m == 'movd' else low(f, kind)
            return f'{{ uint{bits}_t v={value}; {d}=(Xmm){{0}}; {d}.{f}[0]=v; }}'
        return write(0, f'c->x[{regs[1]}].d[0]') if m == 'movd' else f'{kind}({address(ops[0])})=c->x[{regs[1]}].{f}[0];'
    if m in ('movlpd', 'movlps', 'movhpd', 'movhps'):
        half = int(m[3] == 'h')
        return f'{d}.q[{half}]=M64({address(src)});' if d else f'M64({address(ops[0])})=c->x[{regs[1]}].q[{half}];'
    if m == 'movhlps': return f'{d}.q[0]=c->x[{regs[1]}].q[1];'
    if m == 'movlhps': return f'{d}.q[1]=c->x[{regs[1]}].q[0];'
    if m == 'movddup': return f'{{ uint64_t v={low("q", "M64")}; {d}.q[0]={d}.q[1]=v; }}'
    if m in ('comisd', 'ucomisd', 'comiss', 'ucomiss'):
        f, kind, t = ('g', 'MF64', 'double') if m[-1] == 'd' else ('f', 'MF32', 'float')
        return f'{{ {t} a={d}.{f}[0], b={low(f, kind)}; cf=!(a>=b); zf=!(a<b||a>b); pr=!UNORDERED(a,b); of=sf=0; }}'

    k = re.fullmatch(r'(add|sub|mul|div|min|max|sqrt)(sd|ss|pd|ps)', m)
    if k:
        op, kind = k.groups()
        f, t, count = ('g', 'double', 2) if kind[1] == 'd' else ('f', 'float', 4)

        def value(a, b):
            if op in OPS: return f'{a}{OPS[op]}{b}'
            if op == 'sqrt': return f'__builtin_sqrt({b})' if t == 'double' else f'__builtin_sqrtf({b})'
            return f'{a}{"<" if op == "min" else ">"}{b}?{a}:{b}'
        if kind[0] == 's':
            return f'{{ {t} b={low(f, "MF64" if t == "double" else "MF32")}; {d}.{f}[0]={value(f"{d}.{f}[0]", "b")}; }}'
        return body(each(count, f'D.{f}[i]={value(f"D.{f}[i]", f"s.{f}[i]")};'))
    k = re.fullmatch(r'(rsqrt|rcp)(ss|ps)', m)
    if k:
        op, kind = k.groups()
        def approx(b):
            return f'sse_{op}({b})'
        if kind == 'ss':
            return f'{{ float b={low("f", "MF32")}; {d}.f[0]={approx("b")}; }}'
        return body(each(4, f'D.f[i]={approx("s.f[i]")};'))
    k = re.fullmatch(r'cmp(eq|lt|le|unord|neq|nlt|nle|ord)(sd|ss|pd|ps)', m) or re.fullmatch(r'cmp()(sd|ss|pd|ps)', m)
    if k:
        name = k[1] or list(PREDICATE)[imm & 7]
        f, t, count, bits, i = ('g', 'double', 2, 'q', 64) if k[2][1] == 'd' else ('f', 'float', 4, 'd', 32)
        if k[2][0] == 's':
            return f'{{ {t} a={d}.{f}[0], b={low(f, "MF64" if t == "double" else "MF32")}; {d}.{bits}[0]=(uint{i}_t)-(int{i}_t)({PREDICATE[name]}); }}'
        return body(each(count, f'{{ {t} a=D.{f}[i], b=s.{f}[i]; D.{bits}[i]=(uint{i}_t)-(int{i}_t)({PREDICATE[name]}); }}'))
    if m in ('cvtsi2sd', 'cvtsi2ss'): return f'{d}.{"g" if m[-1] == "d" else "f"}[0]=({"double" if m[-1] == "d" else "float"})(int32_t){read(1)};'
    if m == 'cvtss2sd': return f'{d}.g[0]=(double){low("f", "MF32")};'
    if m == 'cvtsd2ss': return f'{d}.f[0]=(float){low("g", "MF64")};'
    if m in ('cvttsd2si', 'cvttss2si', 'cvtsd2si', 'cvtss2si'):
        value = low('g', 'MF64') if 'sd2' in m else low('f', 'MF32')
        return write(0, whole_number(m, value))
    if m == 'cvtdq2pd': return body('double a=(int32_t)s.d[0], b=(int32_t)s.d[1]; D.g[0]=a; D.g[1]=b;')
    if m == 'cvtdq2ps': return body(each(4, 'D.f[i]=(float)(int32_t)s.d[i];'))
    if m == 'cvtps2pd': return body('D.g[0]=s.f[0]; D.g[1]=s.f[1];')
    if m == 'cvtpd2ps': return body('D.f[0]=(float)s.g[0]; D.f[1]=(float)s.g[1]; D.q[1]=0;')
    if m in ('cvttps2dq', 'cvtps2dq'): return body(each(4, f'D.d[i]={whole_number(m, "s.f[i]")};'))
    if m in ('cvttpd2dq', 'cvtpd2dq'): return body(each(2, f'D.d[i]={whole_number(m, "s.g[i]")};') + ' D.q[1]=0;')

    if m == 'movmskpd': return write(0, f'(uint32_t)(c->x[{regs[1]}].q[0]>>63|c->x[{regs[1]}].q[1]>>63<<1)')
    if m == 'movmskps': return '{ uint32_t v=0; ' + each(4, f'v|=c->x[{regs[1]}].d[i]>>31<<i;') + ' ' + write(0, 'v') + ' }'
    if m == 'pmovmskb': return '{ uint32_t v=0; ' + each(16, f'v|=(uint32_t)(c->x[{regs[1]}].b[i]>>7)<<i;') + ' ' + write(0, 'v') + ' }'
    if m == 'pextrw': return write(0, f'c->x[{regs[1]}].w[{imm & 7}]')
    if m == 'pinsrw': return f'{d}.w[{imm & 7}]=(uint16_t){read(1)};'
    if m == 'pshufd': return body(each(4, f'D.d[i]=s.d[{imm}>>i*2&3];'))
    if m in ('pshuflw', 'pshufhw'):
        o = 4 if m == 'pshufhw' else 0
        return body(f'D.q[{1 - o // 4}]=s.q[{1 - o // 4}]; ' + each(4, f'D.w[{o}+i]=s.w[{o}+({imm}>>i*2&3)];'))
    if m == 'shufpd': return body(f'uint64_t a=D.q[{imm & 1}]; D.q[1]=s.q[{imm >> 1 & 1}]; D.q[0]=a;')
    if m == 'shufps': return body(f'uint32_t a=D.d[{imm & 3}], b=D.d[{imm >> 2 & 3}]; D.d[2]=s.d[{imm >> 4 & 3}]; D.d[3]=s.d[{imm >> 6}]; D.d[0]=a; D.d[1]=b;')
    k = re.fullmatch(r'(h(?:add|sub)|addsub)(ps|pd)', m)
    if k:
        f, n = ('f', 4) if k[2] == 'ps' else ('g', 2)
        if k[1] == 'addsub': return body(each(n, f'D.{f}[i]=i&1?D.{f}[i]+s.{f}[i]:D.{f}[i]-s.{f}[i];'))
        op, h = OPS[k[1][1:]], n // 2
        return body(f'const Xmm t={d}; ' + each(h, f'D.{f}[i]=t.{f}[i*2]{op}t.{f}[i*2+1]; D.{f}[i+{h}]=s.{f}[i*2]{op}s.{f}[i*2+1];'))
    if m in ('movshdup', 'movsldup'): return body(each(4, f'D.d[i]=s.d[{"i|1" if m[4] == "h" else "i&~1"}];'))
    if m in ('psrldq', 'pslldq'):
        n = min(imm, 16)
        return f'{{ const Xmm t={d}; {d}=(Xmm){{0}}; {each(16 - n, f"{d}.b[i]=t.b[i+{n}];" if m[2] == "r" else f"{d}.b[i+{n}]=t.b[i];")} }}'
    if m == 'maskmovdqu': return each(16, f'if(c->x[{regs[1]}].b[i]&128) M8(edi+(uint32_t)i)={d}.b[i];')
    if text := sse4(m, ops, regs, d, imm, address, read, write, low, body): return text
    if d is None or m == 'pshufw': return None
    text = packed(m, 16, imm)
    if not text: return None
    if imm is not None and len(ops) == 2: return '{ ' + re.sub(r'\bD\b', d, text) + ' }'
    return '{ ' + whole() + ' ' + re.sub(r'\bD\b', d, text) + ' }'
