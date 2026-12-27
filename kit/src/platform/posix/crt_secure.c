/* The checked C library calls, and the floating point control word. */
#include "internal.h"

#include <fenv.h>
#include <stdio.h>
#include <stdlib.h>

errno_t rr95_strncpy_s(char *out, size_t size, const char *text, size_t count)
{
    if (!out || !size) return EINVAL;
    out[0] = 0;
    if (!text) return EINVAL;
    size_t length = strnlen(text, count == _TRUNCATE ? size : count);
    bool cut = count == _TRUNCATE && length >= size;
    if (cut) length = size - 1;
    if (length >= size) return ERANGE;
    memcpy(out, text, length);
    out[length] = 0;
    return cut ? STRUNCATE : 0;
}

errno_t rr95_strcpy_s(char *out, size_t size, const char *text)
{
    return rr95_strncpy_s(out, size, text, text ? strlen(text) : 0);
}

errno_t rr95_strncat_s(char *out, size_t size, const char *text, size_t count)
{
    size_t used = out ? strnlen(out, size) : size;
    if (used == size) return EINVAL;
    errno_t result = rr95_strncpy_s(out + used, size - used, text, count);
    if (result && result != STRUNCATE) out[0] = 0;
    return result;
}

errno_t rr95_strcat_s(char *out, size_t size, const char *text)
{
    return rr95_strncat_s(out, size, text, text ? strlen(text) : 0);
}

errno_t rr95_memcpy_s(void *out, size_t size, const void *from, size_t count)
{
    if (!count) return 0;
    if (!out) return EINVAL;
    if (!from || count > size) return memset(out, 0, size), from ? ERANGE : EINVAL;
    memmove(out, from, count);
    return 0;
}

int rr95_vsnprintf_s(char *out, size_t size, size_t count, const char *format, va_list args)
{
    if (!out || !size || !format) return -1;
    size_t room = count != _TRUNCATE && count < size ? count + 1 : size;
    int length = vsnprintf(out, room, format, args);
    if (length >= 0 && (size_t)length < room) return length;
    /* Cut to count, or by _TRUNCATE, the text stays; a text larger than the whole target does not. */
    if (count != _TRUNCATE && count >= size) out[0] = 0;
    return -1;
}

int rr95_vsprintf_s(char *out, size_t size, const char *format, va_list args)
{
    return rr95_vsnprintf_s(out, size, size, format, args);
}

int rr95_sprintf_s(char *out, size_t size, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int length = rr95_vsprintf_s(out, size, format, args);
    va_end(args);
    return length;
}

int rr95_snprintf_s(char *out, size_t size, size_t count, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int length = rr95_vsnprintf_s(out, size, count, format, args);
    va_end(args);
    return length;
}

errno_t rr95_itoa_s(int value, char *out, size_t size, int radix)
{
    char digits[40];
    if (!out || !size || radix < 2 || radix > 36) return EINVAL;
    rr95_itoa(value, digits, radix);
    return rr95_strcpy_s(out, size, digits);
}

errno_t rr95_localtime_s(struct tm *out, const time_t *time) { return out && time && localtime_r(time, out) ? 0 : EINVAL; }
errno_t rr95_gmtime_s(struct tm *out, const time_t *time) { return out && time && gmtime_r(time, out) ? 0 : EINVAL; }

static errno_t now_text(char *out, size_t size, const char *format)
{
    time_t now = time(NULL);
    struct tm local;
    char text[16];
    localtime_r(&now, &local);
    strftime(text, sizeof text, format, &local);
    return rr95_strcpy_s(out, size, text);
}

errno_t rr95_strdate_s(char *out, size_t size) { return now_text(out, size, "%m/%d/%y"); }
errno_t rr95_strtime_s(char *out, size_t size) { return now_text(out, size, "%H:%M:%S"); }

errno_t rr95_fopen_s(FILE **out, const char *path, const char *mode)
{
    if (!out || !path || !mode) return EINVAL;
    *out = rr95_posix_fopen(path, mode);
    return *out ? 0 : errno;
}

errno_t rr95_ftime_s(struct timeb *out)
{
    struct timespec now;
    struct tm local;
    if (!out) return EINVAL;
    clock_gettime(CLOCK_REALTIME, &now);
    localtime_r(&now.tv_sec, &local);
    bool summer = local.tm_isdst > 0;
    *out = (struct timeb){.time = now.tv_sec, .millitm = (unsigned short)(now.tv_nsec / 1000000),
                          .timezone = (short)(-local.tm_gmtoff / 60 + (summer ? 60 : 0)), .dstflag = summer};
    return 0;
}

/* The rounding mode acts. Precision and exception masks are kept and given back, but doubles here always
 * have 53 bits and nothing traps, as on 64-bit Windows. */
unsigned int rr95_controlfp(unsigned int value, unsigned int mask)
{
    static _Thread_local unsigned int control = _CW_DEFAULT;
    static const int modes[] = {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO};
    control = (control & ~mask) | (value & mask);
    if (mask & _MCW_RC) fesetround(modes[(control & _MCW_RC) >> 8]);
    return control;
}
