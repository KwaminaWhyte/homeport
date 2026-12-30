/* Character types and case mapping, which the Microsoft C library asks for when a program starts. */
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
    for (unsigned byte = 0, used = 0; byte < 256; ++byte) { /* the first bytes of letters of two, as pairs of from and to */
        if (!kit_lead_byte(page, (BYTE)byte)) continue;
        info->MaxCharSize = 2;
        if (!kit_lead_byte(page, (BYTE)(byte - 1))) info->LeadByte[used++] = (BYTE)byte;
        if (byte == 255 || !kit_lead_byte(page, (BYTE)(byte + 1))) info->LeadByte[used++] = (BYTE)byte;
    }
    info->DefaultChar[0] = '?';
    return TRUE;
}

static WORD types_of(unsigned c)
{
    WORD type = 0;
    if (c > 0xff) {
        if (kit_letter_is((uint16_t)c, 'u')) type |= C1_UPPER;
        if (kit_letter_is((uint16_t)c, 'l')) type |= C1_LOWER;
        if (kit_letter_is((uint16_t)c, 'a')) type |= C1_ALPHA;
        if (kit_letter_is((uint16_t)c, 'd')) type |= C1_DIGIT;
        if (kit_letter_is((uint16_t)c, 's')) type |= C1_SPACE;
        if (kit_letter_is((uint16_t)c, 'p')) type |= C1_PUNCT;
        return type;
    }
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
    if (kit_own_page()) { /* one type for each letter, however many bytes it has */
        for (int i = 0, made = 0; i < count; ++made) {
            uint16_t wide;
            i += kit_page_read(kit_own_page(), text + i, count - i, &wide);
            types[made] = wide == NO_LETTER ? 0 : types_of(wide);
        }
        return TRUE;
    }
    for (int i = 0; i < count; ++i) types[i] = types_of((unsigned char)text[i]);
    return TRUE;
}

static unsigned map_case(unsigned c, DWORD flags)
{
    if (c > 0xff) return flags & LCMAP_UPPERCASE ? kit_upper((uint16_t)c) : flags & LCMAP_LOWERCASE ? kit_lower((uint16_t)c) : c;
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
    if (kit_own_page()) {
        for (int i = 0, bytes; i < count; i += bytes) {
            uint16_t wide;
            char other[2];
            bytes = kit_page_read(kit_own_page(), text + i, count - i, &wide);
            const bool good = wide != NO_LETTER && kit_page_write(kit_own_page(), (uint16_t)map_case(wide, flags), other) == bytes;
            memcpy(out + i, good ? other : text + i, (size_t)bytes);
        }
        return count;
    }
    for (int i = 0; i < count; ++i) out[i] = (char)map_case((unsigned char)text[i], flags);
    return count;
}
