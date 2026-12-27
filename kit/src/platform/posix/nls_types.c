/* Character types and case mapping, which the Microsoft C library asks for when a program starts.
 * Code page 1252 and the matching part of Unicode. */
#include "internal.h"

#include <string.h>

BOOL WINAPI GetCPInfo(UINT page, LPCPINFO info)
{
    if (!info) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    memset(info, 0, sizeof *info);
    info->MaxCharSize = page == CP_UTF8 ? 4 : 1;
    info->DefaultChar[0] = '?';
    return TRUE;
}

static WORD types_of(unsigned c)
{
    WORD type = 0;
    if ((c >= 'A' && c <= 'Z') || (c >= 0xc0 && c <= 0xde && c != 0xd7)) type |= C1_UPPER | C1_ALPHA;
    if ((c >= 'a' && c <= 'z') || (c >= 0xdf && c <= 0xff && c != 0xf7)) type |= C1_LOWER | C1_ALPHA;
    if (c >= '0' && c <= '9') type |= C1_DIGIT;
    if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f')) type |= C1_XDIGIT;
    if (c == ' ' || (c >= 9 && c <= 13) || c == 0xa0) type |= C1_SPACE;
    if (c == ' ' || c == '\t' || c == 0xa0) type |= C1_BLANK;
    if (c < 32 || c == 127) type |= C1_CNTRL;
    if ((c > 32 && c < 127 && !(type & (C1_ALPHA | C1_DIGIT))) || (c > 0xa0 && c < 0xc0) || c == 0xd7 || c == 0xf7) type |= C1_PUNCT;
    return type;
}

BOOL WINAPI GetStringTypeW(DWORD info, LPCWSTR text, int count, LPWORD types)
{
    if (info != CT_CTYPE1 || !text || !types) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (count < 0) for (count = 0; text[count++];) {}
    for (int i = 0; i < count; ++i) types[i] = types_of(text[i]);
    return TRUE;
}

BOOL WINAPI GetStringTypeA(LCID locale, DWORD info, LPCSTR text, int count, LPWORD types)
{
    (void)locale;
    if (info != CT_CTYPE1 || !text || !types) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (count < 0) count = (int)strlen(text) + 1;
    for (int i = 0; i < count; ++i) types[i] = types_of((unsigned char)text[i]);
    return TRUE;
}

static unsigned map_case(unsigned c, DWORD flags)
{
    WORD type = types_of(c);
    if (flags & LCMAP_UPPERCASE && type & C1_LOWER && c != 0xdf && c != 0xff) return c - 32;
    if (flags & LCMAP_LOWERCASE && type & C1_UPPER) return c + 32;
    return c;
}

int WINAPI LCMapStringW(LCID locale, DWORD flags, LPCWSTR text, int count, LPWSTR out, int size)
{
    (void)locale;
    if (!text || !count || flags & LCMAP_SORTKEY) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return 0;
    }
    if (count < 0) for (count = 0; text[count++];) {}
    if (!size) return count;
    if (size < count) {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return 0;
    }
    for (int i = 0; i < count; ++i) out[i] = (WCHAR)map_case(text[i], flags);
    return count;
}

int WINAPI LCMapStringA(LCID locale, DWORD flags, LPCSTR text, int count, LPSTR out, int size)
{
    (void)locale;
    if (!text || !count || flags & LCMAP_SORTKEY) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return 0;
    }
    if (count < 0) count = (int)strlen(text) + 1;
    if (!size) return count;
    if (size < count) {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return 0;
    }
    for (int i = 0; i < count; ++i) out[i] = (char)map_case((unsigned char)text[i], flags);
    return count;
}
