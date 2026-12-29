// Every MMX, SSE, SSE2, SSE3 and SSSE3 instruction the converter knows, on numbers chosen for their edges, with the second
// operand in a register and in memory. simd_answers.h holds what an x86 processor gave: tests/windows/simd_answers.sh writes it
// by building this same file for x86-64 and running it there.
#ifdef RECORD
#include <cstdio>
#include <cstring>
typedef unsigned int u32;
#else
#include "report.h"
#endif
typedef unsigned char u8;
struct alignas(16) Bytes { u32 v[4]; };
struct Case { const char *name; void (*run)(Bytes *, const Bytes *); int kind; };
enum { WHOLE, SINGLE, DOUBLE, SINGLE_IN, DOUBLE_IN }; // what goes in and comes out; the last two give whole numbers

static const Bytes whole[] = {
    {{0x00000000, 0xffffffff, 0x80000000, 0x7fffffff}}, {{0x01020304, 0x85868788, 0x090a0b0c, 0xfdfeff00}}, {{0x7fff8000, 0x8000ffff, 0x00017ffe, 0x80010001}},
    {{0x80808080, 0x7f7f7f7f, 0x80007fff, 0x00ff00ff}}, {{0x12345678, 0x9abcdef0, 0xdeadbeef, 0x0badf00d}}, {{3, 0, 5, 0}}, {{17, 0, 0, 0}}, {{70, 0, 1, 2}}, {{0x0f0e8d0c, 0x030201ff, 0x07860504, 0x0b0a0908}},
};
static const Bytes single[] = { // 1.5 -2.5 0 -0 | 3.25 1e9 -1e10 0.5 | inf -inf nan 2 | 4 9 16 25 | -1 7 1e-3 123456.7
    {{0x3fc00000, 0xc0200000, 0, 0x80000000}}, {{0x40500000, 0x4e6e6b28, 0xd01502f9, 0x3f000000}}, {{0x7f800000, 0xff800000, 0x7fc00000, 0x40000000}},
    {{0x40800000, 0x41100000, 0x41800000, 0x41c80000}}, {{0xbf800000, 0x40e00000, 0x3a83126f, 0x47f1205a}},
};
static const Bytes twice[] = { // 1.5 -2.5 | 3e9 -0 | inf nan | 4 9 | -1 1e-3 | 2147483647 -2147483648.5
    {{0, 0x3ff80000, 0, 0xc0040000}}, {{0, 0x41e65a0b, 0, 0x80000000}}, {{0, 0x7ff00000, 0, 0x7ff80000}}, {{0, 0x40100000, 0, 0x40220000}},
    {{0, 0xbff00000, 0xd2f1a9fc, 0x3f50624d}}, {{0xffc00000, 0x41dfffff, 0x00100000, 0xc1e00000}},
};

#define CODE(text, ...) [](Bytes *d, const Bytes *s) { asm volatile(text : : "r"(d), "r"(s) : "memory", ##__VA_ARGS__); }
#define SSE_REGS "xmm0", "xmm1"
#define MMX_REGS "mm0", "mm1"
#define X(op, kind) {op, CODE("movups (%0), %%xmm0\n movups (%1), %%xmm1\n" op " %%xmm1, %%xmm0\n movups %%xmm0, (%0)", SSE_REGS), kind}, \
                    {op, CODE("movups (%0), %%xmm0\n" op " (%1), %%xmm0\n movups %%xmm0, (%0)", SSE_REGS), kind}
#define XI(op, n, kind) {op " " #n, CODE("movups (%0), %%xmm0\n movups (%1), %%xmm1\n" op " $" #n ", %%xmm1, %%xmm0\n movups %%xmm0, (%0)", SSE_REGS), kind}
#define XN(op, n) {op " by " #n, CODE("movups (%0), %%xmm0\n" op " $" #n ", %%xmm0\n movups %%xmm0, (%0)", SSE_REGS), WHOLE}
#define M(op) {op " mmx", CODE("movq (%0), %%mm0\n movq (%1), %%mm1\n" op " %%mm1, %%mm0\n movq %%mm0, (%0)\n emms", MMX_REGS), WHOLE}, \
              {op " mmx", CODE("movq (%0), %%mm0\n" op " (%1), %%mm0\n movq %%mm0, (%0)\n emms", MMX_REGS), WHOLE}
#define MI(op, n) {op " mmx " #n, CODE("movq (%0), %%mm0\n movq (%1), %%mm1\n" op " $" #n ", %%mm1, %%mm0\n movq %%mm0, (%0)\n emms", MMX_REGS), WHOLE}
#define MN(op, n) {op " mmx by " #n, CODE("movq (%0), %%mm0\n" op " $" #n ", %%mm0\n movq %%mm0, (%0)\n emms", MMX_REGS), WHOLE}
#define BOTH(op) M(op), X(op, WHOLE)
#define FLOATS(op) X(op "ps", SINGLE), X(op "ss", SINGLE), X(op "pd", DOUBLE), X(op "sd", DOUBLE)
#define COMPARE(op) X("cmp" op "ps", SINGLE_IN), X("cmp" op "ss", SINGLE_IN), X("cmp" op "pd", DOUBLE_IN), X("cmp" op "sd", DOUBLE_IN)
// The answer is in a common register, or in the flags.
#define TO_EAX(name, text, kind) {name, CODE("movups (%1), %%xmm1\n movups (%0), %%xmm0\n" text "\n movl %%eax, (%0)\n emms", SSE_REGS, MMX_REGS, "eax", "cc"), kind}
#define FLAGS_OF(op, kind) TO_EAX(op, op " %%xmm1, %%xmm0\n movl $0, %%eax\n setc %%al\n movb %%al, %%ah\n setz %%al\n shll $8, %%eax\n setp %%al", kind)

static const Case cases[] = {
    BOTH("paddb"), BOTH("paddw"), BOTH("paddd"), BOTH("paddq"), BOTH("psubb"), BOTH("psubw"), BOTH("psubd"), BOTH("psubq"),
    BOTH("paddsb"), BOTH("paddsw"), BOTH("paddusb"), BOTH("paddusw"), BOTH("psubsb"), BOTH("psubsw"), BOTH("psubusb"), BOTH("psubusw"),
    BOTH("pand"), BOTH("pandn"), BOTH("por"), BOTH("pxor"), BOTH("pcmpeqb"), BOTH("pcmpeqw"), BOTH("pcmpeqd"), BOTH("pcmpgtb"), BOTH("pcmpgtw"), BOTH("pcmpgtd"),
    BOTH("pminub"), BOTH("pmaxub"), BOTH("pminsw"), BOTH("pmaxsw"), BOTH("pavgb"), BOTH("pavgw"), BOTH("psadbw"),
    BOTH("pmullw"), BOTH("pmulhw"), BOTH("pmulhuw"), BOTH("pmuludq"), BOTH("pmaddwd"), BOTH("packsswb"), BOTH("packuswb"), BOTH("packssdw"),
    BOTH("punpcklwd"), BOTH("punpckhbw"), BOTH("punpckhwd"), BOTH("punpckhdq"), BOTH("punpcklbw"), BOTH("punpckldq"),
    X("punpcklqdq", WHOLE), X("punpckhqdq", WHOLE), BOTH("psrlw"), BOTH("psrld"), BOTH("psrlq"), BOTH("psllw"), BOTH("pslld"), BOTH("psllq"), BOTH("psraw"), BOTH("psrad"),
    XN("psrlw", 3), XN("psrld", 31), XN("psrlq", 33), XN("psllw", 16), XN("pslld", 5), XN("psllq", 63), XN("psraw", 15), XN("psrad", 40), XN("psrldq", 5), XN("pslldq", 11),
    MN("psrlw", 3), MN("psrld", 31), MN("psrlq", 33), MN("psllw", 16), MN("pslld", 5), MN("psllq", 63), MN("psraw", 15), MN("psrad", 40),
    BOTH("pshufb"), BOTH("pabsb"), BOTH("pabsw"), BOTH("pabsd"), BOTH("psignb"), BOTH("psignw"), BOTH("psignd"), BOTH("phaddw"), BOTH("phaddd"), BOTH("phaddsw"),
    BOTH("phsubw"), BOTH("phsubd"), BOTH("phsubsw"), BOTH("pmulhrsw"), BOTH("pmaddubsw"),
    XI("palignr", 5, WHOLE), XI("palignr", 19, WHOLE), XI("palignr", 40, WHOLE), MI("palignr", 3), MI("palignr", 11), MI("palignr", 17),
    XI("pshufd", 0x1b, WHOLE), XI("pshuflw", 0x93, WHOLE), XI("pshufhw", 0x2d, WHOLE), MI("pshufw", 0x39), XI("shufps", 0xc6, WHOLE), XI("shufpd", 1, WHOLE), XI("shufpd", 2, WHOLE),
    X("unpcklps", WHOLE), X("unpckhps", WHOLE), X("unpcklpd", WHOLE), X("unpckhpd", WHOLE), X("andps", WHOLE), X("andnps", WHOLE), X("orps", WHOLE), X("xorpd", WHOLE), X("andnpd", WHOLE),
    FLOATS("add"), FLOATS("sub"), FLOATS("mul"), FLOATS("div"), FLOATS("min"), FLOATS("max"), FLOATS("sqrt"),
    COMPARE("eq"), COMPARE("lt"), COMPARE("le"), COMPARE("unord"), COMPARE("neq"), COMPARE("nlt"), COMPARE("nle"), COMPARE("ord"),
    X("haddps", SINGLE), X("hsubps", SINGLE), X("addsubps", SINGLE), X("haddpd", DOUBLE), X("hsubpd", DOUBLE), X("addsubpd", DOUBLE),
    X("movshdup", WHOLE), X("movsldup", WHOLE), X("movddup", WHOLE), X("movss", SINGLE), X("movsd", DOUBLE), X("movq", WHOLE), X("movaps", WHOLE),
    {"movlps", CODE("movups (%0), %%xmm0\n movlps (%1), %%xmm0\n movhps 4(%1), %%xmm0\n movhps %%xmm0, (%0)\n movlps %%xmm0, 8(%0)", SSE_REGS), WHOLE},
    {"movhlps", CODE("movups (%0), %%xmm0\n movups (%1), %%xmm1\n movhlps %%xmm1, %%xmm0\n movlhps %%xmm0, %%xmm1\n movups %%xmm1, (%0)", SSE_REGS), WHOLE},
    X("cvtdq2ps", WHOLE), X("cvtdq2pd", WHOLE), X("cvtps2dq", SINGLE_IN), X("cvttps2dq", SINGLE_IN), X("cvtpd2dq", DOUBLE_IN), X("cvttpd2dq", DOUBLE_IN),
    X("cvtps2pd", SINGLE), X("cvtpd2ps", DOUBLE), X("cvtss2sd", SINGLE), X("cvtsd2ss", DOUBLE),
    TO_EAX("cvtss2si", "cvtss2si %%xmm1, %%eax", SINGLE_IN), TO_EAX("cvttss2si", "cvttss2si (%1), %%eax", SINGLE_IN),
    TO_EAX("cvtsd2si", "cvtsd2si %%xmm1, %%eax", DOUBLE_IN), TO_EAX("cvttsd2si", "cvttsd2si (%1), %%eax", DOUBLE_IN),
    {"cvtsi2ss", CODE("movups (%0), %%xmm0\n cvtsi2ssl (%1), %%xmm0\n movups %%xmm0, (%0)", SSE_REGS), WHOLE},
    {"cvtsi2sd", CODE("movl (%1), %%eax\n movups (%0), %%xmm0\n cvtsi2sdl %%eax, %%xmm0\n movups %%xmm0, (%0)", SSE_REGS, "eax"), WHOLE},
    {"cvtpi2ps", CODE("movq (%1), %%mm1\n movups (%0), %%xmm0\n cvtpi2ps %%mm1, %%xmm0\n emms\n movups %%xmm0, (%0)", SSE_REGS, MMX_REGS), WHOLE},
    {"cvtpi2pd", CODE("movups (%0), %%xmm0\n cvtpi2pd (%1), %%xmm0\n emms\n movups %%xmm0, (%0)", SSE_REGS, MMX_REGS), WHOLE},
    {"cvtps2pi", CODE("movups (%1), %%xmm1\n cvtps2pi %%xmm1, %%mm0\n cvttps2pi 8(%1), %%mm1\n movq %%mm0, (%0)\n movq %%mm1, 8(%0)\n emms", SSE_REGS, MMX_REGS), SINGLE_IN},
    {"cvtpd2pi", CODE("movups (%1), %%xmm1\n cvtpd2pi %%xmm1, %%mm0\n cvttpd2pi (%1), %%mm1\n movq %%mm0, (%0)\n movq %%mm1, 8(%0)\n emms", SSE_REGS, MMX_REGS), DOUBLE_IN},
    FLAGS_OF("comiss", SINGLE_IN), FLAGS_OF("ucomiss", SINGLE_IN), FLAGS_OF("comisd", DOUBLE_IN), FLAGS_OF("ucomisd", DOUBLE_IN),
    TO_EAX("pmovmskb", "pmovmskb %%xmm1, %%eax", WHOLE), TO_EAX("movmskps", "movmskps %%xmm1, %%eax", WHOLE), TO_EAX("movmskpd", "movmskpd %%xmm1, %%eax", WHOLE),
    TO_EAX("pextrw", "pextrw $5, %%xmm1, %%eax", WHOLE), TO_EAX("movd", "movd %%xmm1, %%eax", WHOLE), TO_EAX("pmovmskb mmx", "movq (%1), %%mm1\n pmovmskb %%mm1, %%eax", WHOLE),
    TO_EAX("pextrw mmx", "movq (%1), %%mm1\n pextrw $2, %%mm1, %%eax", WHOLE), TO_EAX("movd mmx", "movd (%1), %%mm1\n movd %%mm1, %%eax", WHOLE),
    {"pinsrw", CODE("movups (%0), %%xmm0\n movl (%1), %%eax\n pinsrw $6, %%eax, %%xmm0\n pinsrw $1, 6(%1), %%xmm0\n movups %%xmm0, (%0)", SSE_REGS, "eax"), WHOLE},
    {"pinsrw mmx", CODE("movq (%0), %%mm0\n movl (%1), %%eax\n pinsrw $3, %%eax, %%mm0\n pinsrw $0, 6(%1), %%mm0\n movntq %%mm0, (%0)\n emms", MMX_REGS, "eax"), WHOLE},
    {"movq2dq", CODE("movq (%1), %%mm1\n movq2dq %%mm1, %%xmm0\n movups (%0), %%xmm1\n movdq2q %%xmm1, %%mm0\n movups %%xmm0, (%0)\n movq %%mm0, 8(%0)\n emms", SSE_REGS, MMX_REGS), WHOLE},
#ifdef __x86_64__
#define EDI "rdi"
#define TO_EDI "movq %0, %%rdi\n"
#else
#define EDI "edi"
#define TO_EDI "movl %0, %%edi\n"
#endif
    {"maskmovdqu", CODE(TO_EDI "movups (%0), %%xmm0\n movups (%1), %%xmm1\n pslldq $1, %%xmm0\n maskmovdqu %%xmm1, %%xmm0", SSE_REGS, EDI), WHOLE},
    {"maskmovq", CODE(TO_EDI "movq 8(%0), %%mm0\n movq (%1), %%mm1\n maskmovq %%mm1, %%mm0\n emms", MMX_REGS, EDI), WHOLE},
    {"movnti", CODE("movl 4(%1), %%eax\n movnti %%eax, 8(%0)\n movups (%0), %%xmm0\n movntps %%xmm0, (%0)", SSE_REGS, "eax"), WHOLE},
};
enum { COUNT = sizeof cases / sizeof *cases };

// Processors differ in the sign of a "not a number" they make up, and no program looks at it.
static void same_nan(Bytes &r, int kind)
{
    if (kind == SINGLE) for (u32 &v : r.v) if ((v & 0x7fffffff) > 0x7f800000) v = 0x7fc00000;
    if (kind == DOUBLE) for (int i = 0; i < 4; i += 2) if ((r.v[i + 1] & 0x7fffffff) > 0x7ff00000 || ((r.v[i + 1] & 0x7fffffff) == 0x7ff00000 && r.v[i])) r.v[i] = 0, r.v[i + 1] = 0x7ff80000;
}
// One number for all the answers of a case: any changed bit changes it.
static u32 answer(const Case &c, bool show)
{
    const Bytes *in = c.kind == WHOLE ? whole : c.kind == SINGLE || c.kind == SINGLE_IN ? single : twice;
    int count = in == whole ? 9 : in == single ? 5 : 6;
    u32 sum = 2166136261u;
    for (int i = 0; i < count; ++i) {
        for (int j = 0; j < count; ++j) {
            Bytes d = in[i], s = in[j];
            c.run(&d, &s);
            same_nan(d, c.kind);
#ifdef RECORD
            if (show) printf("%s %d %d: %08x %08x %08x %08x\n", c.name, i, j, d.v[0], d.v[1], d.v[2], d.v[3]);
#else
            if (show) say_number(c.name, (u32)(i << 4 | j)), say_number("  0 ", d.v[0]), say_number("  1 ", d.v[1]), say_number("  2 ", d.v[2]), say_number("  3 ", d.v[3]);
#endif
            for (u32 v : d.v) sum = (sum ^ v) * 16777619u, sum ^= sum >> 15;
        }
    }
    return sum;
}
// Rounding as the control register asks, which games change around their own floor and ceiling.
static u32 rounded(u32 mode, const float *value)
{
    u32 before, now, out;
    asm volatile("stmxcsr %0" : "=m"(before));
    now = (before & ~0x6000u) | mode << 13;
    asm volatile("ldmxcsr %1\n cvtss2si %2, %0\n ldmxcsr %3" : "=r"(out) : "m"(now), "m"(*value), "m"(before));
    return out;
}

#ifdef RECORD
int main(int argc, char **)
{
    if (argc == 1) puts("// Written by simd_answers.sh from what an x86 processor answered. Do not edit.\nstatic const u32 answers[] = {");
    for (const Case &c : cases) {
        if (argc > 1) answer(c, true);
        else printf("    0x%08xu, // %s\n", answer(c, false), c.name);
    }
    if (argc == 1) puts("};");
}
#else
#include "simd_answers.h"
static_assert(sizeof answers / sizeof *answers == COUNT, "run simd_answers.sh");

// fnsave keeps everything and starts afresh; frstor brings it all back. The layout is Intel's.
static bool saved_and_restored()
{
    static const unsigned short single = 0x07f;
    static const double third = 1.0 / 3;
    u8 kept[108];
    unsigned short fresh = 0, back = 0, before;
    double one = 0, two = 0, sum = 0;
    asm volatile("fnstcw %0\n fldcw %7\n fldl %8\n fld1\n fnsave %1\n fnstcw %2\n fldpi\n fstp %%st(0)\n frstor %1\n fnstcw %3\n"
                 " fstl %4\n fxch\n fstl %5\n fldcw %0\n faddp\n fstpl %6"
                 : "=m"(before), "=m"(kept), "=m"(fresh), "=m"(back), "=m"(one), "=m"(two), "=m"(sum) : "m"(single), "m"(third) : "st", "st(1)", "st(2)");
    static const u8 one80[] = {0, 0, 0, 0, 0, 0, 0, 0x80, 0xff, 0x3f};
    bool laid = kept[0] == 0x7f && kept[1] == 0 && (kept[5] >> 3 & 7) == 6;
    for (int i = 0; i < 10; ++i) laid = laid && kept[28 + i] == one80[i];
    return laid && fresh == 0x37f && back == single && one == 1 && two == third && sum == 1 + third;
}

// A program asks which processor it has by turning bits of the flags over (18 for a 486, 21 for cpuid) and looking whether they stay so.
static u32 flags_turned(u32 bits)
{
    u32 before, after;
    asm volatile("pushfl\n popl %0\n movl %0, %1\n xorl %2, %1\n pushl %1\n popfl\n pushfl\n popl %1" : "=&r"(before), "=&r"(after) : "r"(bits) : "memory", "cc");
    return before ^ after;
}

extern "C" void __stdcall start()
{
    say("the flag that tells of cpuid", flags_turned(0x200000) == 0x200000 && flags_turned(0x200000) == 0x200000);
    say("and the flag of a 486", flags_turned(0x40000) == 0x40000 && flags_turned(0x40000) == 0x40000 && !flags_turned(0));
    say("fnsave and frstor", saved_and_restored());
    int shown = 0;
    for (int i = 0; i < COUNT; ++i) {
        if (answer(cases[i], false) == answers[i]) continue;
        say(cases[i].name, false);
        if (!shown++) answer(cases[i], true);
    }
    say("each packed instruction answers as an x86 processor does", !failures);
    static const float numbers[] = {2.5f, -2.5f, 1.25f};
    static const u32 wanted[4][3] = {{2, (u32)-2, 1}, {2, (u32)-3, 1}, {3, (u32)-2, 2}, {2, (u32)-2, 1}};
    bool right = true;
    for (u32 mode = 0; mode < 4; ++mode) for (int i = 0; i < 3; ++i) right &= rounded(mode, numbers + i) == wanted[mode][i];
    say("rounding as the control register asks", right);
    // Two numbers no processor works out exactly: they promise 12 bits.
    float near[4] = {4, 0.25f, 100, 3}, root[4];
    asm volatile("movups (%0), %%xmm0\n rcpps %%xmm0, %%xmm1\n rsqrtps %%xmm0, %%xmm0\n movups %%xmm1, (%0)\n movups %%xmm0, (%1)" : : "r"(near), "r"(root) : "memory", SSE_REGS);
    auto close = [](float a, float b) { return a > b * 0.9996f && a < b * 1.0004f; };
    say("rcpps and rsqrtps", close(near[0], 0.25f) && close(near[3], 1 / 3.f) && close(root[0], 0.5f) && close(root[1], 2) && close(root[2], 0.1f));
    ExitProcess(failures);
}
#endif
