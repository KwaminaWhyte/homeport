/* The raster operations beside the usual five, MaskBlt, and bitmaps made of and read as plain bits. */
#include "blit.h"

#include <stdlib.h>
#include <string.h>

#define OBJ(handle) ((RRGdiObject *)(void *)(handle))
enum { WHITE = 0xffffff };

bool kit_rop_without_source(DWORD rop)
{
    unsigned code = rop >> 16 & 0xff;
    return (code >> 2 & 0x33) == (code & 0x33);
}

bool kit_point_shows(const GdiDC *dc, int x, int y)
{
    if (!dc->state.clipped) return true;
    return gdi_rects_touch(&dc->state.clip, &(RRGdiRect){x, y, x + 1, y + 1});
}

static uint32_t swapped(uint32_t color) { return (color >> 16 & 0xff) | (color & 0xff00) | (color & 0xff) << 16; }

BOOL kit_rop_blt(HDC dest, RECT area, HDC source, int sx, int sy, HBITMAP mask, int mx, int my, unsigned rop, unsigned other)
{
    GdiDC *to = gdi_dc(dest);
    const GdiDC *from = gdi_dc(source);
    if (!to || !from) return SetLastError(ERROR_INVALID_HANDLE), FALSE;
    GdiBitmap *out = to->state.bitmap, *in = from->state.bitmap;
    const GdiBitmap *key = mask ? gdi_typed(mask, RR_GDI_BITMAP) : NULL;
    if (mask && (!key || !rr_gdi_two_colors(&key->base))) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    int left = max(0, max(area.left, area.left - sx)), right = min(min(area.right, out->width), area.left + in->width - sx);
    if (key) left = max(left, area.left - mx), right = min(right, area.left + key->width - mx);
    int count = right - left;
    uint32_t *rows = count > 0 ? malloc((size_t)count * 3 * sizeof *rows) : NULL, *s = rows, *d = rows + max(count, 0), *k = d + max(count, 0);
    if (!rows) return count <= 0;
    for (int y = max(area.top, 0); y < min(area.bottom, out->height); ++y) {
        int down = y - area.top;
        if (!rr_gdi_read_rgb(&in->base, sx + left - area.left, sy + down, count, s) || !rr_gdi_read_rgb(&out->base, left, y, count, d)) continue;
        if (key && !rr_gdi_read_rgb(&key->base, mx + left - area.left, my + down, count, k)) continue;
        for (int i = 0; i < count; ++i) {
            unsigned code = !key || k[i] ? rop : other;
            uint32_t color = 0, value = s[i];
            if (!kit_point_shows(to, left + i, y)) continue;
            if (((code >> 4) != (code & 15)) && !gdi_brush_at(to, to->state.brush, left + i, y, &color)) continue;
            if (in->two_colors && !out->two_colors) value = swapped(gdi_plain_color(to, value ? to->state.bk_color : to->state.text_color));
            else if (out->two_colors && !in->two_colors) value = value == swapped(gdi_plain_color(from, from->state.bk_color)) ? WHITE : 0;
            color = swapped(color);
            if (out->two_colors) color = color ? WHITE : 0;
            d[i] = gdi_mix3(code, color, value, d[i]) & WHITE;
        }
        rr_gdi_write_rgb(&out->base, left, y, count, d);
    }
    free(rows);
    out->drawn = true;
    kit_dc_changed(dest);
    return TRUE;
}

/* rop holds two operations: the one where the mask has 1, and in its highest byte the one where it has 0. */
BOOL WINAPI MaskBlt(HDC dest, int x, int y, int width, int height, HDC source, int sx, int sy, HBITMAP mask, int mx, int my, DWORD rop)
{
    const GdiDC *to = gdi_dc(dest), *from = gdi_dc(source);
    if (!mask) return BitBlt(dest, x, y, width, height, source, sx, sy, rop & 0xffffff);
    if (!to || !from) return SetLastError(ERROR_INVALID_HANDLE), FALSE;
    RRGdiRect area = gdi_rect_to_device(&to->state, &(RRGdiRect){x, y, x + width, y + height});
    RRGdiPoint at = gdi_to_device(&from->state, sx, sy);
    return kit_rop_blt(dest, (RECT){area.left, area.top, area.right, area.bottom}, source, at.x, at.y, mask, mx, my, rop >> 16 & 0xff, rop >> 24);
}

/* Rows of plain bits start on a multiple of 16, from the top. */
static size_t bits_row(int width, unsigned depth) { return ((size_t)width * depth + 15) / 16 * 2; }

LONG WINAPI SetBitmapBits(HBITMAP handle, DWORD size, const void *bits)
{
    GdiBitmap *bitmap = gdi_typed(handle, RR_GDI_BITMAP);
    if (!bitmap || !bits) return 0;
    size_t row = bits_row(bitmap->width, bitmap->two_colors ? 1 : bitmap->bpp), done = 0;
    for (int y = 0; y < bitmap->height && done < size; ++y) {
        const uint8_t *from = (const uint8_t *)bits + done;
        size_t part = min(row, size - done);
        uint8_t *to = bitmap->bits + (size_t)(bitmap->top_down ? y : bitmap->height - 1 - y) * (size_t)bitmap->stride;
        for (int x = 0; bitmap->two_colors && x < bitmap->width && (size_t)x / 8 < part; ++x) put32(to + x * 4, from[x / 8] >> (7 - x % 8) & 1 ? WHITE : 0);
        if (!bitmap->two_colors) memcpy(to, from, min(part, (size_t)bitmap->stride));
        done += part;
    }
    bitmap->drawn = true;
    return (LONG)done;
}

/* Without a place for them, how many bytes they take. */
LONG WINAPI GetBitmapBits(HBITMAP handle, LONG size, LPVOID bits)
{
    const GdiBitmap *bitmap = gdi_typed(handle, RR_GDI_BITMAP);
    if (!bitmap) return 0;
    size_t row = bits_row(bitmap->width, bitmap->two_colors ? 1 : bitmap->bpp), all = row * (size_t)bitmap->height, done = 0;
    if (!bits) return (LONG)all;
    if (size <= 0) return 0;
    for (int y = 0; y < bitmap->height && done < (size_t)size; ++y) {
        uint8_t *to = (uint8_t *)bits + done;
        size_t part = min(row, (size_t)size - done);
        const uint8_t *from = bitmap->bits + (size_t)(bitmap->top_down ? y : bitmap->height - 1 - y) * (size_t)bitmap->stride;
        memset(to, 0, part);
        for (int x = 0; bitmap->two_colors && x < bitmap->width && (size_t)x / 8 < part; ++x) to[x / 8] |= (uint8_t)((from[x * 4] ? 0x80 : 0) >> x % 8);
        if (!bitmap->two_colors) memcpy(to, from, min(part, (size_t)bitmap->stride));
        done += part;
    }
    return (LONG)done;
}

/* A picture of 1 bit a point is kept as black and white; the others keep the depth they ask for. */
HBITMAP WINAPI CreateBitmap(int width, int height, UINT planes, UINT bits_per_pixel, const void *bits)
{
    if (!width || !height) width = height = 1, planes = bits_per_pixel = 1, bits = NULL;
    if (planes != 1 || (bits_per_pixel != 1 && bits_per_pixel != 16 && bits_per_pixel != 24 && bits_per_pixel != 32)) return SetLastError(ERROR_NOT_SUPPORTED), NULL;
    static const uint32_t masks[2][3] = {{0xf800, 0x07e0, 0x001f}, {0xff0000, 0xff00, 0xff}};
    HBITMAP bitmap;
    if (bits_per_pixel == 1 || bits_per_pixel == 32) bitmap = kit_create_bitmap32(width, abs(height));
    else bitmap = (HBITMAP)rr_gdi_create_dib(width, -abs(height), (uint16_t)bits_per_pixel, masks[bits_per_pixel != 16], NULL, 0, NULL);
    if (bitmap && bits_per_pixel == 1) rr_gdi_set_two_colors(OBJ(bitmap));
    if (bitmap && bits) SetBitmapBits(bitmap, (DWORD)(bits_row(width, bits_per_pixel) * (size_t)abs(height)), bits);
    return bitmap;
}

HBITMAP WINAPI CreateBitmapIndirect(const BITMAP *bitmap)
{
    return bitmap ? CreateBitmap(bitmap->bmWidth, bitmap->bmHeight, bitmap->bmPlanes, bitmap->bmBitsPixel, bitmap->bmBits) : NULL;
}
