/* Device bitmaps and BitBlt. Every bitmap is 32 bits deep.
 * A monochrome one is remembered as such and holds only black (0) and white (1). */
#include "kit.h"

#include <stdlib.h>
#include <string.h>

#include "../compat/gdi_native.h"

#define OBJ(handle) ((RRGdiObject *)(void *)(handle))
enum { WHITE = 0xffffff };

static HBITMAP *mono;
static size_t mono_count;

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
    HBITMAP bitmap = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, &bits, NULL, 0);
    /* An address can be used again after DeleteObject. */
    for (size_t i = 0; bitmap && i < mono_count; ++i) {
        if (mono[i] == bitmap) mono[i] = mono[--mono_count];
    }
    return bitmap;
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
    if (bitmap && bits_per_pixel == 1) {
        HBITMAP *grown = realloc(mono, (mono_count + 1) * sizeof *mono);
        if (!grown) {
            DeleteObject(bitmap);
            return NULL;
        }
        mono = grown;
        mono[mono_count++] = bitmap;
    }
    return bitmap;
}

static bool is_mono(HBITMAP bitmap)
{
    for (size_t i = 0; i < mono_count; ++i) {
        if (mono[i] == bitmap) return true;
    }
    return false;
}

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

BOOL WINAPI BitBlt(HDC dest, int x, int y, int width, int height, HDC source, int sx, int sy, DWORD rop)
{
    HBITMAP to = GetCurrentObject(dest, OBJ_BITMAP), from = GetCurrentObject(source, OBJ_BITMAP);
    uint32_t *out, *in;
    int out_width, out_height, out_stride, in_width, in_height, in_stride;
    if (rop != SRCCOPY && rop != NOTSRCCOPY && rop != SRCAND && rop != SRCPAINT && rop != SRCINVERT) {
        SetLastError(ERROR_NOT_SUPPORTED);
        return FALSE;
    }
    if (!kit_bitmap_pixels(to, &out, &out_width, &out_height, &out_stride) ||
        !kit_bitmap_pixels(from, &in, &in_width, &in_height, &in_stride)) return FALSE;
    int skip = max(0, max(-x, -sx)), drop = max(0, max(-y, -sy));
    x += skip, sx += skip, width = min(width - skip, min(out_width - x, in_width - sx));
    y += drop, sy += drop, height = min(height - drop, min(out_height - y, in_height - sy));
    if (width <= 0 || height <= 0) return TRUE;

    bool to_mono = is_mono(to), from_mono = is_mono(from);
    uint32_t zero = 0, one = WHITE, background = 0;
    if (from_mono && !to_mono) zero = pixel_of(GetTextColor(dest)), one = background_of(dest);
    if (to_mono && !from_mono) background = background_of(source);
    bool upward = to == from && (y > sy || (y == sy && x > sx));
    for (int i = 0; i < height; ++i) {
        int row = upward ? height - 1 - i : i;
        uint32_t *d = out + (ptrdiff_t)(y + row) * out_stride + x;
        const uint32_t *s = in + (ptrdiff_t)(sy + row) * in_stride + sx;
        for (int j = 0; j < width; ++j) {
            int column = upward ? width - 1 - j : j;
            uint32_t value = s[column] & WHITE;
            if (from_mono && !to_mono) value = value ? one : zero;
            if (to_mono && !from_mono) value = value == background ? WHITE : 0;
            switch (rop) {
            case SRCCOPY: d[column] = value; break;
            case NOTSRCCOPY: d[column] = ~value & WHITE; break;
            case SRCAND: d[column] &= value; break;
            case SRCPAINT: d[column] |= value; break;
            default: d[column] ^= value; break;
            }
        }
    }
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
    HBITMAP to = GetCurrentObject(dest, OBJ_BITMAP), from = GetCurrentObject(source, OBJ_BITMAP);
    uint32_t *out, *in;
    int out_width, out_height, out_stride, in_width, in_height, in_stride;
    if (!kit_bitmap_pixels(to, &out, &out_width, &out_height, &out_stride) ||
        !kit_bitmap_pixels(from, &in, &in_width, &in_height, &in_stride)) return FALSE;
    if (!width || !height || !source_width || !source_height) return TRUE;
    /* Only the part that lands on the destination is made. */
    int left = max(0, -x), top = max(0, -y), right = (int)min((int64_t)width, (int64_t)out_width - x), bottom = (int)min((int64_t)height, (int64_t)out_height - y);
    if (left >= right || top >= bottom) return TRUE;
    HBITMAP sized = is_mono(from) ? CreateBitmap(right - left, bottom - top, 1, 1, NULL) : kit_create_bitmap32(right - left, bottom - top);
    HDC dc = sized ? CreateCompatibleDC(dest) : NULL;
    uint32_t *middle;
    int middle_width, middle_height, middle_stride;
    BOOL done = FALSE;
    if (dc && kit_bitmap_pixels(sized, &middle, &middle_width, &middle_height, &middle_stride)) {
        for (int j = top; j < bottom; ++j) {
            int64_t row = sy + (int64_t)(flip_y ? height - 1 - j : j) * source_height / height;
            uint32_t *d = middle + (ptrdiff_t)(j - top) * middle_stride;
            for (int i = left; i < right; ++i) {
                int64_t column = sx + (int64_t)(flip_x ? width - 1 - i : i) * source_width / width;
                bool inside = row >= 0 && row < in_height && column >= 0 && column < in_width;
                d[i - left] = inside ? in[(ptrdiff_t)row * in_stride + column] : 0;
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
    return done;
}

/* StretchBlt without the pixels of one color. The picture is not mirrored, as on Windows. */
BOOL WINAPI TransparentBlt(HDC dest, int x, int y, int width, int height, HDC source, int sx, int sy, int source_width,
                           int source_height, UINT transparent)
{
    uint32_t *out, *in;
    int out_width, out_height, out_stride, in_width, in_height, in_stride;
    if (width < 0 || height < 0 || source_width <= 0 || source_height <= 0 ||
        !kit_bitmap_pixels(GetCurrentObject(dest, OBJ_BITMAP), &out, &out_width, &out_height, &out_stride) ||
        !kit_bitmap_pixels(GetCurrentObject(source, OBJ_BITMAP), &in, &in_width, &in_height, &in_stride)) return FALSE;
    /* The source rectangle must lie inside its bitmap. */
    if (sx < 0 || sy < 0 || source_width > in_width - sx || source_height > in_height - sy) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    uint32_t skipped = (uint32_t)GetRValue(transparent) << 16 | (uint32_t)GetGValue(transparent) << 8 | GetBValue(transparent);
    for (int row = max(0, -y); row < height && y + row < out_height; ++row) {
        const uint32_t *from = in + (ptrdiff_t)(sy + (int)((int64_t)row * source_height / height)) * in_stride + sx;
        uint32_t *to = out + (ptrdiff_t)(y + row) * out_stride;
        for (int column = max(0, -x); column < width && x + column < out_width; ++column) {
            uint32_t pixel = from[(int64_t)column * source_width / width] & 0xffffff;
            if (pixel != skipped) to[x + column] = pixel;
        }
    }
    kit_dc_changed(dest);
    return TRUE;
}

static uint32_t *pixel_at(HDC dc, int x, int y)
{
    uint32_t *pixels;
    int width, height, stride;
    if (!kit_bitmap_pixels(GetCurrentObject(dc, OBJ_BITMAP), &pixels, &width, &height, &stride)) return NULL;
    return x < 0 || y < 0 || x >= width || y >= height ? NULL : pixels + (ptrdiff_t)y * stride + x;
}

COLORREF WINAPI GetPixel(HDC dc, int x, int y)
{
    const uint32_t *at = pixel_at(dc, x, y);
    return at ? pixel_of(*at & WHITE) : CLR_INVALID; /* the same swap both ways */
}

COLORREF WINAPI SetPixel(HDC dc, int x, int y, COLORREF color)
{
    uint32_t *at = pixel_at(dc, x, y);
    if (!at) return CLR_INVALID;
    *at = pixel_of(color);
    kit_dc_changed(dc);
    return color & WHITE;
}
