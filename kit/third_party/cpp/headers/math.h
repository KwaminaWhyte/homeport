// Our own, for building the C++ library.
#pragma once
#include "corecrt.h"
typedef float float_t;
typedef double double_t;
extern "C" {
double __cdecl acos(double);
inline float __cdecl acosf(float x) { return static_cast<float>(acos(x)); }
inline long double __cdecl acosl(long double x) { return acos(static_cast<double>(x)); }
double __cdecl asin(double);
inline float __cdecl asinf(float x) { return static_cast<float>(asin(x)); }
inline long double __cdecl asinl(long double x) { return asin(static_cast<double>(x)); }
double __cdecl atan(double);
inline float __cdecl atanf(float x) { return static_cast<float>(atan(x)); }
inline long double __cdecl atanl(long double x) { return atan(static_cast<double>(x)); }
_ACRTIMP double __cdecl ceil(double);
inline float __cdecl ceilf(float x) { return static_cast<float>(ceil(x)); }
inline long double __cdecl ceill(long double x) { return ceil(static_cast<double>(x)); }
double __cdecl cos(double);
inline float __cdecl cosf(float x) { return static_cast<float>(cos(x)); }
inline long double __cdecl cosl(long double x) { return cos(static_cast<double>(x)); }
double __cdecl cosh(double);
inline float __cdecl coshf(float x) { return static_cast<float>(cosh(x)); }
inline long double __cdecl coshl(long double x) { return cosh(static_cast<double>(x)); }
double __cdecl exp(double);
inline float __cdecl expf(float x) { return static_cast<float>(exp(x)); }
inline long double __cdecl expl(long double x) { return exp(static_cast<double>(x)); }
double __cdecl fabs(double);
inline float __cdecl fabsf(float x) { return static_cast<float>(fabs(x)); }
inline long double __cdecl fabsl(long double x) { return fabs(static_cast<double>(x)); }
_ACRTIMP double __cdecl floor(double);
inline float __cdecl floorf(float x) { return static_cast<float>(floor(x)); }
inline long double __cdecl floorl(long double x) { return floor(static_cast<double>(x)); }
double __cdecl log(double);
inline float __cdecl logf(float x) { return static_cast<float>(log(x)); }
inline long double __cdecl logl(long double x) { return log(static_cast<double>(x)); }
double __cdecl log10(double);
inline float __cdecl log10f(float x) { return static_cast<float>(log10(x)); }
inline long double __cdecl log10l(long double x) { return log10(static_cast<double>(x)); }
double __cdecl sin(double);
inline float __cdecl sinf(float x) { return static_cast<float>(sin(x)); }
inline long double __cdecl sinl(long double x) { return sin(static_cast<double>(x)); }
double __cdecl sinh(double);
inline float __cdecl sinhf(float x) { return static_cast<float>(sinh(x)); }
inline long double __cdecl sinhl(long double x) { return sinh(static_cast<double>(x)); }
double __cdecl sqrt(double);
inline float __cdecl sqrtf(float x) { return static_cast<float>(sqrt(x)); }
inline long double __cdecl sqrtl(long double x) { return sqrt(static_cast<double>(x)); }
double __cdecl tan(double);
inline float __cdecl tanf(float x) { return static_cast<float>(tan(x)); }
inline long double __cdecl tanl(long double x) { return tan(static_cast<double>(x)); }
double __cdecl tanh(double);
inline float __cdecl tanhf(float x) { return static_cast<float>(tanh(x)); }
inline long double __cdecl tanhl(long double x) { return tanh(static_cast<double>(x)); }
_ACRTIMP double __cdecl acosh(double);
_ACRTIMP float __cdecl acoshf(float);
inline long double __cdecl acoshl(long double x) { return acosh(static_cast<double>(x)); }
_ACRTIMP double __cdecl asinh(double);
_ACRTIMP float __cdecl asinhf(float);
inline long double __cdecl asinhl(long double x) { return asinh(static_cast<double>(x)); }
_ACRTIMP double __cdecl atanh(double);
_ACRTIMP float __cdecl atanhf(float);
inline long double __cdecl atanhl(long double x) { return atanh(static_cast<double>(x)); }
_ACRTIMP double __cdecl cbrt(double);
_ACRTIMP float __cdecl cbrtf(float);
inline long double __cdecl cbrtl(long double x) { return cbrt(static_cast<double>(x)); }
_ACRTIMP double __cdecl erf(double);
_ACRTIMP float __cdecl erff(float);
inline long double __cdecl erfl(long double x) { return erf(static_cast<double>(x)); }
_ACRTIMP double __cdecl erfc(double);
_ACRTIMP float __cdecl erfcf(float);
inline long double __cdecl erfcl(long double x) { return erfc(static_cast<double>(x)); }
_ACRTIMP double __cdecl exp2(double);
_ACRTIMP float __cdecl exp2f(float);
inline long double __cdecl exp2l(long double x) { return exp2(static_cast<double>(x)); }
_ACRTIMP double __cdecl expm1(double);
_ACRTIMP float __cdecl expm1f(float);
inline long double __cdecl expm1l(long double x) { return expm1(static_cast<double>(x)); }
_ACRTIMP double __cdecl lgamma(double);
_ACRTIMP float __cdecl lgammaf(float);
inline long double __cdecl lgammal(long double x) { return lgamma(static_cast<double>(x)); }
_ACRTIMP double __cdecl log1p(double);
_ACRTIMP float __cdecl log1pf(float);
inline long double __cdecl log1pl(long double x) { return log1p(static_cast<double>(x)); }
_ACRTIMP double __cdecl log2(double);
_ACRTIMP float __cdecl log2f(float);
inline long double __cdecl log2l(long double x) { return log2(static_cast<double>(x)); }
_ACRTIMP double __cdecl logb(double);
_ACRTIMP float __cdecl logbf(float);
inline long double __cdecl logbl(long double x) { return logb(static_cast<double>(x)); }
_ACRTIMP double __cdecl nearbyint(double);
_ACRTIMP float __cdecl nearbyintf(float);
inline long double __cdecl nearbyintl(long double x) { return nearbyint(static_cast<double>(x)); }
_ACRTIMP double __cdecl rint(double);
_ACRTIMP float __cdecl rintf(float);
inline long double __cdecl rintl(long double x) { return rint(static_cast<double>(x)); }
_ACRTIMP double __cdecl round(double);
_ACRTIMP float __cdecl roundf(float);
inline long double __cdecl roundl(long double x) { return round(static_cast<double>(x)); }
_ACRTIMP double __cdecl tgamma(double);
_ACRTIMP float __cdecl tgammaf(float);
inline long double __cdecl tgammal(long double x) { return tgamma(static_cast<double>(x)); }
_ACRTIMP double __cdecl trunc(double);
_ACRTIMP float __cdecl truncf(float);
inline long double __cdecl truncl(long double x) { return trunc(static_cast<double>(x)); }
double __cdecl atan2(double, double);
inline float __cdecl atan2f(float x, float y) { return static_cast<float>(atan2(x, y)); }
inline long double __cdecl atan2l(long double x, long double y) { return atan2(static_cast<double>(x), static_cast<double>(y)); }
double __cdecl fmod(double, double);
inline float __cdecl fmodf(float x, float y) { return static_cast<float>(fmod(x, y)); }
inline long double __cdecl fmodl(long double x, long double y) { return fmod(static_cast<double>(x), static_cast<double>(y)); }
double __cdecl pow(double, double);
inline float __cdecl powf(float x, float y) { return static_cast<float>(pow(x, y)); }
inline long double __cdecl powl(long double x, long double y) { return pow(static_cast<double>(x), static_cast<double>(y)); }
_ACRTIMP double __cdecl copysign(double, double);
_ACRTIMP float __cdecl copysignf(float, float);
inline long double __cdecl copysignl(long double x, long double y) { return copysign(static_cast<double>(x), static_cast<double>(y)); }
_ACRTIMP double __cdecl fdim(double, double);
_ACRTIMP float __cdecl fdimf(float, float);
inline long double __cdecl fdiml(long double x, long double y) { return fdim(static_cast<double>(x), static_cast<double>(y)); }
_ACRTIMP double __cdecl fmax(double, double);
_ACRTIMP float __cdecl fmaxf(float, float);
inline long double __cdecl fmaxl(long double x, long double y) { return fmax(static_cast<double>(x), static_cast<double>(y)); }
_ACRTIMP double __cdecl fmin(double, double);
_ACRTIMP float __cdecl fminf(float, float);
inline long double __cdecl fminl(long double x, long double y) { return fmin(static_cast<double>(x), static_cast<double>(y)); }
_ACRTIMP double __cdecl hypot(double, double);
_ACRTIMP float __cdecl hypotf(float, float);
inline long double __cdecl hypotl(long double x, long double y) { return hypot(static_cast<double>(x), static_cast<double>(y)); }
_ACRTIMP double __cdecl nextafter(double, double);
_ACRTIMP float __cdecl nextafterf(float, float);
inline long double __cdecl nextafterl(long double x, long double y) { return nextafter(static_cast<double>(x), static_cast<double>(y)); }
_ACRTIMP double __cdecl remainder(double, double);
_ACRTIMP float __cdecl remainderf(float, float);
inline long double __cdecl remainderl(long double x, long double y) { return remainder(static_cast<double>(x), static_cast<double>(y)); }
_ACRTIMP double __cdecl frexp(double, int *);
_ACRTIMP double __cdecl ldexp(double, int);
_ACRTIMP double __cdecl modf(double, double *);
_ACRTIMP double __cdecl fma(double, double, double);
_ACRTIMP double __cdecl remquo(double, double, int *);
_ACRTIMP double __cdecl scalbn(double, int);
_ACRTIMP double __cdecl scalbln(double, long);
_ACRTIMP double __cdecl nan(const char *);
_ACRTIMP float __cdecl nanf(const char *);
_ACRTIMP double __cdecl nexttoward(double, long double);
_ACRTIMP float __cdecl nexttowardf(float, long double);
_ACRTIMP int __cdecl ilogb(double);
_ACRTIMP long __cdecl lrint(double);
_ACRTIMP long __cdecl lround(double);
_ACRTIMP long long __cdecl llrint(double);
_ACRTIMP long long __cdecl llround(double);
_ACRTIMP float __cdecl fmaf(float, float, float);
_ACRTIMP float __cdecl remquof(float, float, int *);
_ACRTIMP float __cdecl scalbnf(float, int);
_ACRTIMP float __cdecl scalblnf(float, long);
_ACRTIMP int __cdecl ilogbf(float);
_ACRTIMP long __cdecl lrintf(float);
_ACRTIMP long __cdecl lroundf(float);
_ACRTIMP long long __cdecl llrintf(float);
_ACRTIMP long long __cdecl llroundf(float);
_ACRTIMP short __cdecl _dtest(double *);
_ACRTIMP short __cdecl _fdtest(float *);
_ACRTIMP int __cdecl _dsign(double);
_ACRTIMP int __cdecl _fdsign(float);
_ACRTIMP int __cdecl _ldsign(long double);
_ACRTIMP short __cdecl _ldtest(long double *);
_ACRTIMP short __cdecl _dclass(double);
_ACRTIMP short __cdecl _fdclass(float);
inline float __cdecl frexpf(float x, int *p) { return static_cast<float>(frexp(x, p)); }
inline float __cdecl ldexpf(float x, int p) { return static_cast<float>(ldexp(x, p)); }
inline float __cdecl modff(float x, float *p) { double w; const double r = modf(x, &w); *p = static_cast<float>(w); return static_cast<float>(r); }
inline long double __cdecl frexpl(long double x, int *p) { return frexp(static_cast<double>(x), p); }
inline long double __cdecl ldexpl(long double x, int p) { return ldexp(static_cast<double>(x), p); }
inline long double __cdecl modfl(long double x, long double *p) { double w; const double r = modf(static_cast<double>(x), &w); *p = w; return r; }
inline long double __cdecl fmal(long double x, long double y, long double z) { return fma(static_cast<double>(x), static_cast<double>(y), static_cast<double>(z)); }
inline long double __cdecl remquol(long double x, long double y, int *p) { return remquo(static_cast<double>(x), static_cast<double>(y), p); }
inline long double __cdecl scalbnl(long double x, int p) { return scalbn(static_cast<double>(x), p); }
inline long double __cdecl scalblnl(long double x, long p) { return scalbln(static_cast<double>(x), p); }
inline long double __cdecl nanl(const char *t) { return nan(t); }
inline long double __cdecl nexttowardl(long double x, long double y) { return nexttoward(static_cast<double>(x), y); }
inline int __cdecl ilogbl(long double x) { return ilogb(static_cast<double>(x)); }
inline long __cdecl lrintl(long double x) { return lrint(static_cast<double>(x)); }
inline long __cdecl lroundl(long double x) { return lround(static_cast<double>(x)); }
inline long long __cdecl llrintl(long double x) { return llrint(static_cast<double>(x)); }
inline long long __cdecl llroundl(long double x) { return llround(static_cast<double>(x)); }
}
#define HUGE_VAL ((double)__builtin_huge_val())
#define HUGE_VALF __builtin_huge_valf()
#define HUGE_VALL ((long double)__builtin_huge_val())
#define INFINITY __builtin_huge_valf()
#define NAN __builtin_nanf("0")
// Where the parts of a number lie, in words of 16 bits: IEEE 754.
#define _DOFF 4
#define _DBIAS 0x3fe
#define _DFRAC ((unsigned short)((1 << _DOFF) - 1))
#define _DMASK ((unsigned short)(0x7fff & ~_DFRAC))
#define _DMAX ((unsigned short)((1 << (15 - _DOFF)) - 1))
#define _DSIGN ((unsigned short)0x8000)
#define _FOFF 7
#define _FBIAS 0x7e
#define _FFRAC ((unsigned short)((1 << _FOFF) - 1))
#define _FMASK ((unsigned short)(0x7fff & ~_FFRAC))
#define _FMAX ((unsigned short)((1 << (15 - _FOFF)) - 1))
#define _FSIGN ((unsigned short)0x8000)
#define _LBIAS _DBIAS
#define _LOFF _DOFF
#define _INFCODE 1
#define _NANCODE 2
#define _FINITE (-1)
#define _DENORM (-2)
#define FP_INFINITE _INFCODE
#define FP_NAN _NANCODE
#define FP_NORMAL _FINITE
#define FP_SUBNORMAL _DENORM
#define FP_ZERO 0
#define FP_ILOGB0 (-2147483647 - 1)
#define FP_ILOGBNAN 2147483647
#define MATH_ERRNO 1
#define MATH_ERREXCEPT 2
#define math_errhandling 3
#define _FP_LT 1
#define _FP_EQ 2
#define _FP_GT 4
// The other questions of this kind are in the STL's cmath for this compiler.
inline int fpclassify(float x) noexcept { return _fdtest(&x); }
inline int fpclassify(double x) noexcept { return _dtest(&x); }
inline int fpclassify(long double x) noexcept { return _ldtest(&x); }
inline bool signbit(float x) noexcept { return _fdsign(x) != 0; }
inline bool signbit(double x) noexcept { return _dsign(x) != 0; }
inline bool signbit(long double x) noexcept { return _ldsign(x) != 0; }
