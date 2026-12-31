/* Floating point and processor questions that need more than a line of C. processor64.c includes this file for 64-bit programs. */
#ifdef CONVERT_GUEST64_H
typedef Cpu64 Cpu;
typedef uint64_t Address;
#else
#include "guest.h"
typedef uint32_t Address;
#endif

#include <math.h>
#include <string.h>

static double round_as(uint32_t mode, double value)
{
    switch (mode & 3) {
    case 0: return nearbyint(value);
    case 1: return floor(value);
    case 2: return ceil(value);
    default: return trunc(value);
    }
}
double fpu_round_slowly(const Cpu *c, double value) { return round_as(c->fcw >> 10, value); }
#ifdef CONVERT_GUEST64_H
double sse_round_slowly64(const Cpu *c, double value) { return round_as(c->mxcsr >> 13, value); }
#else
double sse_round(const Cpu *c, double value) { return round_as(c->mxcsr >> 13, value); }

int64_t fpu_int(double value, int bits)
{
    double limit = ldexp(1, bits - 1);
    if (!(value >= -limit && value < limit)) return bits == 64 ? INT64_MIN : -((int64_t)1 << (bits - 1));
    return (int64_t)value;
}
#endif

/* The 80-bit form: 64 bits of number with its leading 1 written out, then the sign and 15 bits of exponent. */
double fpu_load80(Address address)
{
    uint64_t number = M64(address);
    int high = M16(address + 8), exponent = high & 0x7fff;
    double value = exponent == 0x7fff ? INFINITY : ldexp((double)number, exponent - 16383 - 63);
    if (exponent == 0x7fff && number << 1) { /* not a number: it keeps its upper bits, and is a quiet one afterwards */
        const uint64_t bits = 0x7ff8000000000000u | number << 1 >> 12;
        memcpy(&value, &bits, sizeof value);
    }
    return high & 0x8000 ? -value : value;
}
void fpu_store80(Address address, double value)
{
    int exponent = 0;
    uint64_t number = 0;
    if (isnan(value)) {
        memcpy(&number, &value, sizeof number);
        number = 0xc000000000000000u | number << 11, exponent = 0x7fff;
    }
    else if (isinf(value)) number = 0x8000000000000000u, exponent = 0x7fff;
    else if (value != 0) {
        number = (uint64_t)ldexp(frexp(fabs(value), &exponent), 64);
        exponent += 16382;
    }
    M64(address) = number;
    M16(address + 8) = (uint16_t)(exponent | (signbit(value) ? 0x8000 : 0));
}

/* Packed decimal: eighteen digits, the lowest in the first nibble, and the sign in the last byte. */
double fpu_load_bcd(Address address)
{
    double value = 0, place = 1;
    for (int i = 0; i < 9; ++i) {
        uint8_t byte = M8(address + i);
        value += (byte & 0x0f) * place;
        place *= 10;
        value += (byte >> 4) * place;
        place *= 10;
    }
    return M8(address + 9) & 0x80 ? -value : value;
}
void fpu_store_bcd(const Cpu *c, Address address, double value)
{
    double rounded = fabs(fpu_round(c, value));
    if (!(rounded < 1e18)) { /* the processor's mark for a number that does not fit */
        M64(address) = 0xc000000000000000u;
        M16(address + 8) = 0xffff;
        return;
    }
    uint64_t number = (uint64_t)rounded;
    for (int i = 0; i < 9; ++i) {
        uint8_t low = (uint8_t)(number % 10);
        number /= 10;
        uint8_t high = (uint8_t)(number % 10);
        number /= 10;
        M8(address + i) = (uint8_t)(low | high << 4);
    }
    M8(address + 9) = signbit(value) ? 0x80 : 0x00;
}

void fpu_load_env(Cpu *c, Address address)
{
    c->fcw = M16(address);
    c->fsw = M16(address + 4);
    c->top = c->fsw >> 11 & 7;
}
void fpu_store_env(const Cpu *c, Address address)
{
    memset(&M8(address), 0, 28);
    M32(address) = 0xffff0000u | c->fcw;
    M32(address + 4) = 0xffff0000u | (c->fsw & 0xc7ffu) | c->top << 11;
    M32(address + 8) = 0xffffffffu;
    ((Cpu *)c)->fcw |= 0x3f; /* the processor masks all exceptions when it has written this */
}
void fpu_save(Cpu *c, Address address)
{
    fpu_store_env(c, address);
    for (uint32_t i = 0; i < 8; ++i) fpu_store80(address + 28 + 10 * i, c->st[(c->top + i) & 7]);
    c->fcw = 0x37f, c->fsw = 0, c->top = 0;
}
void fpu_restore(Cpu *c, Address address)
{
    fpu_load_env(c, address);
    for (uint32_t i = 0; i < 8; ++i) c->st[(c->top + i) & 7] = fpu_load80(address + 28 + 10 * i);
}

#ifndef CONVERT_GUEST64_H
/* A processor with SSE2 and nothing newer, so programs keep to instructions the converter knows. */
void guest_cpuid(uint32_t *eax, uint32_t *ebx, uint32_t *ecx, uint32_t *edx)
{
    uint32_t question = *eax;
    *eax = *ebx = *ecx = *edx = 0;
    if (question == 0) *eax = 1, *ebx = 0x756e6547, *edx = 0x49656e69, *ecx = 0x6c65746e; /* GenuineIntel */
    if (question == 1) *eax = 0x0f24, *edx = 0x07808111; /* x87, time stamp, cmpxchg8b, cmov, MMX, FXSR, SSE, SSE2 */
}
#endif
