// Our own, for building the C++ library.
#pragma once
#include "corecrt.h"
struct tm { int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst; };
struct timespec { time_t tv_sec; long tv_nsec; };
struct _timespec64 { __time64_t tv_sec; long tv_nsec; };
typedef long clock_t;
#define CLOCKS_PER_SEC ((clock_t)1000)
#define TIME_UTC 1
extern "C" {
_ACRTIMP char *__cdecl asctime(const struct tm *);
_ACRTIMP clock_t __cdecl clock(void);
_ACRTIMP size_t __cdecl strftime(char *, size_t, const char *, const struct tm *);
_ACRTIMP char *__cdecl _ctime64(const __time64_t *);
_ACRTIMP double __cdecl _difftime64(__time64_t, __time64_t);
_ACRTIMP struct tm *__cdecl _gmtime64(const __time64_t *);
_ACRTIMP struct tm *__cdecl _localtime64(const __time64_t *);
_ACRTIMP __time64_t __cdecl _mktime64(struct tm *);
_ACRTIMP __time64_t __cdecl _time64(__time64_t *);
_ACRTIMP int __cdecl _timespec64_get(struct _timespec64 *, int);
inline char *__cdecl ctime(const time_t *t) { return _ctime64(t); }
inline double __cdecl difftime(time_t a, time_t b) { return _difftime64(a, b); }
inline struct tm *__cdecl gmtime(const time_t *t) { return _gmtime64(t); }
inline struct tm *__cdecl localtime(const time_t *t) { return _localtime64(t); }
inline time_t __cdecl mktime(struct tm *t) { return _mktime64(t); }
inline time_t __cdecl time(time_t *t) { return _time64(t); }
inline int __cdecl timespec_get(struct timespec *t, int base) { return _timespec64_get(reinterpret_cast<struct _timespec64 *>(t), base); }
}
