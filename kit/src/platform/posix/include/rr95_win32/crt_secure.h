/* The checked C library calls ("_s"). A copy that does not fit empties the target and returns ERANGE,
 * where Windows calls its invalid parameter handler, which ends the program. */
#ifndef RR95_WIN32_CRT_SECURE_H
#define RR95_WIN32_CRT_SECURE_H

#include "crt.h"

#include <errno.h>
#include <sys/timeb.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int errno_t;
#ifndef _TRUNCATE
#define _TRUNCATE ((size_t)-1)
#endif
#ifndef STRUNCATE
#define STRUNCATE 80
#endif
#define __timeb64 timeb
#define _timeb timeb

errno_t rr95_strcpy_s(char *out, size_t size, const char *text);
errno_t rr95_strcat_s(char *out, size_t size, const char *text);
errno_t rr95_strncpy_s(char *out, size_t size, const char *text, size_t count);
errno_t rr95_strncat_s(char *out, size_t size, const char *text, size_t count);
errno_t rr95_memcpy_s(void *out, size_t size, const void *from, size_t count);
int rr95_sprintf_s(char *out, size_t size, const char *format, ...);
int rr95_vsprintf_s(char *out, size_t size, const char *format, va_list args);
int rr95_snprintf_s(char *out, size_t size, size_t count, const char *format, ...);
int rr95_vsnprintf_s(char *out, size_t size, size_t count, const char *format, va_list args);
errno_t rr95_itoa_s(int value, char *out, size_t size, int radix);
errno_t rr95_localtime_s(struct tm *out, const time_t *time);
errno_t rr95_gmtime_s(struct tm *out, const time_t *time);
errno_t rr95_strdate_s(char *out, size_t size);
errno_t rr95_strtime_s(char *out, size_t size);
errno_t rr95_fopen_s(FILE **out, const char *path, const char *mode);
errno_t rr95_ftime_s(struct timeb *out);

#ifdef __cplusplus
}
/* C++ callers may leave the size out when the target is an array. */
#define RR95_ARRAY template <size_t N> inline
RR95_ARRAY errno_t strcpy_s(char (&out)[N], const char *text) { return rr95_strcpy_s(out, N, text); }
RR95_ARRAY errno_t strcat_s(char (&out)[N], const char *text) { return rr95_strcat_s(out, N, text); }
RR95_ARRAY errno_t strncpy_s(char (&out)[N], const char *text, size_t count) { return rr95_strncpy_s(out, N, text, count); }
RR95_ARRAY errno_t _itoa_s(int value, char (&out)[N], int radix) { return rr95_itoa_s(value, out, N, radix); }
RR95_ARRAY errno_t _strdate_s(char (&out)[N]) { return rr95_strdate_s(out, N); }
RR95_ARRAY errno_t _strtime_s(char (&out)[N]) { return rr95_strtime_s(out, N); }
RR95_ARRAY int _vsnprintf_s(char (&out)[N], size_t count, const char *format, va_list args)
{
    return rr95_vsnprintf_s(out, N, count, format, args);
}
template <size_t N, class... Args> inline int sprintf_s(char (&out)[N], const char *format, Args... args)
{
    return rr95_sprintf_s(out, N, format, args...);
}
template <class... Args> inline int sprintf_s(char *out, size_t size, const char *format, Args... args)
{
    return rr95_sprintf_s(out, size, format, args...);
}
template <class... Args> inline int _snprintf_s(char *out, size_t size, size_t count, const char *format, Args... args)
{
    return rr95_snprintf_s(out, size, count, format, args...);
}
inline errno_t strcpy_s(char *out, size_t size, const char *text) { return rr95_strcpy_s(out, size, text); }
inline errno_t strcat_s(char *out, size_t size, const char *text) { return rr95_strcat_s(out, size, text); }
inline errno_t strncpy_s(char *out, size_t size, const char *text, size_t count) { return rr95_strncpy_s(out, size, text, count); }
inline errno_t _itoa_s(int value, char *out, size_t size, int radix) { return rr95_itoa_s(value, out, size, radix); }
inline errno_t _strdate_s(char *out, size_t size) { return rr95_strdate_s(out, size); }
inline errno_t _strtime_s(char *out, size_t size) { return rr95_strtime_s(out, size); }
inline int _vsnprintf_s(char *out, size_t size, size_t count, const char *format, va_list args)
{
    return rr95_vsnprintf_s(out, size, count, format, args);
}
#undef RR95_ARRAY
#else
#define strcpy_s rr95_strcpy_s
#define strcat_s rr95_strcat_s
#define strncpy_s rr95_strncpy_s
#define sprintf_s rr95_sprintf_s
#define _snprintf_s rr95_snprintf_s
#define _vsnprintf_s rr95_vsnprintf_s
#define _itoa_s rr95_itoa_s
#define _strdate_s rr95_strdate_s
#define _strtime_s rr95_strtime_s
#endif
#define strncat_s rr95_strncat_s
#define memcpy_s rr95_memcpy_s
#define vsprintf_s rr95_vsprintf_s
#define localtime_s rr95_localtime_s
#define _localtime64_s rr95_localtime_s
#define gmtime_s rr95_gmtime_s
#define fopen_s rr95_fopen_s
#define _ftime_s rr95_ftime_s
#define _ftime(out) ((void)rr95_ftime_s(out))
#define _ftime64_s rr95_ftime_s
#define _stprintf_s sprintf_s
#ifdef UNICODE
#define _tcscpy_s wcscpy_s
#define _tcscat_s wcscat_s
#else
#define _tcscpy_s strcpy_s
#define _tcscat_s strcat_s
#endif

#endif
