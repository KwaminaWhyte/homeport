// Our own, for building the C++ library.
#pragma once
#include "corecrt.h"
#include "corecrt_malloc.h"
#include "corecrt_search.h"
#include "corecrt_wstdlib.h"
#include "limits.h"
#include "errno.h"
typedef struct _div_t { int quot, rem; } div_t;
typedef struct _ldiv_t { long quot, rem; } ldiv_t;
typedef struct _lldiv_t { long long quot, rem; } lldiv_t;
#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1
#define RAND_MAX 0x7fff
#define _MAX_PATH 260
#define MB_CUR_MAX ___mb_cur_max_func()
extern "C" {
_ACRTIMP int __cdecl ___mb_cur_max_func(void);
_ACRTIMP int __cdecl abs(int);
_ACRTIMP long __cdecl labs(long);
_ACRTIMP long long __cdecl llabs(long long);
__declspec(noreturn) _ACRTIMP void __cdecl abort(void);
__declspec(noreturn) _ACRTIMP void __cdecl exit(int);
__declspec(noreturn) _ACRTIMP void __cdecl _exit(int);
__declspec(noreturn) _ACRTIMP void __cdecl _Exit(int);
__declspec(noreturn) _ACRTIMP void __cdecl quick_exit(int);
int __cdecl atexit(void(__cdecl *)(void));
int __cdecl at_quick_exit(void(__cdecl *)(void));
_ACRTIMP double __cdecl atof(const char *);
_ACRTIMP int __cdecl atoi(const char *);
_ACRTIMP long __cdecl atol(const char *);
_ACRTIMP long long __cdecl atoll(const char *);
_ACRTIMP div_t __cdecl div(int, int);
_ACRTIMP ldiv_t __cdecl ldiv(long, long);
_ACRTIMP lldiv_t __cdecl lldiv(long long, long long);
_ACRTIMP unsigned short __cdecl _byteswap_ushort(unsigned short);
_ACRTIMP unsigned long __cdecl _byteswap_ulong(unsigned long);
_ACRTIMP unsigned long long __cdecl _byteswap_uint64(unsigned long long);
_ACRTIMP int __cdecl mblen(const char *, size_t);
_ACRTIMP size_t __cdecl mbstowcs(wchar_t *, const char *, size_t);
_ACRTIMP int __cdecl mbtowc(wchar_t *, const char *, size_t);
_ACRTIMP size_t __cdecl wcstombs(char *, const wchar_t *, size_t);
_ACRTIMP int __cdecl wctomb(char *, wchar_t);
_ACRTIMP int __cdecl rand(void);
_ACRTIMP void __cdecl srand(unsigned int);
_ACRTIMP errno_t __cdecl rand_s(unsigned int *);
_ACRTIMP double __cdecl strtod(const char *, char **);
_ACRTIMP float __cdecl strtof(const char *, char **);
_ACRTIMP long double __cdecl strtold(const char *, char **);
_ACRTIMP long __cdecl strtol(const char *, char **, int);
_ACRTIMP long long __cdecl strtoll(const char *, char **, int);
_ACRTIMP unsigned long __cdecl strtoul(const char *, char **, int);
_ACRTIMP unsigned long long __cdecl strtoull(const char *, char **, int);
_ACRTIMP char *__cdecl getenv(const char *);
_ACRTIMP int __cdecl system(const char *);
typedef void(__cdecl *_onexit_t_)(void);
}
inline long __cdecl abs(long x) noexcept { return labs(x); }
inline long long __cdecl abs(long long x) noexcept { return llabs(x); }
inline ldiv_t __cdecl div(long a, long b) noexcept { return ldiv(a, b); }
inline lldiv_t __cdecl div(long long a, long long b) noexcept { return lldiv(a, b); }
