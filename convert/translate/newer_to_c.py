"""What processors learned after SSE4.1, for 32-bit programs: SSE4.2, AES, SHA, PCLMULQDQ, POPCNT and LZCNT, BMI, AVX, AVX2, FMA, half
precision, MOVBE, FXSAVE. The converter for 64-bit programs knows all of it, so its C is taken, with this machine's names in it: rax
becomes eax, xmm3 V(3) and up3 U(3).

V(3) is the register that all other code calls c->x[3], seen as vectors. U(3) is the upper half of ymm3. The Cpu of guest.h has no
room for upper halves, and more room would be another layout, which no runner made before could start. So they are kept in newer.c,
one set for each thread. newer.h and newer.c are written only into programs that have such instructions, and only their code differs."""
import os, re
from capstone import x86_const as x
import x86_to_c

HERE = os.path.dirname(os.path.abspath(__file__))
INCLUDE = '#include "newer.h"\n'
USES = re.compile(r'\bNEWER\b')
KNOWN = re.compile(r'v\w+|aes\w+|sha\w+|pclmulqdq|pcmp[ei]str[im]|crc32|popcnt|[lt]zcnt|andn|bextr|bls(i|r|msk)|bzhi|rorx|s[ah][lr]x|mulx|pdep|pext|ad[co]x|'
                   r'movbe|bs[fr]|rdrand|rdseed|rdtscp|xgetbv|fxsave|fxrstor')
NAMES = {**{r: 'e' + r[1:] for r in 'rax rcx rdx rbx rsp rbp rsi rdi'.split()}, 'Xmm': 'Vec', 'MX': 'VX'}
WORD = re.compile(r'\b(?:(' + '|'.join(NAMES) + r')|(xmm|up)(\d+))\b')

HEAD = '''/* Written by newer_to_c.py: the registers of instructions newer than SSE4.1. */
#ifndef NEWER_H
#define NEWER_H
#define NEWER
#define sse_round_slowly64 sse_round
%s
typedef Vec __attribute__((may_alias, aligned(8))) guest_vec;
typedef Vec __attribute__((may_alias, aligned(1))) guest_loose_vec;
#define V(n) (((guest_vec *)c->x)[n])
#define VX(a) (*(guest_loose_vec *)(GUEST_MEMORY + (uint32_t)(a)))
__attribute__((const)) Vec *guest_uppers(const Cpu *c); /* where they are, which never changes */
#define U(n) (guest_uppers(c)[n])
#define SET8(r, v) ((r) = ((r) & 0xffffff00u) | (uint8_t)(v))
#define SET16(r, v) ((r) = ((r) & 0xffff0000u) | (uint16_t)(v))
void guest_fxsave(const Cpu *c, uint32_t address);
void guest_fxrstor(Cpu *c, uint32_t address);
uint64_t guest_random(void);
%s#endif
'''
BODIES = '''/* Written by newer_to_c.py: what instructions newer than SSE4.1 need more than a line of C for. */
#include "guest.h"
#include "newer.h"
void *calloc(size_t count, size_t size);
void arc4random_buf(void *to, size_t size);

/* Threads take turns, so nobody else is in here. What ends leaves its registers behind for the next one at its place, as a processor does. */
Vec *guest_uppers(const Cpu *c)
{
    typedef struct Uppers { Vec up[8]; const Cpu *of; struct Uppers *next; } Uppers;
    static Uppers *first;
    Uppers **link = &first, *found;
    while ((found = *link) && found->of != c) link = &found->next;
    if (!found) {
        found = calloc(1, sizeof *found);
        if (!found) unsupported(0, "AVX without room for its registers");
        found->of = c;
    } else if (link == &first) return found->up;
    else *link = found->next;
    found->next = first, first = found;
    return found->up;
}

/* The 512 bytes of fxsave. Which x87 registers are in use is not kept, so all are. */
void guest_fxsave(const Cpu *c, uint32_t address)
{
    __builtin_memset(&M8(address), 0, 160);
    M16(address) = (uint16_t)c->fcw;
    M16(address + 2) = (uint16_t)((c->fsw & 0xc7ffu) | c->top << 11);
    M8(address + 4) = 0xff;
    M32(address + 24) = c->mxcsr;
    M32(address + 28) = 0xffff;
    for (uint32_t i = 0; i < 8; ++i) fpu_store80(address + 32 + 16 * i, c->st[(c->top + i) & 7]);
    for (uint32_t i = 0; i < 8; ++i) MX(address + 160 + 16 * i) = c->x[i];
}
void guest_fxrstor(Cpu *c, uint32_t address)
{
    c->fcw = M16(address), c->fsw = M16(address + 2), c->top = c->fsw >> 11 & 7;
    c->mxcsr = M32(address + 24);
    for (uint32_t i = 0; i < 8; ++i) c->st[(c->top + i) & 7] = fpu_load80(address + 32 + 16 * i);
    for (uint32_t i = 0; i < 8; ++i) c->x[i] = MX(address + 160 + 16 * i);
}
uint64_t guest_random(void)
{
    uint64_t out;
    arc4random_buf(&out, sizeof out);
    return out;
}
'''


def newer(ins):
    """C for the instruction. Unsupported when it is not one of these."""
    m, ops = ins.mnemonic, ins.operands
    if not KNOWN.fullmatch(m) or m.startswith('ver'): raise x86_to_c.Unsupported(m)
    if 0x67 in ins.prefix and any(o.type == x.X86_OP_MEM for o in ops): raise x86_to_c.Unsupported('16-bit address')
    if m == 'vzeroupper': return 'NEWER ' + ' '.join(f'U({i})=(Vec){{0}};' for i in range(8))
    if m == 'vzeroall': return 'NEWER ' + ' '.join(f'V({i})=U({i})=(Vec){{0}};' for i in range(8))
    if m in ('fxsave', 'fxrstor'): return f'NEWER {{ (void)c->top; guest_{m}(c,{x86_to_c.address(ins, ops[0])}); }}'  # as it names top, x87_cache.py puts the numbers back first
    if m == 'rdtscp': return 'RDTSC(); ecx=0;'
    import x64_to_c     # which itself needs x86_to_c
    text = x64_to_c.emit(ins).replace('guest_random64', 'guest_random')
    return 'NEWER ' + WORD.sub(lambda k: NAMES[k[1]] if k[1] else f'{"V" if k[2] == "xmm" else "U"}({k[3]})', text)


def source(name):
    """A file of the converter: in the app all of them lie in one folder."""
    for folder in (HERE, *(os.path.join(HERE, '..', f) for f in ('runtime64', 'shared'))):
        if os.path.isfile(path := os.path.join(folder, name)):
            with open(path, encoding='utf-8') as f: return f.read()
    raise FileNotFoundError(name)


def machine(text):
    return re.sub(r'\bCpu64\b', 'Cpu', re.sub(r'\bXmm\b', 'Vec', text))


def files():
    """newer.h and newer.c."""
    header = source('guest64.h')
    parts = [machine('/* ' + part.partition('.\n * ')[2]) for part in re.findall(r'/\* newer_to_c\.py takes (.*?)/\* so far \*/', header, re.S)]
    lanes = re.search(r'#define LANES\(.*\n#define LANES16\(.*\n', header)[0]
    return {'newer.h': HEAD % (lanes + parts[0], parts[1]), 'newer.c': BODIES + '\n' + machine(source('newer_instructions.inc'))}


def include(written):
    """Adds the two files to a program that needs them, and the header to the files of code that do."""
    needing = [name for name, text in written.items() if name.startswith('code_') and USES.search(text)]
    for name in needing: written[name] = written[name].replace('#include "guest.h"\n', '#include "guest.h"\n' + INCLUDE, 1)
    if needing: written.update(files())
