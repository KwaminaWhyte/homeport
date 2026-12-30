"""Packed instructions as operations on whole vectors, for 64-bit programs, where the registers are C locals: the compiler makes
one or two of the Mac's instructions of each. D is the destination and s the source, both an Xmm. What is not here is written
lane by lane, by packed_to_c.py and sse_to_c.py: the compiler finds the vectors in most of that by itself."""
import re

OPS = {'add': '+', 'sub': '-', 'mul': '*', 'div': '/'}
LANES = {'b': (8, 16), 'w': (16, 8), 'd': (32, 4), 'q': (64, 2), 'f': (32, 4), 'g': (64, 2)}
UNORDERED = '((D.{f}!=D.{f})|(s.{f}!=s.{f}))'
PREDICATE = {'eq': 'D.{f}==s.{f}', 'lt': 'D.{f}<s.{f}', 'le': 'D.{f}<=s.{f}', 'unord': UNORDERED, 'neq': 'D.{f}!=s.{f}',
             'nlt': '~(D.{f}<s.{f})', 'nle': '~(D.{f}<=s.{f})', 'ord': '~' + UNORDERED}


def lanes(type_, count):
    return f'LANES({type_},{count})'


def unsigned(f):
    return lanes(f'uint{LANES[f][0]}_t', LANES[f][1])


def halves(m):
    """The two interleaved halves of unpck and punpck, as places in D followed by s."""
    k = re.fullmatch(r'punpck([lh])(bw|wd|dq|qdq)|unpck([lh])(pd|ps)', m)
    if not k: return None
    f = {'bw': 'b', 'wd': 'w', 'dq': 'd', 'qdq': 'q', 'pd': 'q', 'ps': 'd'}[k[2] or k[4]]
    n = LANES[f][1]
    first = n // 2 if (k[1] or k[3]) == 'h' else 0
    return f'D.{f}=__builtin_shufflevector(D.{f},s.{f},' + ','.join(f'{first + i},{first + i + n}' for i in range(n // 2)) + ');'


def wide_product(signs, f='w'):
    """Both words' product, 32 bits for each."""
    t = 'int32_t' if signs else 'uint32_t'
    lane = 's' * signs + f
    return f'(__builtin_convertvector(D.{lane},{lanes(t, 8)})*__builtin_convertvector(s.{lane},{lanes(t, 8)}))'


def shift(m, imm):
    k = re.fullmatch(r'ps(rl|ll|ra)([wdq])', m)
    if not k: return None
    bits, f = LANES[k[2]][0], k[2]
    if imm is not None:
        if k[1] == 'ra': return f'D.s{f}=D.s{f}>>{min(imm, bits - 1)};'
        return f'D.{f}=D.{f}{">>" if k[1] == "rl" else "<<"}{imm};' if imm < bits else 'D=(Xmm){0};'
    if k[1] == 'ra': return f'D.s{f}=D.s{f}>>(int{bits}_t)(s.q[0]<{bits}?s.q[0]:{bits - 1});'
    return f'if(s.q[0]<{bits}) D.{f}=D.{f}{">>" if k[1] == "rl" else "<<"}(uint{bits}_t)s.q[0]; else D=(Xmm){{0}};'


def vector(m, imm=None):
    """C for the instruction, or None. imm is its number, if it has one."""
    if text := halves(m) or shift(m, imm): return text
    k = re.fullmatch(r'(add|sub|mul|div)p([sd])', m)
    if k: return 'D.{0}=D.{0}{1}s.{0};'.format('f' if k[2] == 's' else 'g', OPS[k[1]])
    k = re.fullmatch(r'(min|max)p([sd])', m)
    if k:
        f, d = ('f', 'd') if k[2] == 's' else ('g', 'q')
        t = unsigned(d)
        return f'{{ const {t} t=({t})(D.{f}{"<" if k[1] == "min" else ">"}s.{f}); D.{d}=(D.{d}&t)|(s.{d}&~t); }}'
    k = re.fullmatch(r'sqrtp([sd])', m)
    if k: return 'D.{0}=__builtin_elementwise_sqrt(s.{0});'.format('f' if k[1] == 's' else 'g')
    k = re.fullmatch(r'cmp(eq|lt|le|unord|neq|nlt|nle|ord|)p([sd])', m)
    if k and (k[1] or imm is not None and imm < 8):
        f, d = ('f', 'd') if k[2] == 's' else ('g', 'q')
        return f'D.{d}=({unsigned(d)})({PREDICATE[k[1] or list(PREDICATE)[imm]].format(f=f)});'
    k = re.fullmatch(r'p?(andn|and|or|xor)(?:ps|pd)?', m)
    if k: return {'and': 'D.q&=s.q;', 'or': 'D.q|=s.q;', 'xor': 'D.q^=s.q;', 'andn': 'D.q=~D.q&s.q;'}[k[1]]
    k = re.fullmatch(r'p(add|sub)([bwdq])', m)
    if k: return f'D.{k[2]}{OPS[k[1]]}=s.{k[2]};'
    k = re.fullmatch(r'p(add|sub)(u?)s([bw])', m)
    if k:
        f = k[3] if k[2] else 's' + k[3]
        return f'D.{f}=__builtin_elementwise_{k[1]}_sat(D.{f},s.{f});'
    k = re.fullmatch(r'pcmp(eq|gt)([bwdq])', m)
    if k: return f'D.{k[2]}=({unsigned(k[2])})(D.s{k[2]}{"==" if k[1] == "eq" else ">"}s.s{k[2]});'
    k = re.fullmatch(r'p(min|max)([us])([bwd])', m)
    if k:
        f = k[3] if k[2] == 'u' else 's' + k[3]
        return f'D.{f}=__builtin_elementwise_{k[1]}(D.{f},s.{f});'
    k = re.fullmatch(r'pabs([bwd])', m)
    if k: return f'D.s{k[1]}=__builtin_elementwise_abs(s.s{k[1]});'
    k = re.fullmatch(r'psign([bwd])', m)
    if k:
        f, t = k[1], unsigned(k[1])
        return f'{{ const {t} t=({t})(s.s{f}<0); D.{f}=((D.{f}^t)-t)&({t})(s.{f}!=0); }}'
    k = re.fullmatch(r'pavg([bw])', m)
    if k: return 'D.{0}=(D.{0}|s.{0})-((D.{0}^s.{0})>>1);'.format(k[1])
    if m == 'pmullw': return 'D.w*=s.w;'
    if m == 'pmulld': return 'D.d*=s.d;'
    if m in ('pmulhw', 'pmulhuw'): return f'D.w=__builtin_convertvector({wide_product(m == "pmulhw")}>>16,{unsigned("w")});'
    if m == 'pmulhrsw': return f'D.w=__builtin_convertvector((({wide_product(True)}>>14)+1)>>1,{unsigned("w")});'
    if m == 'pmuludq': return 'D.q=(D.q&0xffffffffu)*(s.q&0xffffffffu);'
    if m == 'pmuldq': return 'D.sq=((D.sq<<32)>>32)*((s.sq<<32)>>32);'
    if m == 'pmaddwd':
        return (f'{{ const {lanes("int32_t", 8)} t={wide_product(True)}; '
                'D.sd=__builtin_shufflevector(t,t,0,2,4,6)+__builtin_shufflevector(t,t,1,3,5,7); }')
    if m == 'pmaddubsw':
        t = lanes('int16_t', 16)
        return (f'{{ const {t} t=__builtin_convertvector(D.b,{t})*__builtin_convertvector(s.sb,{t}); D.sw=__builtin_elementwise_add_sat('
                f'__builtin_shufflevector(t,t,{",".join(map(str, range(0, 16, 2)))}),__builtin_shufflevector(t,t,{",".join(map(str, range(1, 16, 2)))})); }}')
    if m == 'psadbw':
        t = lanes('uint16_t', 8)
        half = lambda first: f'__builtin_reduce_add(__builtin_convertvector(__builtin_shufflevector(t,t,{",".join(str(first + i) for i in range(8))}),{t}))'
        return (f'{{ const {unsigned("b")} t=__builtin_elementwise_max(D.b,s.b)-__builtin_elementwise_min(D.b,s.b); D.q=(V2Q){{{half(0)},{half(8)}}}; }}')
    k = re.fullmatch(r'pack([su])s(wb|dw)', m)
    if k:
        f, g = k[2][1], k[2][0]
        bits, n = LANES[g]
        low, high = (-(1 << bits // 2 - 1), (1 << bits // 2 - 1) - 1) if k[1] == 's' else (0, (1 << bits // 2) - 1)
        t, u = lanes(f'int{bits}_t', 2 * n), unsigned(f)
        return (f'{{ {t} t=__builtin_shufflevector(D.s{g},s.s{g},{",".join(map(str, range(2 * n)))}); '
                f't=__builtin_elementwise_min(__builtin_elementwise_max(t,({t}){{}}+({low})),({t}){{}}+{high}); D.{f}=__builtin_convertvector(t,{u}); }}')
    if m == 'pshufb': return 'D=sse_shuffle(D,s);'
    if m in ('cvtps2dq', 'cvttps2dq'): return f'D={"sse_ints(c,s)" if m[3] == "p" else "sse_cut(s)"};'
    if m == 'cvtdq2ps': return f'D.f=__builtin_convertvector(s.sd,{lanes("float", 4)});'
    if m == 'rcpps': return 'D=sse_rcp4(s);'
    if m == 'rsqrtps': return 'D=sse_rsqrt4(s);'
    if m == 'pshufd': return f'D.d=__builtin_shufflevector(s.d,s.d,{",".join(str(imm >> 2 * i & 3) for i in range(4))});'
    if m == 'shufps': return f'D.d=__builtin_shufflevector(D.d,s.d,{imm & 3},{imm >> 2 & 3},{4 + (imm >> 4 & 3)},{4 + (imm >> 6)});'
    if m == 'shufpd': return f'D.q=__builtin_shufflevector(D.q,s.q,{imm & 1},{2 + (imm >> 1 & 1)});'
    if m in ('pshuflw', 'pshufhw'):
        first = 4 if m[5] == 'h' else 0
        moved = [first + (imm >> 2 * i & 3) for i in range(4)]
        return f'D.w=__builtin_shufflevector(s.w,s.w,{",".join(map(str, [0, 1, 2, 3] + moved if first else moved + [4, 5, 6, 7]))});'
    return None
