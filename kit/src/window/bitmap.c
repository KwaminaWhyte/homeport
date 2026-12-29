/* Device bitmaps and BitBlt. The kit's own bitmaps are 32 bits deep; a program's DIB sections, and what DirectDraw lends of a
 * 16-bit surface, have the depth they ask for.
 * A monochrome one is remembered as such and holds only black (0) and white (1). */
#include "kit.h"

#include <stdlib.h>
#include <string.h>

#include "../compat/gdi_native.h"

#define OBJ(handle) ((RRGdiObject *)(void *)(handle))
enum { WHITE = 0xffffff };

HBITMAP kit_create_bitmap32(int width, int height)
{
    if (width <= 0 || height <= 0) return NULL;
    BITMAPINFO info;
    memset(&info, 0, sizeof info);
    info.bmiHeader.biSize = sizeof info.bmiHeader;
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void *bits = NULL;
    return CreateDIBSection(NULL, &info, DIB_RGB_COLORS, &bits, NULL, 0);
}

bool kit_bitmap_pixels(HBITMAP bitmap, uint32_t **pixels, int *width, int *height, int *stride)
{
    RRGdiBitmapInfo info;
    if (!bitmap || !rr_gdi_bitmap_info(OBJ(bitmap), &info) || info.bits_per_pixel != 32 || !info.bits) return false;
    *pixels = info.bits;
    *width = info.width;
    *height = info.height;
    *stride = info.stride / 4;
    if (!info.top_down) {
        *pixels += (ptrdiff_t)(info.height - 1) * *stride;
        *stride = -*stride;
    }
    return true;
}

HBITMAP WINAPI CreateCompatibleBitmap(HDC dc, int width, int height)
{
    (void)dc;
    return kit_create_bitmap32(width, height);
}

HBITMAP WINAPI CreateBitmap(int width, int height, UINT planes, UINT bits_per_pixel, const void *bits)
{
    if (planes != 1 || (bits_per_pixel != 1 && bits_per_pixel != 32) || bits) {
        SetLastError(ERROR_NOT_SUPPORTED);
        return NULL;
    }
    HBITMAP bitmap = kit_create_bitmap32(width, height);
    if (bitmap && bits_per_pixel == 1) rr_gdi_set_two_colors(OBJ(bitmap));
    return bitmap;
}

static bool is_mono(HBITMAP bitmap) { return rr_gdi_two_colors(OBJ(bitmap)); }

static uint32_t pixel_of(COLORREF color)
{
    return (color & 0xff) << 16 | (color & 0xff00) | (color >> 16 & 0xff);
}

static uint32_t background_of(HDC dc)
{
    COLORREF color = SetBkColor(dc, 0);
    SetBkColor(dc, color);
    return pixel_of(color);
}

/* Rows of a bitmap as 32-bit pixels: where they are, or a copy when it has another depth. */
typedef struct Rows {
    RRGdiObject *bitmap;
    int width, height, stride;
    uint32_t *pixels, *copy;
} Rows;

static bool open_rows(HDC dc, Rows *rows)
{
    RRGdiBitmapInfo info;
    HBITMAP bitmap = GetCurrentObject(dc, OBJ_BITMAP);
    *rows = (Rows){.bitmap = OBJ(bitmap)};
    if (kit_bitmap_pixels(bitmap, &rows->pixels, &rows->width, &rows->height, &rows->stride)) return true;
    if (!bitmap || !rr_gdi_bitmap_info(OBJ(bitmap), &info) || !info.bits) return false;
    rows->width = info.width, rows->height = info.height;
    return (rows->copy = malloc((size_t)info.width * 4)) != NULL;
}

static uint32_t *row_at(const Rows *rows, int x, int y, int count)
{
    if (rows->pixels) return rows->pixels + (ptrdiff_t)y * rows->stride + x;
    rr_gdi_read_rgb(rows->bitmap, x, y, count, rows->copy);
    return rows->copy;
}

static void put_row(const Rows *rows, int x, int y, int count) /* after a change to what row_at gave */
{
    if (rows->copy) rr_gdi_write_rgb(rows->bitmap, x, y, count, rows->copy);
}

/* One row of a blit, from a row that does not overlap it. */
static void combine(uint32_t *d, const uint32_t *s, int count, DWORD rop)
{
    switch (rop) {
    case SRCCOPY: for (int i = 0; i < count; ++i) d[i] = s[i] & WHITE; break;
    case NOTSRCCOPY: for (int i = 0; i < count; ++i) d[i] = ~s[i] & WHITE; break;
    case SRCAND: for (int i = 0; i < count; ++i) d[i] &= s[i] & WHITE; break;
    case SRCPAINT: for (int i = 0; i < count; ++i) d[i] |= s[i] & WHITE; break;
    default: for (int i = 0; i < count; ++i) d[i] ^= s[i] & WHITE; break;
    }
}

BOOL WINAPI BitBlt(HDC dest, int x, int y, int width, int height, HDC source, int sx, int sy, DWORD rop)
{
    HBITMAP to = GetCurrentObject(dest, OBJ_BITMAP), from = GetCurrentObject(source, OBJ_BITMAP);
    Rows out, in = {0};
    if (rop != SRCCOPY && rop != NOTSRCCOPY && rop != SRCAND && rop != SRCPAINT && rop != SRCINVERT) {
        SetLastError(ERROR_NOT_SUPPORTED);
        return FALSE;
    }
    if (!open_rows(dest, &out) || !open_rows(source, &in)) return free(out.copy), free(in.copy), FALSE;
    int skip = max(0, max(-x, -sx)), drop = max(0, max(-y, -sy));
    x += skip, sx += skip, width = min(width - skip, min(out.width - x, in.width - sx));
    y += drop, sy += drop, height = min(height - drop, min(out.height - y, in.height - sy));
    if (width <= 0 || height <= 0) return free(out.copy), free(in.copy), TRUE;
    if (rop == SRCCOPY && out.copy && rr_gdi_copy_pixels(out.bitmap, x, y, in.bitmap, sx, sy, width, height)) height = 0;

    bool to_mono = is_mono(to), from_mono = is_mono(from);
    uint32_t zero = 0, one = WHITE, background = 0;
    if (from_mono && !to_mono) zero = pixel_of(GetTextColor(dest)), one = background_of(dest);
    if (to_mono && !from_mono) background = background_of(source);
    bool upward = to == from && y > sy;
    uint32_t *changed = to_mono != from_mono || (to == from && y == sy) ? malloc((size_t)width * 4) : NULL; /* a copy of the source's row */
    if (!changed && (to_mono != from_mono || (to == from && y == sy))) return free(out.copy), free(in.copy), FALSE;
    for (int i = 0; i < height; ++i) {
        int row = upward ? height - 1 - i : i;
        if (rop == SRCCOPY && in.copy && out.pixels && !changed) { /* its colors go straight where they belong */
            rr_gdi_read_rgb(in.bitmap, sx, sy + row, width, row_at(&out, x, y + row, width));
            continue;
        }
        const uint32_t *s = row_at(&in, sx, sy + row, width);
        if (changed) {
            for (int j = 0; j < width; ++j) {
                uint32_t value = s[j] & WHITE;
                changed[j] = to_mono == from_mono ? value : from_mono ? (value ? one : zero) : value == background ? WHITE : 0;
            }
            s = changed;
        }
        uint32_t *d = rop == SRCCOPY && out.copy ? out.copy : row_at(&out, x, y + row, width);
        combine(d, s, width, rop);
        put_row(&out, x, y + row, width);
    }
    free(changed);
    free(out.copy), free(in.copy);
    kit_dc_changed(dest);
    return TRUE;
}

/* Each point takes the nearest one from the source. A negative size mirrors. */
static bool span(int *at, int *size)
{
    bool mirrored = *size < 0;
    if (mirrored) *at += *size + 1, *size = -*size;
    return mirrored;
}

BOOL WINAPI StretchBlt(HDC dest, int x, int y, int width, int height, HDC source, int sx, int sy, int source_width, int source_height, DWORD rop)
{
    if (width == source_width && height == source_height && width >= 0 && height >= 0) return BitBlt(dest, x, y, width, height, source, sx, sy, rop);
    bool flip_x = span(&x, &width) != span(&sx, &source_width), flip_y = span(&y, &height) != span(&sy, &source_height);
    HBITMAP from = GetCurrentObject(source, OBJ_BITMAP);
    RRGdiBitmapInfo out;
    Rows in;
    if (!width || !height || !source_width || !source_height) return TRUE;
    if (!rr_gdi_bitmap_info(OBJ(GetCurrentObject(dest, OBJ_BITMAP)), &out) || !open_rows(source, &in)) return FALSE;
    /* Only the part that lands on the destination is made. */
    int left = max(0, -x), top = max(0, -y), right = (int)min((int64_t)width, (int64_t)out.width - x), bottom = (int)min((int64_t)height, (int64_t)out.height - y);
    if (left >= right || top >= bottom) return free(in.copy), TRUE;
    HBITMAP sized = is_mono(from) ? CreateBitmap(right - left, bottom - top, 1, 1, NULL) : kit_create_bitmap32(right - left, bottom - top);
    HDC dc = sized ? CreateCompatibleDC(dest) : NULL;
    uint32_t *middle;
    int middle_width, middle_height, middle_stride;
    BOOL done = FALSE;
    if (dc && kit_bitmap_pixels(sized, &middle, &middle_width, &middle_height, &middle_stride)) {
        for (int j = top; j < bottom; ++j) {
            int64_t row = sy + (int64_t)(flip_y ? height - 1 - j : j) * source_height / height;
            uint32_t *d = middle + (ptrdiff_t)(j - top) * middle_stride;
            const uint32_t *s = row >= 0 && row < in.height ? row_at(&in, 0, (int)row, in.width) : NULL;
            for (int i = left; i < right; ++i) {
                int64_t column = sx + (int64_t)(flip_x ? width - 1 - i : i) * source_width / width;
                d[i - left] = s && column >= 0 && column < in.width ? s[column] : 0;
            }
        }
        HGDIOBJ old = SelectObject(dc, sized);
        COLORREF background = SetBkColor(source, 0);
        SetBkColor(source, background), SetBkColor(dc, background);
        done = BitBlt(dest, x + left, y + top, right - left, bottom - top, dc, 0, 0, rop);
        SelectObject(dc, old);
    }
    if (dc) DeleteDC(dc);
    if (sized) DeleteObject(sized);
    free(in.copy);
    return done;
}

/* StretchBlt without the pixels of one color. The picture is not mirrored, as on Windows. */
BOOL WINAPI TransparentBlt(HDC dest, int x, int y, int width, int height, HDC source, int sx, int sy, int source_width,
                           int source_height, UINT transparent)
{
    Rows out, in = {0};
    if (width < 0 || height < 0 || source_width <= 0 || source_height <= 0) return FALSE;
    if (!open_rows(dest, &out) || !open_rows(source, &in)) return free(out.copy), free(in.copy), FALSE;
    /* The source rectangle must lie inside its bitmap. */
    if (sx < 0 || sy < 0 || source_width > in.width - sx || source_height > in.height - sy) {
        free(out.copy), free(in.copy);
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    uint32_t skipped = (uint32_t)GetRValue(transparent) << 16 | (uint32_t)GetGValue(transparent) << 8 | GetBValue(transparent);
    for (int row = max(0, -y); row < height && y + row < out.height; ++row) {
        const uint32_t *from = row_at(&in, sx, sy + (int)((int64_t)row * source_height / height), source_width);
        uint32_t *to = row_at(&out, 0, y + row, out.width);
        for (int column = max(0, -x); column < width && x + column < out.width; ++column) {
            uint32_t pixel = from[(int64_t)column * source_width / width] & 0xffffff;
            if (pixel != skipped) to[x + column] = pixel;
        }
        put_row(&out, 0, y + row, out.width);
    }
    free(out.copy), free(in.copy);
    kit_dc_changed(dest);
    return TRUE;
}

COLORREF WINAPI GetPixel(HDC dc, int x, int y)
{
    uint32_t value;
    return rr_gdi_read_rgb(OBJ(GetCurrentObject(dc, OBJ_BITMAP)), x, y, 1, &value) ? pixel_of(value) : CLR_INVALID; /* the same swap both ways */
}

COLORREF WINAPI SetPixel(HDC dc, int x, int y, COLORREF color)
{
    uint32_t value = pixel_of(color);
    if (!rr_gdi_write_rgb(OBJ(GetCurrentObject(dc, OBJ_BITMAP)), x, y, 1, &value)) return CLR_INVALID;
    kit_dc_changed(dc);
    return color & WHITE;
}
