/* Logical palettes. The screen has whole colours, as on every PC since about 2000, so realizing one changes nothing there. What a program
 * draws by a colour's number (PALETTEINDEX, DIB_PAL_COLORS) finds it in the palette of the DC, see gdi_plain_color. */
#include "kit.h"
#include "../compat/gdi_internal.h"

#include <stdlib.h>
#include <string.h>

enum { LARGEST = 1024, SCREEN = 256, OWN_HALF = 10 };
_Static_assert(sizeof(PALETTEENTRY) == 4, "as GDI keeps them");

static GdiPalette *palette_of(HPALETTE handle) { return gdi_typed(handle, RR_GDI_PALETTE); }

HPALETTE WINAPI CreatePalette(const LOGPALETTE *from)
{
    if (!from || !from->palNumEntries || from->palNumEntries > LARGEST) return SetLastError(ERROR_INVALID_PARAMETER), NULL;
    return (HPALETTE)rr_gdi_create_palette((const uint8_t (*)[4])(const void *)from->palPalEntry, from->palNumEntries);
}

/* Windows' colors at both ends, and an even spread of others. */
static void halftone(uint8_t (*out)[4])
{
    memset(out, 0, SCREEN * sizeof *out);
    memcpy(out, gdi_system_colors, OWN_HALF * sizeof *out);
    memcpy(out + SCREEN - OWN_HALF, gdi_system_colors + OWN_HALF, OWN_HALF * sizeof *out);
    for (int i = 0; i < 216; ++i) out[OWN_HALF + i][0] = (uint8_t)(i % 6 * 51), out[OWN_HALF + i][1] = (uint8_t)(i / 6 % 6 * 51), out[OWN_HALF + i][2] = (uint8_t)(i / 36 * 51);
    for (int i = 0; i < 20; ++i) memset(out[OWN_HALF + 216 + i], 8 + i * 12, 3);
}
HPALETTE WINAPI CreateHalftonePalette(HDC dc)
{
    (void)dc;
    uint8_t all[SCREEN][4];
    halftone(all);
    return (HPALETTE)rr_gdi_create_palette((const uint8_t (*)[4])all, SCREEN);
}

HPALETTE WINAPI SelectPalette(HDC dc, HPALETTE palette, BOOL background)
{
    (void)background;
    HPALETTE before = (HPALETTE)rr_gdi_select_palette((RRGdiObject *)(void *)dc, (RRGdiObject *)(void *)palette);
    if (!before) SetLastError(ERROR_INVALID_HANDLE);
    return before;
}

UINT WINAPI RealizePalette(HDC dc) { return gdi_dc(dc) ? 0 : GDI_ERROR; } /* no entry had to change */
BOOL WINAPI UpdateColors(HDC dc) { return gdi_dc(dc) != NULL; }

BOOL WINAPI ResizePalette(HPALETTE handle, UINT count)
{
    GdiPalette *palette = palette_of(handle);
    if (!palette || palette->base.stock || !count || count > LARGEST) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    uint8_t (*entries)[4] = realloc(palette->entries, count * sizeof *entries);
    if (!entries) return SetLastError(ERROR_NOT_ENOUGH_MEMORY), FALSE;
    if (count > palette->count) memset(entries + palette->count, 0, (count - palette->count) * sizeof *entries);
    palette->entries = entries, palette->count = count;
    return TRUE;
}

UINT WINAPI GetPaletteEntries(HPALETTE handle, UINT start, UINT count, LPPALETTEENTRY entries)
{
    const GdiPalette *palette = palette_of(handle);
    if (!palette) return SetLastError(ERROR_INVALID_HANDLE), 0;
    if (!entries) return palette->count;
    if (start >= palette->count) return 0;
    count = min(count, palette->count - start);
    memcpy(entries, palette->entries[start], count * sizeof *entries);
    return count;
}
UINT WINAPI SetPaletteEntries(HPALETTE handle, UINT start, UINT count, const PALETTEENTRY *entries)
{
    GdiPalette *palette = palette_of(handle);
    if (!palette || palette->base.stock || !entries || start >= palette->count) return SetLastError(palette ? ERROR_INVALID_PARAMETER : ERROR_INVALID_HANDLE), 0;
    count = min(count, palette->count - start);
    memcpy(palette->entries[start], entries, count * sizeof *entries);
    return count;
}
/* Only entries that the program reserved change. On a screen of whole colors what is drawn already stays as it is. */
BOOL WINAPI AnimatePalette(HPALETTE handle, UINT start, UINT count, const PALETTEENTRY *entries)
{
    GdiPalette *palette = palette_of(handle);
    if (!palette || !entries || start >= palette->count) return FALSE;
    count = min(count, palette->count - start);
    for (UINT i = 0; i < count; ++i) {
        if (palette->entries[start + i][3] & PC_RESERVED) memcpy(palette->entries[start + i], &entries[i], sizeof *entries);
    }
    return TRUE;
}

UINT WINAPI GetNearestPaletteIndex(HPALETTE handle, COLORREF color)
{
    const GdiPalette *palette = palette_of(handle);
    UINT best = 0;
    int least = INT32_MAX;
    if (!palette) return CLR_INVALID;
    for (UINT i = 0; i < palette->count && least; ++i) {
        const uint8_t *entry = palette->entries[i];
        const int r = entry[0] - GetRValue(color), g = entry[1] - GetGValue(color), b = entry[2] - GetBValue(color), away = r * r + g * g + b * b;
        if (away < least) least = away, best = i;
    }
    return best;
}

/* A screen without a palette. Programs of the time of 256 colours ask all the same, so they get what such a screen shows. */
UINT WINAPI GetSystemPaletteEntries(HDC dc, UINT start, UINT count, LPPALETTEENTRY entries)
{
    uint8_t all[SCREEN][4];
    if (!gdi_dc(dc)) return SetLastError(ERROR_INVALID_HANDLE), 0;
    if (!entries) return SCREEN;
    if (start >= SCREEN) return 0;
    halftone(all);
    count = min(count, SCREEN - start);
    memcpy(entries, all[start], count * sizeof *entries);
    return count;
}
UINT WINAPI GetSystemPaletteUse(HDC dc) { return gdi_dc(dc) ? SYSPAL_STATIC : 0; }
UINT WINAPI SetSystemPaletteUse(HDC dc, UINT use) { return gdi_dc(dc) && use >= SYSPAL_STATIC && use <= 3 ? SYSPAL_STATIC : 0; }
