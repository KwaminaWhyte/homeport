// Numbers, sorting and blocks of memory in Microsoft's C library, for bridge64_crt.cpp and bridge_crt.cpp.
#include "crt_plain.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

static int own__fpclass(double x)
{
    const bool minus = std::signbit(x);
    switch (std::fpclassify(x)) {
    case FP_NAN: return 2;
    case FP_INFINITE: return minus ? 4 : 0x200;
    case FP_NORMAL: return minus ? 8 : 0x100;
    case FP_SUBNORMAL: return minus ? 0x10 : 0x80;
    default: return minus ? 0x20 : 0x40;
    }
}

static int own_memcpy_s(void *to, size_t room, const void *from, size_t count)
{
    if (count > room) return std::memset(to, 0, room), ERANGE;
    return std::memmove(to, from, count), 0;
}
static int own_memmove_s(void *to, size_t room, const void *from, size_t count) { return own_memcpy_s(to, room, from, count); }
static int own__memicmp(const char *a, const char *b, size_t count) { return compared64(a, b, count, true, false); }

// A heap sort, which gives every function a last element, even one that contradicts itself.
template <class Less> static void sort(char *base, size_t count, size_t size, Less less)
{
    auto swap = [&](size_t a, size_t b) { std::swap_ranges(base + a * size, base + (a + 1) * size, base + b * size); };
    auto sink = [&](size_t at, size_t end) {
        for (size_t child; (child = at * 2 + 1) < end; at = child) {
            if (child + 1 < end && less(base + child * size, base + (child + 1) * size)) ++child;
            if (!less(base + at * size, base + child * size)) return;
            swap(at, child);
        }
    };
    for (size_t i = count / 2; i-- > 0;) sink(i, count);
    for (size_t end = count; end-- > 1;) swap(0, end), sink(0, end);
}

static int own_abs(int x) { return x < 0 ? static_cast<int>(0u - static_cast<unsigned>(x)) : x; }
static int64_t own_llabs(int64_t x) { return x < 0 ? static_cast<int64_t>(0ull - static_cast<uint64_t>(x)) : x; }
struct Div { int quotient, rest; };
static Div own_div(int a, int b) { return {a / b, a % b}; }
static unsigned own__rotl(unsigned x, int n) { return x << (n & 31) | x >> (-n & 31); }
static unsigned own__rotr(unsigned x, int n) { return x >> (n & 31) | x << (-n & 31); }
static uint64_t own__rotl64(uint64_t x, int n) { return x << (n & 63) | x >> (-n & 63); }
static uint64_t own__rotr64(uint64_t x, int n) { return x >> (n & 63) | x << (-n & 63); }
static unsigned own__byteswap_ulong(unsigned x) { return __builtin_bswap32(x); }
static uint16_t own__byteswap_ushort(uint16_t x) { return __builtin_bswap16(x); }
static uint64_t own__byteswap_uint64(uint64_t x) { return __builtin_bswap64(x); }

static double own_modf(double x, double *whole) { return std::modf(x, whole); }
static float own_modff(float x, float *whole) { return std::modf(x, whole); }
static double own_frexp(double x, int *power) { return std::frexp(x, power); }
static double own_ldexp(double x, int power) { return std::ldexp(x, power); }
static float own_ldexpf(float x, int power) { return std::ldexp(x, power); }
static double own__hypot(double x, double y) { return std::hypot(x, y); }
static float own__hypotf(float x, float y) { return std::hypot(x, y); }
static double own__copysign(double x, double y) { return std::copysign(x, y); }
static int own__finite(double x) { return std::isfinite(x); }
static int own__isnan(double x) { return std::isnan(x); }
static int own__dsign(double x) { return std::signbit(x) ? 0x8000 : 0; }
static int own__fdsign(float x) { return std::signbit(x) ? 0x8000 : 0; }
static short own__dclass(double x) { return static_cast<short>(std::isnan(x) ? 2 : std::isinf(x) ? 1 : x == 0 ? 0 : std::isnormal(x) ? -1 : -2); }
static short own__fdclass(float x) { return static_cast<short>(std::isnan(x) ? 2 : std::isinf(x) ? 1 : x == 0 ? 0 : std::isnormal(x) ? -1 : -2); }
static int own_lround(double x) { return static_cast<int>(std::lround(x)); }
static int own_lroundf(float x) { return static_cast<int>(std::lround(x)); }
static int own_lrint(double x) { return static_cast<int>(std::lrint(x)); }
static int64_t own_llround(double x) { return std::llround(x); }
static int64_t own_llrint(double x) { return std::llrint(x); }

static double own__nextafter(double x, double y) { return std::nextafter(x, y); }
static double own__chgsign(double x) { return -x; }
static int own__finitef(float x) { return std::isfinite(x); }
static int own__isnanf(float x) { return std::isnan(x); }
static short own__dtest(const double *x) { return own__dclass(*x); }
static short own__fdtest(const float *x) { return own__fdclass(*x); }
static double own_logb(double x) { return std::logb(x); }
static float own_logbf(float x) { return std::logb(x); }
static int own_ilogb(double x) { return std::ilogb(x); }
static int own_ilogbf(float x) { return std::ilogb(x); }
static double own_scalbn(double x, int power) { return std::scalbn(x, power); }
static float own_scalbnf(float x, int power) { return std::scalbn(x, power); }
static double own_remquo(double x, double y, int *part) { return std::remquo(x, y, part); }
static double own_nan(const char *) { return std::nan(""); }
static double own_fma(double x, double y, double z) { return std::fma(x, y, z); }
static float own_fmaf(float x, float y, float z) { return std::fma(x, y, z); }
static int own_lrintf(float x) { return static_cast<int>(std::lrint(x)); }
static int64_t own_llroundf(float x) { return std::llround(x); }
static int64_t own_llrintf(float x) { return std::llrint(x); }
struct LongDiv { int64_t quotient, rest; };
static LongDiv own_lldiv(int64_t a, int64_t b) { return {a / b, a % b}; }
