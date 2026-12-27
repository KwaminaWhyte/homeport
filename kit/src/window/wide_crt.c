/* Text functions for 16-bit characters, with the Windows C library's format codes. */
#include "kit.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../platform/posix/internal.h"

size_t kit_wcslen(const WCHAR *text)
{
    size_t length = 0;
    while (text[length]) ++length;
    return length;
}

WCHAR *kit_wcscpy(WCHAR *out, const WCHAR *text) { return memcpy(out, text, (kit_wcslen(text) + 1) * sizeof *text); }

WCHAR *kit_wcsncpy(WCHAR *out, const WCHAR *text, size_t count)
{
    for (size_t i = 0; i < count; ++i) out[i] = *text ? *text++ : 0;
    return out;
}

WCHAR *kit_wcscat(WCHAR *out, const WCHAR *text)
{
    kit_wcscpy(out + kit_wcslen(out), text);
    return out;
}

static int compare(const WCHAR *a, const WCHAR *b, bool fold)
{
    for (;; ++a, ++b) {
        int x = *a, y = *b;
        if (fold && x >= 'A' && x <= 'Z') x += 32;
        if (fold && y >= 'A' && y <= 'Z') y += 32;
        if (x != y || !x) return (x > y) - (x < y);
    }
}

int kit_wcscmp(const WCHAR *a, const WCHAR *b) { return compare(a, b, false); }
int kit_wcsicmp(const WCHAR *a, const WCHAR *b) { return compare(a, b, true); }

LPWSTR WINAPI lstrcpyW(LPWSTR out, LPCWSTR text) { return kit_wcscpy(out, text); }
LPWSTR WINAPI lstrcatW(LPWSTR out, LPCWSTR text) { return kit_wcscat(out, text); }
int WINAPI lstrcmpW(LPCWSTR a, LPCWSTR b) { return kit_wcscmp(a ? a : (WCHAR[]){0}, b ? b : (WCHAR[]){0}); }
int WINAPI lstrcmpiW(LPCWSTR a, LPCWSTR b) { return kit_wcsicmp(a ? a : (WCHAR[]){0}, b ? b : (WCHAR[]){0}); }

int kit_wtoi(const WCHAR *text)
{
    char digits[32];
    size_t used = 0;
    while (*text == ' ' || (*text >= '\t' && *text <= '\r')) ++text;
    while (used < sizeof digits - 1 && *text && *text < 0x80) digits[used++] = (char)*text++;
    digits[used] = 0;
    return atoi(digits);
}

int kit_wcscpy_s(WCHAR *out, size_t size, const WCHAR *text)
{
    if (!out || !size) return EINVAL;
    size_t length = text ? kit_wcslen(text) : size;
    if (length >= size) return *out = 0, text ? ERANGE : EINVAL;
    memcpy(out, text, (length + 1) * sizeof *text);
    return 0;
}

int kit_wcscat_s(WCHAR *out, size_t size, const WCHAR *text)
{
    size_t used = 0;
    if (!out || !size) return EINVAL;
    while (used < size && out[used]) ++used;
    int result = used < size ? kit_wcscpy_s(out + used, size - used, text) : EINVAL;
    if (result) *out = 0;
    return result;
}

FILE *kit_wfopen(const WCHAR *path, const WCHAR *mode)
{
    char plain[MAX_PATH * 3], how[16];
    if (!WideCharToMultiByte(CP_ACP, 0, path, -1, plain, sizeof plain, NULL, NULL) ||
        !WideCharToMultiByte(CP_ACP, 0, mode, -1, how, sizeof how, NULL, NULL)) return NULL;
    return fopen(plain, how);
}

typedef struct Output { WCHAR *text; size_t room, length; } Output;

static void put(Output *out, WCHAR value)
{
    if (out->length < out->room) out->text[out->length] = value;
    ++out->length;
}

static void put_text(Output *out, const WCHAR *wide, const char *narrow, int width, int precision, bool left)
{
    WCHAR buffer[1024];
    static const WCHAR null_text[] = {'(', 'n', 'u', 'l', 'l', ')', 0};
    if (narrow) {
        size_t bytes = precision < 0 ? strlen(narrow) : strnlen(narrow, (size_t)precision);
        int made = rr95_acp_to_wide(narrow, (int)min(bytes, sizeof buffer / sizeof *buffer - 1), buffer, sizeof buffer / sizeof *buffer);
        buffer[max(made, 0)] = 0;
        wide = buffer;
    }
    if (!wide) wide = null_text;
    int length = 0;
    while ((precision < 0 || length < precision) && wide[length]) ++length;
    for (int i = length; !left && i < width; ++i) put(out, ' ');
    for (int i = 0; i < length; ++i) put(out, wide[i]);
    for (int i = length; left && i < width; ++i) put(out, ' ');
}

/* Returns the whole length, and writes as much of it as there is room for. In these functions a plain %s
 * or %c is wide and %S, %hs, %C or %hc narrow, and a long is 32 bits. */
static size_t format_wide(WCHAR *text, size_t room, const WCHAR *format, va_list args)
{
    Output out = {text, room, 0};
    while (*format) {
        if (*format != '%') {
            put(&out, *format++);
            continue;
        }
        char spec[24] = "%";
        size_t used = 1;
        bool left = false, narrow = false, big = false;
        int width = 0, precision = -1;
        for (++format; *format && *format < 128 && strchr("-+ #0", *format); ++format) {
            left |= *format == '-';
            if (used < 7) spec[used++] = (char)*format;
        }
        if (*format == '*') {
            if ((width = va_arg(args, int)) < 0) left = true, width = -width, spec[used++] = '-';
            ++format;
        } else while (*format >= '0' && *format <= '9') width = width * 10 + *format++ - '0';
        if (*format == '.') {
            precision = 0;
            if (*++format == '*') precision = va_arg(args, int), ++format;
            else while (*format >= '0' && *format <= '9') precision = precision * 10 + *format++ - '0';
        }
        if (format[0] == 'I' && format[1] == '6' && format[2] == '4') big = true, format += 3;
        else if (format[0] == 'I' && format[1] == '3' && format[2] == '2') format += 3;
        else if (format[0] == 'I') big = true, ++format;
        else if (format[0] == 'l' && format[1] == 'l') big = true, format += 2;
        else if (*format == 'h') narrow = true, ++format;
        else if (*format == 'l' || *format == 'w') ++format;
        else if (*format == 'S' || *format == 'C') narrow = true;
        WCHAR kind = *format;
        if (!kind) break;
        ++format;
        char number[512];
        switch (kind) {
        case 's': case 'S':
            if (narrow) {
                const char *value = va_arg(args, const char *);
                put_text(&out, NULL, value, width, precision, left);
            } else put_text(&out, va_arg(args, const WCHAR *), NULL, width, precision, left);
            continue;
        case 'c': case 'C': {
            int value = va_arg(args, int);
            char one[2] = {(char)value, 0};
            WCHAR wide[2] = {(WCHAR)value, 0};
            put_text(&out, narrow ? NULL : wide, narrow ? one : NULL, width, -1, left);
            continue;
        }
        case 'd': case 'i': case 'u': case 'x': case 'X': case 'o':
            snprintf(spec + used, sizeof spec - used, big ? "*.*ll%c" : "*.*%c", kind);
            if (big) snprintf(number, sizeof number, spec, width, precision, va_arg(args, long long));
            else {
                int value = va_arg(args, int);
                if (narrow) value = kind == 'd' || kind == 'i' ? (short)value : (unsigned short)value;
                snprintf(number, sizeof number, spec, width, precision, value);
            }
            break;
        case 'p': snprintf(number, sizeof number, "%016llX", (unsigned long long)(uintptr_t)va_arg(args, void *)); break;
        case 'e': case 'E': case 'f': case 'g': case 'G':
            snprintf(spec + used, sizeof spec - used, "*.*%c", kind);
            snprintf(number, sizeof number, spec, width, precision, va_arg(args, double));
            break;
        default: put(&out, kind); continue;
        }
        for (const char *c = number; *c; ++c) put(&out, (WCHAR)*c);
    }
    return out.length;
}

int kit_vswprintf(WCHAR *out, size_t count, const WCHAR *format, va_list args)
{
    if (!count) return -1;
    size_t length = format_wide(out, count, format, args);
    out[min(length, count - 1)] = 0;
    return length < count ? (int)length : -1;
}

int kit_swprintf(WCHAR *out, size_t count, const WCHAR *format, ...)
{
    va_list args;
    va_start(args, format);
    int length = kit_vswprintf(out, count, format, args);
    va_end(args);
    return length;
}

/* Leaves the text without its end when it does not fit, as Windows does. */
int kit_snwprintf(WCHAR *out, size_t count, const WCHAR *format, ...)
{
    va_list args;
    va_start(args, format);
    size_t length = format_wide(out, count, format, args);
    va_end(args);
    if (length < count) out[length] = 0;
    return length <= count ? (int)length : -1;
}

int WINAPI wvsprintfW(LPWSTR out, LPCWSTR format, va_list args)
{
    size_t length = format_wide(out, 1024, format, args);
    out[min(length, 1024u)] = 0;
    return (int)min(length, 1024u);
}

int WINAPI wsprintfW(LPWSTR out, LPCWSTR format, ...)
{
    va_list args;
    va_start(args, format);
    int length = wvsprintfW(out, format, args);
    va_end(args);
    return length;
}
