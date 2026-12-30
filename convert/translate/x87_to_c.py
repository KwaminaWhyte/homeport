"""x87 floating point to C, read from the instruction bytes: the assembler names are ambiguous, the bytes are not."""
ARITH = ['FPU_PREC(({a})+({b}))', 'FPU_PREC(({a})*({b}))', None, None, 'FPU_PREC(({a})-({b}))', 'FPU_PREC(({b})-({a}))',
         'FPU_PREC(({a})/({b}))', 'FPU_PREC(({b})/({a}))']
CONSTANTS = {0xe8: '1.0', 0xe9: '3.321928094887362347870', 0xea: '1.442695040888963407360', 0xeb: '3.141592653589793238463',
             0xec: '0.301029995663981195214', 0xed: '0.693147180559945309417', 0xee: '0.0'}
# Only the four operations and the square root keep to the precision the control word selects.
UNARY = {0xe0: 'ST(0)=-ST(0);', 0xe1: 'ST(0)=__builtin_fabs(ST(0));', 0xe4: 'FCOM(ST(0),0.0);', 0xe5: 'FXAM();',
         0xf0: 'ST(0)=__builtin_expm1(ST(0)*0.693147180559945309417);', 0xf1: '{ double y=ST(1)*__builtin_log2(ST(0)); FDROP(); ST(0)=y; }',
         0xf2: 'ST(0)=__builtin_tan(ST(0)); FPUSH(1.0); c->fsw&=~0x400u;', 0xf3: '{ double y=__builtin_atan2(ST(1),ST(0)); FDROP(); ST(0)=y; }',
         0xf4: '{ int e; double m=__builtin_frexp(ST(0),&e); ST(0)=e-1; FPUSH(m*2); }', 0xf5: 'FPREM1();',
         0xf6: 'c->top=(c->top-1)&7;', 0xf7: 'c->top=(c->top+1)&7;', 0xf8: 'FPREM();',
         0xf9: '{ double y=ST(1)*__builtin_log1p(ST(0))*1.442695040888963407360; FDROP(); ST(0)=y; }', 0xfa: 'ST(0)=FPU_PREC(__builtin_sqrt(ST(0)));',
         0xfb: '{ double a=ST(0); ST(0)=__builtin_sin(a); FPUSH(__builtin_cos(a)); c->fsw&=~0x400u; }', 0xfc: 'ST(0)=fpu_round(c,ST(0));',
         0xfd: 'ST(0)=__builtin_scalbn(ST(0),(int)ST(1));', 0xfe: 'ST(0)=__builtin_sin(ST(0)); c->fsw&=~0x400u;',
         0xff: 'ST(0)=__builtin_cos(ST(0)); c->fsw&=~0x400u;', 0xd0: ''}
LOAD = {(0xd9, 0): 'MF32({a})', (0xdd, 0): 'MF64({a})', (0xdb, 5): 'fpu_load80({a})', (0xdb, 0): '(double)(int32_t)M32({a})',
        (0xdf, 0): '(double)(int16_t)M16({a})', (0xdf, 5): '(double)(int64_t)M64({a})', (0xdf, 4): 'fpu_load_bcd({a})'}
STORE = {(0xd9, 2): 'MF32({a})=(float)ST(0);', (0xd9, 3): 'MF32({a})=(float)ST(0); FDROP();', (0xdd, 2): 'MF64({a})=ST(0);',
         (0xdd, 3): 'MF64({a})=ST(0); FDROP();', (0xdb, 7): 'fpu_store80({a},ST(0)); FDROP();', (0xdf, 6): 'fpu_store_bcd(c,{a},ST(0)); FDROP();',
         (0xdb, 2): 'M32({a})=(uint32_t)fpu_int(fpu_round(c,ST(0)),32);', (0xdb, 3): 'M32({a})=(uint32_t)fpu_int(fpu_round(c,ST(0)),32); FDROP();',
         (0xdb, 1): 'M32({a})=(uint32_t)fpu_int(__builtin_trunc(ST(0)),32); FDROP();',
         (0xdf, 2): 'M16({a})=(uint16_t)fpu_int(fpu_round(c,ST(0)),16);', (0xdf, 3): 'M16({a})=(uint16_t)fpu_int(fpu_round(c,ST(0)),16); FDROP();',
         (0xdf, 1): 'M16({a})=(uint16_t)fpu_int(__builtin_trunc(ST(0)),16); FDROP();',
         (0xdf, 7): 'M64({a})=(uint64_t)fpu_int(fpu_round(c,ST(0)),64); FDROP();',
         (0xdd, 1): 'M64({a})=(uint64_t)fpu_int(__builtin_trunc(ST(0)),64); FDROP();',
         (0xd9, 4): 'fpu_load_env(c,{a});', (0xd9, 5): 'c->fcw=M16({a});', (0xd9, 6): 'fpu_store_env(c,{a});', (0xd9, 7): 'M16({a})=c->fcw;',
         (0xdd, 7): 'M16({a})=FSW;', (0xdd, 6): 'fpu_save(c,{a});', (0xdd, 4): 'fpu_restore(c,{a});'}
OPERAND = {0xd8: 'MF32({a})', 0xdc: 'MF64({a})', 0xda: '(double)(int32_t)M32({a})', 0xde: '(double)(int16_t)M16({a})'}
COMPARE_FLAGS = 'cf=(ST(0)<ST({i})||UNORDERED(ST(0),ST({i}))); zf=(ST(0)==ST({i})||UNORDERED(ST(0),ST({i}))); pr=!UNORDERED(ST(0),ST({i})); of=sf=0;'


def x87(code, address):
    """C for the instruction, or None. address() gives the memory operand."""
    op, modrm = code[0], code[1]
    group, i = modrm >> 3 & 7, modrm & 7
    if modrm < 0xc0:
        a = address()
        if op in OPERAND:
            value = OPERAND[op].format(a=a)
            if group in (2, 3):
                return f'FCOM(ST(0),{value});' + (' FDROP();' if group == 3 else '')
            return f'ST(0)={ARITH[group].format(a="ST(0)", b=value)};'
        if (op, group) in LOAD:
            return f'{{ double v={LOAD[op, group].format(a=a)}; FPUSH(v); }}'
        return STORE[op, group].format(a=a) if (op, group) in STORE else None
    if op == 0xd8:
        if group in (2, 3):
            return f'FCOM(ST(0),ST({i}));' + (' FDROP();' if group == 3 else '')
        return f'ST(0)={ARITH[group].format(a="ST(0)", b=f"ST({i})")};'
    if modrm == 0xd9 and op == 0xde or modrm == 0xe9 and op == 0xda:
        return 'FCOM(ST(0),ST(1)); FDROP(); FDROP();'
    if op in (0xdc, 0xde) and group not in (2, 3):  # here the reversed forms are the other way round
        return f'ST({i})={ARITH[group ^ 1 if group > 3 else group].format(a=f"ST({i})", b="ST(0)")};' + (' FDROP();' if op == 0xde else '')
    if op == 0xd9:
        if group == 0:
            return f'{{ double v=ST({i}); FPUSH(v); }}'
        if group == 1:
            return f'{{ double v=ST(0); ST(0)=ST({i}); ST({i})=v; }}'
        if modrm in CONSTANTS:
            return f'FPUSH({CONSTANTS[modrm]});'
        return UNARY.get(modrm)
    if op in (0xda, 0xdb) and group < 4:
        test = ['cf', 'zf', '(cf|zf)', 'PF'][group]
        return f'if({"!" if op == 0xdb else ""}{test}) ST(0)=ST({i});'
    if op == 0xdb and modrm in (0xe2, 0xe3):
        return 'c->fsw&=0x7f00;' if modrm == 0xe2 else 'c->fcw=0x37f; c->fsw=0; c->top=0;'
    if op == 0xdb and modrm in (0xe0, 0xe1, 0xe4):  # feni, fdisi and fsetpm, of the 8087 and the 80287: later ones pass over them
        return ''
    if op in (0xdb, 0xdf) and group in (5, 6):
        return COMPARE_FLAGS.format(i=i) + (' FDROP();' if op == 0xdf else '')
    if op == 0xdd:
        return {0: '', 2: f'ST({i})=ST(0);', 3: f'ST({i})=ST(0); FDROP();', 4: f'FCOM(ST(0),ST({i}));', 5: f'FCOM(ST(0),ST({i})); FDROP();'}.get(group)
    if op == 0xdf and modrm == 0xe0:
        return 'eax=(eax&0xffff0000u)|FSW;'
    return None
