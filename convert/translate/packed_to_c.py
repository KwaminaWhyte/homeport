"""The packed instructions MMX and SSE share, written once. D is the destination and s a copy of the source, both an Xmm;
MMX uses the lower 8 of its 16 bytes."""
import re

OPS = {'add': '+', 'sub': '-'}
LANES = {'b': 8, 'w': 16, 'd': 32, 'q': 64}
LOGIC = {'and': 'D.q[i]&s.q[i]', 'or': 'D.q[i]|s.q[i]', 'xor': 'D.q[i]^s.q[i]', 'andn': '~D.q[i]&s.q[i]'}


def each(count, body):
    return f'for(int i=0;i<{count};++i) {{ {body} }}'


def when(bit, statement):
    """The statement, if this bit of the instruction's number is set. interpret_cases.py has no number yet: there the C asks."""
    return f'if({bit}) {statement}' if isinstance(bit, str) else statement if bit else ''


def limits(bits, signed):
    return (-(1 << bits - 1), (1 << bits - 1) - 1) if signed else (0, (1 << bits) - 1)


def packed(m, size, imm):
    """C for the instruction on size bytes, or None. imm is its number, if it has one."""
    def lanes(body, f, count=None):  # body for each lane; X and Y stand for the lanes of D and s, with a sign if x or y
        bits = LANES[f]
        for name, of in (('X', 'D'), ('Y', 's')):
            body = body.replace(name, f'{of}.{f}[i]')
        body = body.replace('$x', f'(int{bits}_t)D.{f}[i]').replace('$y', f'(int{bits}_t)s.{f}[i]')
        return each(count or size * 8 // bits, body)

    def put(f, value):
        return lanes(f'X=(uint{LANES[f]}_t)({value});', f)

    half = size // 2
    k = re.fullmatch(r'p?(andn|and|or|xor)(ps|pd)?', m)
    if k: return each(size // 8, f'D.q[i]={LOGIC[k[1]]};')
    k = re.fullmatch(r'p(add|sub)([bwdq])', m)
    if k: return put(k[2], f'X{OPS[k[1]]}Y')
    k = re.fullmatch(r'p(add|sub)(u?)s([bw])', m)
    if k:
        low, high = limits(LANES[k[3]], not k[2])
        a, b = ('X', 'Y') if k[2] else ('$x', '$y')
        return lanes(f'int32_t t=(int32_t){a}{OPS[k[1]]}(int32_t){b}; X=(uint{LANES[k[3]]}_t)CLAMP(t,{low},{high});', k[3])
    k = re.fullmatch(r'pcmp(eq|gt)([bwdq])', m)
    if k: return put(k[2], '-(X==Y)' if k[1] == 'eq' else '-($x>$y)')
    k = re.fullmatch(r'p(min|max)([us][bwd])', m)
    if k:
        a, b = ('X', 'Y') if k[2][0] == 'u' else ('$x', '$y')
        return put(k[2][1], f'{a}{"<" if k[1] == "min" else ">"}{b}?X:Y')
    k = re.fullmatch(r'pavg([bw])', m)
    if k: return put(k[1], '((uint32_t)X+Y+1)>>1')
    k = re.fullmatch(r'pabs([bwd])', m)
    if k: return put(k[1], f'$y<0?0u-Y:Y')
    k = re.fullmatch(r'psign([bwd])', m)
    if k: return put(k[1], f'$y<0?0u-X:Y?X:0u')
    if m == 'pmullw': return put('w', '(uint32_t)X*Y')
    if m == 'pmulld': return put('d', 'X*Y')
    if m == 'pmulhw': return put('w', '((int32_t)$x*$y)>>16')
    if m == 'pmulhuw': return put('w', '((uint32_t)X*Y)>>16')
    if m == 'pmulhrsw': return put('w', '((((int32_t)$x*$y)>>14)+1)>>1')
    if m == 'pmuludq': return each(size // 8, 'D.q[i]=(uint64_t)D.d[i*2]*s.d[i*2];')
    if m == 'pmuldq': return each(2, 'D.q[i]=(uint64_t)((int64_t)(int32_t)D.d[i*2]*(int32_t)s.d[i*2]);')
    if m == 'pmaddwd':
        return each(size // 4, 'D.d[i]=(uint32_t)((int16_t)D.w[i*2]*(int16_t)s.w[i*2])+(uint32_t)((int16_t)D.w[i*2+1]*(int16_t)s.w[i*2+1]);')
    if m == 'pmaddubsw':
        return each(half, 'int32_t t=D.b[i*2]*(int8_t)s.b[i*2]+D.b[i*2+1]*(int8_t)s.b[i*2+1]; D.w[i]=(uint16_t)CLAMP(t,-32768,32767);')
    if m == 'psadbw':
        return each(size // 8, 'uint32_t t=0; for(int j=i*8;j<i*8+8;++j) t+=(uint32_t)(D.b[j]>s.b[j]?D.b[j]-s.b[j]:s.b[j]-D.b[j]); D.q[i]=t;')
    k = re.fullmatch(r'ph(add|sub)(w|d|sw)', m)
    if k:
        f = k[2][-1]
        n, t = size * 8 // LANES[f] // 2, f'int{LANES[f]}_t'
        def pair(v):
            if k[2] != 'sw': return f'(uint{LANES[f]}_t)({v}.{f}[i*2]{OPS[k[1]]}{v}.{f}[i*2+1])'
            return f'(uint16_t)CLAMP(({t}){v}.w[i*2]{OPS[k[1]]}({t}){v}.w[i*2+1],-32768,32767)'
        return 'const Xmm t=D; ' + each(n, f'D.{f}[i]={pair("t")}; D.{f}[i+{n}]={pair("s")};')
    k = re.fullmatch(r'punpck([lh])(bw|wd|dq|qdq)|unpck([lh])(pd|ps)', m)
    if k:
        f = {'bw': 'b', 'wd': 'w', 'dq': 'd', 'qdq': 'q', 'pd': 'q', 'ps': 'd'}[k[2] or k[4]]
        n = size * 8 // LANES[f] // 2
        o = n if (k[1] or k[3]) == 'h' else 0
        return 'const Xmm t=D; ' + each(n, f'D.{f}[i*2]=t.{f}[{o}+i]; D.{f}[i*2+1]=s.{f}[{o}+i];')
    k = re.fullmatch(r'pack([su])s(wb|dw)', m)
    if k:
        f, g = k[2][1], k[2][0]
        n, t = size * 8 // LANES[g], f'int{LANES[g]}_t'
        low, high = limits(LANES[f], k[1] == 's')
        put_one = lambda at, v: f'D.{f}[{at}]=(uint{LANES[f]}_t)CLAMP(({t}){v}.{g}[i],{low},{high});'
        return 'const Xmm t=D; ' + each(n, put_one('i', 't') + ' ' + put_one(f'i+{n}', 's'))
    k = re.fullmatch(r'ps(rl|ll|ra)([wdq])', m)
    if k:
        f, bits = k[2], LANES[k[2]]
        count = f'const uint64_t n={"s.q[0]" if imm is None else imm}; '
        if k[1] == 'ra': return count + put(f, f'$x>>(n<{bits}?n:{bits - 1})')
        return count + put(f, f'n<{bits}?X{">>" if k[1] == "rl" else "<<"}n:0')
    if m == 'pshufb':
        return 'const Xmm t=D; ' + lanes(f'X=(Y&128)?0:t.b[Y&{size - 1}];', 'b')
    if m == 'palignr':
        return f'const Xmm t=D; ' + each(size, f'const int j=i+{imm}; D.b[i]=j<{size}?s.b[j]:j<{size * 2}?t.b[j-{size}]:0;')
    if m in ('pblendw', 'blendps', 'blendpd'):
        f, n = {'pblendw': ('w', 8), 'blendps': ('d', 4), 'blendpd': ('q', 2)}[m]
        return ' '.join(t for i in range(n) if (t := when(imm >> i & 1, f'D.{f}[{i}]=s.{f}[{i}];'))) or ';'
    if m == 'mpsadbw':
        a, b = (imm >> 2 & 1) * 4, (imm & 3) * 4
        return 'const Xmm t=D; ' + each(8, f'uint32_t v=0; for(int j=0;j<4;++j) {{ const int a=t.b[{a}+i+j], b=s.b[{b}+j]; v+=(uint32_t)(a>b?a-b:b-a); }} D.w[i]=(uint16_t)v;')
    if m == 'phminposuw':
        return 'uint32_t v=s.w[0], n=0; ' + each(8, 'if(s.w[i]<v) { v=s.w[i]; n=(uint32_t)i; }') + ' D.q[0]=v|n<<16; D.q[1]=0;'
    if m == 'pshufw': return each(4, f'D.w[i]=s.w[{imm}>>i*2&3];')
    return None
