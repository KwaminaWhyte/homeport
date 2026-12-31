/* What converted 64-bit programs ask of the processor that needs more than a line of C. */
#include "guest64.h"
#include "processor.c"

#include <stdlib.h>

int guest_div128(uint64_t high, uint64_t low, uint64_t by, uint64_t *quotient, uint64_t *rest)
{
    if (high >= by) return 0; /* also when by is 0 */
    const unsigned __int128 n = (unsigned __int128)high << 64 | low;
    *quotient = (uint64_t)(n / by), *rest = (uint64_t)(n % by);
    return 1;
}
int guest_idiv128(uint64_t high, uint64_t low, uint64_t by, uint64_t *quotient, uint64_t *rest)
{
    const unsigned __int128 n = (unsigned __int128)high << 64 | low, size = (int64_t)high < 0 ? -n : n;
    const uint64_t divisor = (int64_t)by < 0 ? -by : by;
    uint64_t q, r;
    if (!guest_div128((uint64_t)(size >> 64), (uint64_t)size, divisor, &q, &r)) return 0;
    const int negative = (int64_t)(high ^ by) < 0;
    if (q > (uint64_t)INT64_MAX + (uint64_t)negative) return 0;
    *quotient = negative ? -q : q, *rest = (int64_t)high < 0 ? -r : r;
    return 1;
}

#include "newer_instructions.inc"

/* The 512 bytes of fxsave. The x87 numbers go from the top of the stack; which of them are in use is not kept, so all are. */
void guest_fxsave64(const Cpu64 *c, uint64_t address, int wide)
{
    (void)wide; /* the last x87 instruction and its operand, which are not kept either */
    memset((void *)address, 0, 160);
    M16(address) = (uint16_t)c->fcw;
    M16(address + 2) = (uint16_t)FSW;
    M8(address + 4) = 0xff;
    M32(address + 24) = c->mxcsr;
    M32(address + 28) = 0xffff;
    for (uint32_t i = 0; i < 8; ++i) fpu_store80(address + 32 + 16 * i, c->st[(c->top + i) & 7]);
    for (uint32_t i = 0; i < 16; ++i) MX(address + 160 + 16 * i) = c->x[i];
}
void guest_fxrstor64(Cpu64 *c, uint64_t address)
{
    c->fcw = M16(address), c->fsw = M16(address + 2), c->top = c->fsw >> 11 & 7;
    c->mxcsr = M32(address + 24);
    for (uint32_t i = 0; i < 8; ++i) c->st[(c->top + i) & 7] = fpu_load80(address + 32 + 16 * i);
    for (uint32_t i = 0; i < 16; ++i) c->x[i] = MX(address + 160 + 16 * i);
}

/* xsave and its relatives: the 512 bytes of fxsave, a header of 64 that says which parts are there, then the upper halves of the
 * AVX registers. x87 is part 1, SSE part 2, the upper halves part 4. Every part counts as in use. The compact form, whose header
 * says so in its second number, has the same places, as nothing comes between them. */
enum { X87_PART = 1, SSE_PART = 2, AVX_PART = 4, HEADER = 512, HEADER_COMPACT = 520, UPPER_HALVES = 576 };
void guest_xsave64(const Cpu64 *c, uint64_t address, uint32_t parts, int compact)
{
    parts &= 7;
    uint8_t all[512];
    guest_fxsave64(c, (uint64_t)all, 1);
    if (parts & X87_PART) memcpy((void *)address, all, 24), memcpy((void *)(address + 32), all + 32, 128);
    if (parts & (compact ? SSE_PART : SSE_PART | AVX_PART)) memcpy((void *)(address + 24), all + 24, 8);
    if (parts & SSE_PART) memcpy((void *)(address + 160), all + 160, 256);
    if (parts & AVX_PART) memcpy((void *)(address + UPPER_HALVES), c->up, 256);
    M64(address + HEADER) = compact ? parts : (M64(address + HEADER) & ~7ull) | parts;
    if (compact) M64(address + HEADER_COMPACT) = 1ull << 63 | parts;
}
void guest_xrstor64(Cpu64 *c, uint64_t address, uint32_t parts)
{
    static const Cpu64 fresh = {.fcw = 0x37f, .mxcsr = 0x1f80};
    const uint32_t there = (uint32_t)M64(address + HEADER);
    const int compact = M64(address + HEADER_COMPACT) >> 63 != 0;
    const Cpu64 before = *c;
    Cpu64 saved = fresh;
    if (there & (X87_PART | SSE_PART)) guest_fxrstor64(&saved, address);
    const Cpu64 *x87 = !(parts & X87_PART) ? &before : there & X87_PART ? &saved : &fresh;
    c->fcw = x87->fcw, c->fsw = x87->fsw, c->top = x87->top;
    memcpy(c->st, x87->st, sizeof c->st);
    if (parts & SSE_PART) memcpy(c->x, there & SSE_PART ? saved.x : fresh.x, sizeof c->x);
    if (compact) {
        if (parts & SSE_PART) c->mxcsr = there & SSE_PART ? M32(address + 24) : fresh.mxcsr;
    } else if (parts & (SSE_PART | AVX_PART)) c->mxcsr = M32(address + 24);
    if (!(parts & AVX_PART)) return;
    if (there & AVX_PART) memcpy(c->up, (const void *)(address + UPPER_HALVES), sizeof c->up);
    else memset(c->up, 0, sizeof c->up);
}

uint64_t guest_random64(void) /* rdrand and rdseed */
{
    uint64_t out;
    arc4random_buf(&out, sizeof out);
    return out;
}

/* A processor of 2013 (SSE to SSE4.2, AVX, AVX2, FMA, BMI, half precision, AES) with SHA and rdseed, which came a little later.
 * Without guest_offers_avx it is one of 2010. */
int guest_offers_avx = 1;
void guest_cpuid64(uint32_t *eax, uint32_t *ebx, uint32_t *ecx, uint32_t *edx)
{
    const uint32_t question = *eax, part = *ecx, avx = guest_offers_avx ? ~0u : 0;
    static const char name[48] = "Porting kit x86-64 processor";
    *eax = *ebx = *ecx = *edx = 0;
    if (question == 0) *eax = 13, *ebx = 0x756e6547, *edx = 0x49656e69, *ecx = 0x6c65746e; /* GenuineIntel */
    if (question == 1) *eax = avx ? 0x000306c3 : 0x000206a7, *ebx = 0x00000800, *ecx = 0x42982203 | (0x3c401000 & avx), *edx = 0x0f8bfbff;
    if (question == 7 && part == 0) *ebx = 0x200c0200 | (0x128 & avx); /* rep movsb is quick, rdseed, adcx, SHA; BMI1, AVX2, BMI2 */
    if (question == 13 && avx) { /* what xsave keeps, and how much room that takes */
        if (part == 0) *eax = 7, *ebx = *ecx = 832;
        if (part == 1) *eax = 7, *ebx = 832; /* xsaveopt, xsavec, xgetbv with 1 */
        if (part == 2) *eax = 256, *ebx = UPPER_HALVES;
    }
    if (question == 0x80000000u) *eax = 0x80000008u;
    if (question == 0x80000001u) *ecx = 0x00000001 | (0x20 & avx), *edx = 0x28100800; /* lahf, lzcnt; long mode, rdtscp, no-execute, syscall */
    if (question >= 0x80000002u && question <= 0x80000004u) {
        const char *text = name + 16 * (question - 0x80000002u);
        memcpy(eax, text, 4), memcpy(ebx, text + 4, 4), memcpy(ecx, text + 8, 4), memcpy(edx, text + 12, 4);
    }
    if (question == 0x80000006u) *ecx = 0x01006040; /* 256 KB of second cache, in lines of 64 bytes */
    if (question == 0x80000008u) *eax = 0x3027; /* addresses of 39 and 48 bits */
}
