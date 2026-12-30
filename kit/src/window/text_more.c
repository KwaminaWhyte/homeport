/* Measures of text that few programs ask for, the wide versions beside them, and where a DC lies on the screen. */
#include "window.h"
#include "../platform/posix/internal.h"

#include <stdlib.h>
#include <string.h>

BOOL WINAPI GetTextMetricsW(HDC dc, LPTEXTMETRICW out)
{
    TEXTMETRICA tm;
    if (!out || !GetTextMetricsA(dc, &tm)) return FALSE;
    memset(out, 0, sizeof *out);
    memcpy(out, &tm, offsetof(TEXTMETRICA, tmFirstChar)); /* the same up to there */
    out->tmFirstChar = tm.tmFirstChar, out->tmLastChar = tm.tmLastChar, out->tmDefaultChar = tm.tmDefaultChar, out->tmBreakChar = tm.tmBreakChar;
    out->tmItalic = tm.tmItalic, out->tmUnderlined = tm.tmUnderlined, out->tmStruckOut = tm.tmStruckOut;
    out->tmPitchAndFamily = tm.tmPitchAndFamily, out->tmCharSet = tm.tmCharSet;
    return TRUE;
}

BOOL WINAPI ExtTextOutW(HDC dc, int x, int y, UINT options, const RECT *rect, LPCWSTR text, UINT length, const INT *dx)
{
    if (options & 0x0010) return SetLastError(ERROR_NOT_SUPPORTED), FALSE; /* ETO_GLYPH_INDEX: numbers of the font's glyphs, not letters */
    if (dx && text && kit_own_page()) { /* one distance for each letter, which may take two bytes below */
        BOOL all = ExtTextOutA(dc, x, y, options, rect, NULL, 0, NULL);
        const bool clipped = rect && options & ETO_CLIPPED;
        const int kept = clipped ? SaveDC(dc) : 0;
        if (clipped) IntersectClipRect(dc, rect->left, rect->top, rect->right, rect->bottom);
        for (UINT i = 0; i < length; x += dx[i++]) all &= TextOutW(dc, x, y, text + i, 1);
        if (clipped) RestoreDC(dc, kept);
        return all;
    }
    char *plain = text ? kit_narrow(text, (int)length) : NULL;
    BOOL done = (plain || !text) && ExtTextOutA(dc, x, y, options, rect, plain, plain ? (UINT)strlen(plain) : 0, dx);
    kit_narrow_free(plain);
    return done;
}

BOOL WINAPI GetTextExtentPointA(HDC dc, LPCSTR text, int length, LPSIZE size) { return GetTextExtentPoint32A(dc, text, length, size); }
BOOL WINAPI GetTextExtentPointW(HDC dc, LPCWSTR text, int length, LPSIZE size) { return GetTextExtentPoint32W(dc, text, length, size); }

/* How many characters fit into `most`, and how far each reaches. Both bytes of a letter reach equally far. */
BOOL WINAPI GetTextExtentExPointA(HDC dc, LPCSTR text, int length, int most, LPINT fit, LPINT ends, LPSIZE size)
{
    if (!text || length < 0 || !size) return FALSE;
    bool full = false;
    if (fit) *fit = 0;
    for (int i = 0, step; i < length && (fit || ends) && !full; i += step) {
        SIZE part;
        step = kit_letter_size(text + i, length - i);
        if (!GetTextExtentPoint32A(dc, text, i + step, &part)) return FALSE;
        full = fit && part.cx > most;
        if (!full && fit) *fit = i + step;
        for (int n = 0; !full && ends && n < step; ++n) ends[i + n] = (int)part.cx;
    }
    return GetTextExtentPoint32A(dc, text, length, size);
}
BOOL WINAPI GetTextExtentExPointW(HDC dc, LPCWSTR text, int length, int most, LPINT fit, LPINT ends, LPSIZE size)
{
    if (!text || length < 0) return FALSE;
    if (kit_own_page()) {
        bool full = false;
        if (fit) *fit = 0;
        for (int i = 0; i < length && (fit || ends) && !full; ++i) {
            SIZE part;
            if (!GetTextExtentPoint32W(dc, text, i + 1, &part)) return FALSE;
            full = fit && part.cx > most;
            if (!full && fit) *fit = i + 1;
            if (!full && ends) ends[i] = (int)part.cx;
        }
        return GetTextExtentPoint32W(dc, text, length, size);
    }
    char *plain = kit_narrow(text, length); /* one byte for each letter in Windows' western code page */
    BOOL done = plain && GetTextExtentExPointA(dc, plain, (int)strlen(plain), most, fit, ends, size);
    kit_narrow_free(plain);
    return done;
}

BOOL WINAPI GetCharWidth32A(HDC dc, UINT first, UINT last, LPINT widths)
{
    if (first >= 0xffffff00 && last >= first) first &= 0xff, last &= 0xff; /* chars below zero, handed over as they are */
    if (!widths || last < first || last > (kit_own_page() ? 0xffffu : 0xffu)) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    for (UINT i = first; i <= last; ++i) {
        const char letter[2] = {(char)(i > 0xff ? i >> 8 : i), (char)i};
        SIZE size;
        if (!GetTextExtentPoint32A(dc, letter, i > 0xff ? 2 : 1, &size)) return FALSE;
        widths[i - first] = (int)size.cx;
    }
    return TRUE;
}
BOOL WINAPI GetCharWidthA(HDC dc, UINT first, UINT last, LPINT widths) { return GetCharWidth32A(dc, first, last, widths); }

BOOL WINAPI GetDCOrgEx(HDC dc, LPPOINT out)
{
    if (!out || !dc) return FALSE;
    *out = (POINT){0, 0};
    HWND hwnd = WindowFromDC(dc);
    if (hwnd) ClientToScreen(hwnd, out);
    return TRUE;
}

/* Text with tabs. A tab goes on to the next stop; without stops there is one every eight letters. Draws when draw is set. */
static LONG tabbed(HDC dc, int x, int y, LPCSTR text, int length, int stops, const INT *stop, int origin, bool draw)
{
    TEXTMETRICA metrics;
    int start = x, height = 0;
    if (!text || !GetTextMetricsA(dc, &metrics)) return 0;
    if (length < 0) length = (int)strlen(text);
    for (int at = 0; at <= length;) {
        int end = at;
        SIZE size = {0, metrics.tmHeight};
        while (end < length && text[end] != '\t') ++end;
        if (end > at) GetTextExtentPoint32A(dc, text + at, end - at, &size);
        if (draw && end > at) TextOutA(dc, x, y, text + at, end - at);
        x += size.cx, height = max(height, size.cy);
        if (end >= length) break;
        int far_in = x - origin, next = 0, every = stops == 1 && stop ? abs(stop[0]) : metrics.tmAveCharWidth * 8;
        for (int i = 0; stops > 1 && stop && i < stops && !next; ++i) if (abs(stop[i]) > far_in) next = abs(stop[i]);
        if (!next) next = every > 0 ? (far_in / every + 1) * every : far_in;
        x = origin + next, at = end + 1;
    }
    return MAKELONG(x - start, height);
}
LONG WINAPI TabbedTextOutA(HDC dc, int x, int y, LPCSTR text, int length, int stops, const INT *stop, int origin) { return tabbed(dc, x, y, text, length, stops, stop, origin, true); }
DWORD WINAPI GetTabbedTextExtentA(HDC dc, LPCSTR text, int length, int stops, const INT *stop) { return (DWORD)tabbed(dc, 0, 0, text, length, stops, stop, 0, false); }
