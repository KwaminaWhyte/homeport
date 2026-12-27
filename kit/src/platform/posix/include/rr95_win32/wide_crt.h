/* The C library's wide functions for Windows' 16-bit wchar_t. The Mac's own take 32-bit characters.
 * The compiled part of std::wstring and the wide streams is in src/cxx, for games built with UNICODE. */
#ifndef KIT_WIDE_CRT_H
#define KIT_WIDE_CRT_H

#include <stdarg.h>
#include <stdio.h>
/* Apple's header bans its own wide functions from C with a 16-bit wchar_t, by name. The names are needed here. */
#pragma push_macro("__WCHAR_MAX__")
#undef __WCHAR_MAX__
#define __WCHAR_MAX__ 0x7fffffff
#include <wchar.h>
#pragma pop_macro("__WCHAR_MAX__")

#ifdef __cplusplus
extern "C" {
#endif

size_t kit_wcslen(const wchar_t *text);
wchar_t *kit_wcscpy(wchar_t *out, const wchar_t *text);
wchar_t *kit_wcsncpy(wchar_t *out, const wchar_t *text, size_t count);
wchar_t *kit_wcscat(wchar_t *out, const wchar_t *text);
int kit_wcscmp(const wchar_t *a, const wchar_t *b);
int kit_wcsicmp(const wchar_t *a, const wchar_t *b);
int kit_wtoi(const wchar_t *text);
int kit_wcscpy_s(wchar_t *out, size_t size, const wchar_t *text);
int kit_wcscat_s(wchar_t *out, size_t size, const wchar_t *text);
FILE *kit_wfopen(const wchar_t *path, const wchar_t *mode);
int kit_swprintf(wchar_t *out, size_t count, const wchar_t *format, ...);
int kit_vswprintf(wchar_t *out, size_t count, const wchar_t *format, va_list args);
int kit_snwprintf(wchar_t *out, size_t count, const wchar_t *format, ...);

#define wcslen kit_wcslen
#define wcscpy kit_wcscpy
#define wcsncpy kit_wcsncpy
#define wcscat kit_wcscat
#define wcscmp kit_wcscmp
#define _wcsicmp kit_wcsicmp
#define _wtoi kit_wtoi
#define _wfopen kit_wfopen
#define swprintf kit_swprintf
#define vswprintf kit_vswprintf
#define _snwprintf kit_snwprintf

#ifdef __cplusplus
}
extern "C++" { /* some headers bring this one in from inside extern "C" */
inline int wcscpy_s(wchar_t *out, size_t size, const wchar_t *text) { return kit_wcscpy_s(out, size, text); }
inline int wcscat_s(wchar_t *out, size_t size, const wchar_t *text) { return kit_wcscat_s(out, size, text); }
template <size_t N> inline int wcscpy_s(wchar_t (&out)[N], const wchar_t *text) { return kit_wcscpy_s(out, N, text); }
template <size_t N> inline int wcscat_s(wchar_t (&out)[N], const wchar_t *text) { return kit_wcscat_s(out, N, text); }
}
#else
#define wcscpy_s kit_wcscpy_s
#define wcscat_s kit_wcscat_s
#endif

#endif
