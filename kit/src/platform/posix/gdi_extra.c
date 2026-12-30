#include "internal.h"
#include "host.h"

#include <stdio.h>
#include <string.h>

#include "../../compat/gdi_native.h"
#include "../../shim/shim_gdi.h"

/* Entry points beside the portable drawing layer. Text goes through the layer; the shim's sharp
 * text hooks replace these when linked, as its import slots do on Windows. */

RR95_WEAK BOOL WINAPI TextOutA(HDC dc, int x, int y, LPCSTR text, int length)
{
    return rr95_gdi_TextOutA(dc, x, y, text, length);
}

COLORREF WINAPI GetBkColor(HDC dc)
{
    COLORREF color = SetBkColor(dc, 0);
    SetBkColor(dc, color);
    return color;
}

/* dx: how far each character moves the next one, in place of its own width. */
BOOL WINAPI ExtTextOutA(HDC dc, int x, int y, UINT options, const RECT *rect, LPCSTR text, UINT length, const INT *dx)
{
    if (rect && options & ETO_OPAQUE) {
        HBRUSH brush = CreateSolidBrush(GetBkColor(dc));
        FillRect(dc, rect, brush);
        DeleteObject(brush);
    }
    if (!text || !length) return TRUE;
    bool clipped = rect && options & ETO_CLIPPED;
    int kept = clipped ? SaveDC(dc) : 0;
    if (clipped) IntersectClipRect(dc, rect->left, rect->top, rect->right, rect->bottom);
    BOOL done = TRUE;
    if (!dx) done = TextOutA(dc, x, y, text, (int)length);
    for (UINT i = 0, step; dx && i < length; i += step) { /* dx has a number for each byte */
        step = (UINT)kit_letter_size(text + i, (int)(length - i));
        done &= TextOutA(dc, x, y, text + i, (int)step);
        for (UINT n = 0; n < step; ++n) x += dx[i + n];
    }
    if (clipped) RestoreDC(dc, kept);
    return done;
}

RR95_WEAK int WINAPI DrawTextA(HDC dc, LPCSTR text, int length, LPRECT rect, UINT format)
{
    return rr95_gdi_DrawTextA(dc, text, length, rect, format);
}

RR95_WEAK int WINAPI DrawTextExA(HDC dc, LPSTR text, int length, LPRECT rect, UINT format, LPDRAWTEXTPARAMS params)
{
    return rr95_gdi_DrawTextExA(dc, text, length, rect, format, params);
}

RR95_WEAK int WINAPI AddFontResourceA(LPCSTR path)
{
    return AddFontResourceExA(path, FR_PRIVATE, NULL);
}

RR95_WEAK BOOL WINAPI RemoveFontResourceA(LPCSTR path)
{
    return RemoveFontResourceExA(path, FR_PRIVATE, NULL);
}

int WINAPI GetTextFaceA(HDC dc, int size, LPSTR name)
{
    LOGFONTA font;
    HGDIOBJ current = GetCurrentObject(dc, OBJ_FONT);
    if (!current || GetObjectA(current, sizeof font, &font) != (int)sizeof font) return 0;
    int length = (int)strnlen(font.lfFaceName, sizeof font.lfFaceName);
    if (!name) return length + 1;
    if (size <= 0) return 0;
    int copied = length < size - 1 ? length : size - 1;
    memcpy(name, font.lfFaceName, (size_t)copied);
    name[copied] = 0;
    return copied + 1;
}

/* Every program linked with this layer references this, so the constructor below always runs. */
void rr95_posix_fonts_linked(void);
void rr95_posix_fonts_linked(void)
{
}

/* Windows always has its fonts installed. Here the shareable fonts that come with the program stand in
 * from the start, until the game chooses its font mode. */
__attribute__((constructor)) static void default_fonts(void)
{
    char resources[4000], native[4096], folder[4096];
    if (!rr95_host_resources(resources, sizeof resources)) return;
    snprintf(native, sizeof native, "%s/rr95data/FONTS", resources);
    if (!rr95_windows_path(native, folder, sizeof folder)) return;
    rr_gdi_font_mode(RR_GDI_FONTS_SHAREABLE, NULL, folder, NULL);
}
