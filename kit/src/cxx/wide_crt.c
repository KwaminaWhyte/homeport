/* The wide C library for a 16-bit wchar_t. The system's own is built for a 32-bit one. These have the
 * standard names, so the game finds them first; they are linked only into programs built with UNICODE. */
#include <windows.h>
#include <wchar.h>
#include <wctype.h>

/* The kit gives games its own names for some of these. The C++ library calls the real ones, made here. */
#undef wcslen
#undef wcscpy
#undef wcsncpy
#undef wcscat
#undef wcscmp
#undef _wcsicmp
#undef _wtoi
#undef _wfopen
#undef swprintf
#undef vswprintf
#undef _snwprintf
#undef wcscpy_s
#undef wcscat_s

size_t wcslen(const wchar_t *text)
{
    size_t length = 0;
    while (text[length]) ++length;
    return length;
}

size_t wcsnlen(const wchar_t *text, size_t most)
{
    size_t length = 0;
    while (length < most && text[length]) ++length;
    return length;
}

wchar_t *wmemcpy(wchar_t *out, const wchar_t *in, size_t count) { return memcpy(out, in, count * sizeof *out); }
wchar_t *wmemmove(wchar_t *out, const wchar_t *in, size_t count) { return memmove(out, in, count * sizeof *out); }

wchar_t *wmemset(wchar_t *out, wchar_t value, size_t count)
{
    for (size_t i = 0; i < count; ++i) out[i] = value;
    return out;
}

int wmemcmp(const wchar_t *a, const wchar_t *b, size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
    }
    return 0;
}

wchar_t *wmemchr(const wchar_t *text, wchar_t wanted, size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        if (text[i] == wanted) return (wchar_t *)text + i;
    }
    return NULL;
}

wchar_t *wcscpy(wchar_t *out, const wchar_t *text) { return wmemcpy(out, text, wcslen(text) + 1); }
wchar_t *wcscat(wchar_t *out, const wchar_t *text) { return wcscpy(out + wcslen(out), text), out; }

wchar_t *wcsncpy(wchar_t *out, const wchar_t *text, size_t count)
{
    size_t length = wcsnlen(text, count);
    wmemcpy(out, text, length);
    wmemset(out + length, 0, count - length);
    return out;
}

wchar_t *wcsncat(wchar_t *out, const wchar_t *text, size_t count)
{
    size_t used = wcslen(out), length = wcsnlen(text, count);
    wmemcpy(out + used, text, length);
    out[used + length] = 0;
    return out;
}

int wcsncmp(const wchar_t *a, const wchar_t *b, size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
        if (!a[i]) break;
    }
    return 0;
}

int wcscmp(const wchar_t *a, const wchar_t *b) { return wcsncmp(a, b, SIZE_MAX); }

static wchar_t lower(wchar_t c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

int _wcsnicmp(const wchar_t *a, const wchar_t *b, size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        if (lower(a[i]) != lower(b[i])) return lower(a[i]) < lower(b[i]) ? -1 : 1;
        if (!a[i]) break;
    }
    return 0;
}

int _wcsicmp(const wchar_t *a, const wchar_t *b) { return _wcsnicmp(a, b, SIZE_MAX); }

wchar_t *wcschr(const wchar_t *text, wchar_t wanted) { return wmemchr(text, wanted, wcslen(text) + 1); }

wchar_t *wcsrchr(const wchar_t *text, wchar_t wanted)
{
    for (size_t i = wcslen(text) + 1; i-- > 0;) {
        if (text[i] == wanted) return (wchar_t *)text + i;
    }
    return NULL;
}

wchar_t *wcsstr(const wchar_t *text, const wchar_t *wanted)
{
    size_t length = wcslen(wanted);
    for (;; ++text) {
        if (!wcsncmp(text, wanted, length)) return (wchar_t *)text;
        if (!*text) return NULL;
    }
}

/* Numbers are ASCII, so the narrow functions read them. */
static void number_text(const wchar_t *text, char out[128])
{
    size_t i = 0;
    for (; i < 127 && text[i] && text[i] < 0x80; ++i) out[i] = (char)text[i];
    out[i] = 0;
}

#define NUMBER(type, call)                               \
    {                                                    \
        char narrow[128], *stop;                         \
        number_text(text, narrow);                       \
        type value = call;                               \
        if (end) *end = (wchar_t *)text + (stop - narrow); \
        return value;                                    \
    }
long wcstol(const wchar_t *text, wchar_t **end, int base) NUMBER(long, strtol(narrow, &stop, base))
unsigned long wcstoul(const wchar_t *text, wchar_t **end, int base) NUMBER(unsigned long, strtoul(narrow, &stop, base))
double wcstod(const wchar_t *text, wchar_t **end) NUMBER(double, strtod(narrow, &stop))
int _wtoi(const wchar_t *text) { return (int)wcstol(text, NULL, 10); }
double _wtof(const wchar_t *text) { return wcstod(text, NULL); }

int vswprintf(wchar_t *out, size_t size, const wchar_t *format, va_list args)
{
    return kit_vswprintf(out, size, format, args);
}

#define FORMAT(name)                                                 \
    int name(wchar_t *out, size_t size, const wchar_t *format, ...) \
    {                                                                \
        va_list args;                                                \
        va_start(args, format);                                      \
        int length = vswprintf(out, size, format, args);             \
        va_end(args);                                                \
        return length;                                               \
    }
FORMAT(swprintf)
FORMAT(_snwprintf)
FORMAT(swprintf_s)

int wcscpy_s(wchar_t *out, size_t size, const wchar_t *text)
{
    if (!out || !size) return EINVAL;
    size_t length = text ? wcslen(text) : size;
    if (length >= size) return *out = 0, text ? ERANGE : EINVAL;
    wmemcpy(out, text, length + 1);
    return 0;
}

int wcscat_s(wchar_t *out, size_t size, const wchar_t *text)
{
    size_t used = wcsnlen(out, size);
    if (used < size && !wcscpy_s(out + used, size - used, text)) return 0;
    if (size) *out = 0;
    return ERANGE;
}

FILE *_wfopen(const wchar_t *path, const wchar_t *mode)
{
    char narrow_path[MAX_PATH * 3], narrow_mode[16];
    if (!WideCharToMultiByte(CP_ACP, 0, (LPCWSTR)path, -1, narrow_path, sizeof narrow_path, NULL, NULL) ||
        !WideCharToMultiByte(CP_ACP, 0, (LPCWSTR)mode, -1, narrow_mode, sizeof narrow_mode, NULL, NULL)) return NULL;
    return fopen(narrow_path, narrow_mode);
}
