// Our own, for building the C++ library.
#pragma once
#include "corecrt.h"
#include "stdio.h"
#include "time.h"
#include "corecrt_wstdlib.h"
#include "vcruntime_string.h"
#define WCHAR_MIN 0x0000
#define WCHAR_MAX 0xffff
#define WEOF ((wint_t)(0xFFFF))
extern "C" {
_ACRTIMP wint_t __cdecl btowc(int);
_ACRTIMP int __cdecl wctob(wint_t);
_ACRTIMP wint_t __cdecl fgetwc(FILE *);
_ACRTIMP wchar_t *__cdecl fgetws(wchar_t *, int, FILE *);
_ACRTIMP wint_t __cdecl fputwc(wchar_t, FILE *);
_ACRTIMP int __cdecl fputws(const wchar_t *, FILE *);
_ACRTIMP wint_t __cdecl getwc(FILE *);
_ACRTIMP wint_t __cdecl getwchar(void);
_ACRTIMP wint_t __cdecl putwc(wchar_t, FILE *);
_ACRTIMP wint_t __cdecl putwchar(wchar_t);
_ACRTIMP wint_t __cdecl ungetwc(wint_t, FILE *);
_ACRTIMP size_t __cdecl mbrlen(const char *, size_t, mbstate_t *);
_ACRTIMP size_t __cdecl mbrtowc(wchar_t *, const char *, size_t, mbstate_t *);
_ACRTIMP size_t __cdecl mbsrtowcs(wchar_t *, const char **, size_t, mbstate_t *);
_ACRTIMP size_t __cdecl wcrtomb(char *, wchar_t, mbstate_t *);
_ACRTIMP size_t __cdecl wcsrtombs(char *, const wchar_t **, size_t, mbstate_t *);
_ACRTIMP wchar_t *__cdecl wcscpy(wchar_t *, const wchar_t *);
_ACRTIMP wchar_t *__cdecl wcscat(wchar_t *, const wchar_t *);
_ACRTIMP int __cdecl wcscmp(const wchar_t *, const wchar_t *);
_ACRTIMP int __cdecl wcscoll(const wchar_t *, const wchar_t *);
_ACRTIMP size_t __cdecl wcscspn(const wchar_t *, const wchar_t *);
_ACRTIMP size_t __cdecl wcslen(const wchar_t *);
_ACRTIMP wchar_t *__cdecl wcsncat(wchar_t *, const wchar_t *, size_t);
_ACRTIMP int __cdecl wcsncmp(const wchar_t *, const wchar_t *, size_t);
_ACRTIMP wchar_t *__cdecl wcsncpy(wchar_t *, const wchar_t *, size_t);
_ACRTIMP const wchar_t *__cdecl wcspbrk(const wchar_t *, const wchar_t *);
_ACRTIMP size_t __cdecl wcsspn(const wchar_t *, const wchar_t *);
_ACRTIMP wchar_t *__cdecl wcstok(wchar_t *, const wchar_t *, wchar_t **);
_ACRTIMP size_t __cdecl wcsxfrm(wchar_t *, const wchar_t *, size_t);
_ACRTIMP size_t __cdecl wcsftime(wchar_t *, size_t, const wchar_t *, const struct tm *);
_ACRTIMP wchar_t *__cdecl _wcsdup(const wchar_t *);
_ACRTIMP int __cdecl __stdio_common_vfwprintf(unsigned long long, FILE *, const wchar_t *, _locale_t, va_list);
_ACRTIMP int __cdecl __stdio_common_vswprintf(unsigned long long, wchar_t *, size_t, const wchar_t *, _locale_t, va_list);
_ACRTIMP int __cdecl __stdio_common_vfwscanf(unsigned long long, FILE *, const wchar_t *, _locale_t, va_list);
_ACRTIMP int __cdecl __stdio_common_vswscanf(unsigned long long, const wchar_t *, size_t, const wchar_t *, _locale_t, va_list);
inline int __cdecl fwide(FILE *, int mode) { return mode; }
inline int __cdecl mbsinit(const mbstate_t *state) { return !state || !state->_Wchar; }
inline int __cdecl vfwprintf(FILE *f, const wchar_t *format, va_list rest) { return __stdio_common_vfwprintf(0, f, format, nullptr, rest); }
inline int __cdecl vwprintf(const wchar_t *format, va_list rest) { return vfwprintf(stdout, format, rest); }
inline int __cdecl vswprintf(wchar_t *out, size_t room, const wchar_t *format, va_list rest) { return __stdio_common_vswprintf(0, out, room, format, nullptr, rest); }
inline int __cdecl vfwscanf(FILE *f, const wchar_t *format, va_list rest) { return __stdio_common_vfwscanf(0, f, format, nullptr, rest); }
inline int __cdecl vwscanf(const wchar_t *format, va_list rest) { return vfwscanf(stdin, format, rest); }
inline int __cdecl vswscanf(const wchar_t *text, const wchar_t *format, va_list rest) { return __stdio_common_vswscanf(0, text, (size_t)-1, format, nullptr, rest); }
inline int __cdecl fwprintf(FILE *f, const wchar_t *format, ...) { KIT_REST(vfwprintf(f, format, rest)); }
inline int __cdecl wprintf(const wchar_t *format, ...) { KIT_REST(vwprintf(format, rest)); }
inline int __cdecl swprintf(wchar_t *out, size_t room, const wchar_t *format, ...) { KIT_REST(vswprintf(out, room, format, rest)); }
_ACRTIMP int __cdecl __stdio_common_vswprintf_s(unsigned long long, wchar_t *, size_t, const wchar_t *, _locale_t, va_list);
inline int __cdecl swprintf_s(wchar_t *out, size_t room, const wchar_t *format, ...) { KIT_REST(__stdio_common_vswprintf_s(0, out, room, format, nullptr, rest)); }
inline int __cdecl _scwprintf(const wchar_t *format, ...) { KIT_REST(__stdio_common_vswprintf(2, nullptr, 0, format, nullptr, rest)); }
inline int __cdecl fwscanf(FILE *f, const wchar_t *format, ...) { KIT_REST(vfwscanf(f, format, rest)); }
inline int __cdecl wscanf(const wchar_t *format, ...) { KIT_REST(vwscanf(format, rest)); }
inline int __cdecl swscanf(const wchar_t *text, const wchar_t *format, ...) { KIT_REST(vswscanf(text, format, rest)); }
inline wchar_t *__cdecl wmemcpy(wchar_t *to, const wchar_t *from, size_t n) { return static_cast<wchar_t *>(memcpy(to, from, n * 2)); }
inline wchar_t *__cdecl wmemmove(wchar_t *to, const wchar_t *from, size_t n) { return static_cast<wchar_t *>(memmove(to, from, n * 2)); }
inline int __cdecl wmemcmp(const wchar_t *a, const wchar_t *b, size_t n) { for (; n; ++a, ++b, --n) if (*a != *b) return *a < *b ? -1 : 1; return 0; }
inline const wchar_t *__cdecl wmemchr(const wchar_t *a, wchar_t c, size_t n) { for (; n; ++a, --n) if (*a == c) return a; return nullptr; }
inline wchar_t *__cdecl wmemset(wchar_t *a, wchar_t c, size_t n) { for (size_t i = 0; i < n; ++i) a[i] = c; return a; }
}
inline wchar_t *__cdecl wcschr(wchar_t *p, wchar_t c) { return const_cast<wchar_t *>(wcschr(static_cast<const wchar_t *>(p), c)); }
inline wchar_t *__cdecl wcsrchr(wchar_t *p, wchar_t c) { return const_cast<wchar_t *>(wcsrchr(static_cast<const wchar_t *>(p), c)); }
inline wchar_t *__cdecl wcsstr(wchar_t *p, const wchar_t *c) { return const_cast<wchar_t *>(wcsstr(static_cast<const wchar_t *>(p), c)); }
inline wchar_t *__cdecl wcspbrk(wchar_t *p, const wchar_t *c) { return const_cast<wchar_t *>(wcspbrk(static_cast<const wchar_t *>(p), c)); }
inline wchar_t *__cdecl wmemchr(wchar_t *p, wchar_t c, size_t n) { return const_cast<wchar_t *>(wmemchr(static_cast<const wchar_t *>(p), c, n)); }
