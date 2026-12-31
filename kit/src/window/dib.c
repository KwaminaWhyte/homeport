/* Reading and drawing device-independent bitmaps. Microsoft Learn: "BITMAPINFO", "BITMAPCOREINFO", "StretchDIBits". */
#include "dib.h"
#include "blit.h"
#include "../compat/gdi_internal.h"

#include <stdlib.h>
#include <string.h>

#define OBJ(handle) ((RRGdiObject *)(void *)(handle))
enum { LARGEST = 32768, CORE = sizeof(BITMAPCOREHEADER) };
static const uint32_t MASKS_16[3] = {0x7c00, 0x03e0, 0x001f}, MASKS_32[3] = {0xff0000, 0x00ff00, 0x0000ff};

typedef struct Shape { int width, height, depth; DWORD packing, used, size; } Shape;

static Shape shape_of(const BITMAPINFO *info)
{
    const BITMAPINFOHEADER *header = &info->bmiHeader;
    if (header->biSize == CORE) {
        const BITMAPCOREHEADER *core = (const BITMAPCOREHEADER *)(const void *)info;
        return (Shape){core->bcWidth, core->bcHeight, core->bcBitCount, BI_RGB, 0, CORE};
    }
    return (Shape){header->biWidth, header->biHeight, header->biBitCount, header->biCompression, header->biClrUsed, header->biSize};
}

static unsigned colors_of(const Shape *shape)
{
    if (shape->depth > 8) return 0;
    const unsigned most = 1u << shape->depth;
    return shape->used && shape->used < most ? shape->used : most;
}

size_t kit_dib_bits_at(const BITMAPINFO *info, UINT usage)
{
    const Shape shape = shape_of(info);
    const size_t one = usage == DIB_PAL_COLORS ? 2 : shape.size == CORE ? 3 : 4;
    if (shape.depth > 8) return shape.size + (shape.packing == BI_BITFIELDS && shape.size == sizeof(BITMAPINFOHEADER) ? 12 : shape.size == CORE ? 0 : (size_t)shape.used * 4);
    return shape.size + (shape.used && shape.size != CORE ? shape.used : 1u << shape.depth) * one;
}

static void read_colors(KitDib *dib, HDC dc, const BITMAPINFO *info, const Shape *shape, UINT usage)
{
    const uint8_t *at = (const uint8_t *)info + shape->size;
    dib->color_count = colors_of(shape);
    for (unsigned i = 0; i < dib->color_count; ++i) {
        if (usage == DIB_PAL_COLORS) {
            uint16_t index;
            memcpy(&index, at + i * 2, sizeof index);
            const uint32_t color = gdi_plain_color(gdi_dc(dc), 0x01000000u | index);
            dib->colors[i] = (color & 255) << 16 | (color & 0xff00) | color >> 16;
        } else {
            const uint8_t *color = at + i * (shape->size == CORE ? 3 : 4);
            dib->colors[i] = (uint32_t)color[2] << 16 | (uint32_t)color[1] << 8 | color[0];
        }
    }
}

bool kit_dib_open(KitDib *dib, HDC dc, const BITMAPINFO *info, const void *bits, UINT usage)
{
    memset(dib, 0, sizeof *dib);
    if (!info || usage > DIB_PAL_COLORS || (info->bmiHeader.biSize != CORE && (info->bmiHeader.biSize < sizeof(BITMAPINFOHEADER) || info->bmiHeader.biSize > 4096)))
        return SetLastError(ERROR_INVALID_PARAMETER), false;
    const Shape shape = shape_of(info);
    const bool packed = kit_dib_is_packed(info);
    dib->width = shape.width, dib->height = abs(shape.height), dib->depth = shape.depth, dib->top_down = shape.height < 0;
    dib->masked = shape.packing == BI_BITFIELDS && (dib->depth == 16 || dib->depth == 32);
    if (dib->width <= 0 || dib->width > LARGEST || !shape.height || shape.height > LARGEST || shape.height < -LARGEST || (shape.packing != BI_RGB && !dib->masked && !packed) ||
        (dib->depth != 1 && dib->depth != 4 && dib->depth != 8 && dib->depth != 16 && dib->depth != 24 && dib->depth != 32) ||
        (usage == DIB_PAL_COLORS && dib->depth > 8)) return SetLastError(ERROR_INVALID_PARAMETER), false;
    dib->stride = kit_dib_stride(dib->width, dib->depth);
    memcpy(dib->masks, dib->masked ? (const void *)((const uint8_t *)info + sizeof(BITMAPINFOHEADER)) : dib->depth == 16 ? MASKS_16 : MASKS_32, sizeof dib->masks);
    dib->as_shown = dib->depth == 32 && !memcmp(dib->masks, MASKS_32, sizeof MASKS_32);
    if (dib->depth <= 8) read_colors(dib, dc, info, &shape, usage);
    dib->bits = bits;
    if (!packed || !bits) return true;
    const void *plain;
    dib->own = kit_dib_unpacked(info, bits, 0, &plain);
    dib->bits = plain;
    return dib->own != NULL;
}

void kit_dib_close(KitDib *dib)
{
    free(dib->own);
    dib->own = NULL;
}

static uint32_t channel(uint32_t value, uint32_t mask)
{
    if (!mask) return 0;
    uint32_t top = mask >> __builtin_ctz(mask);
    return (uint32_t)((uint64_t)((value & mask) >> __builtin_ctz(mask)) * 255 / top);
}

void kit_dib_read(const KitDib *dib, int row, int x, int count, uint32_t *out)
{
    const uint8_t *in = dib->bits + dib->stride * (size_t)row;
    const uint32_t *masks = dib->masks;
    switch (dib->depth) {
    case 32:
        memcpy(out, in + (size_t)x * 4, (size_t)count * 4);
        if (dib->as_shown) for (int i = 0; i < count; ++i) out[i] &= 0xffffff;
        else for (int i = 0; i < count; ++i) out[i] = channel(out[i], masks[0]) << 16 | channel(out[i], masks[1]) << 8 | channel(out[i], masks[2]);
        break;
    case 24:
        in += (size_t)x * 3;
        for (int i = 0; i < count; ++i, in += 3) out[i] = (uint32_t)in[2] << 16 | (uint32_t)in[1] << 8 | in[0];
        break;
    case 16:
        in += (size_t)x * 2;
        for (int i = 0; i < count; ++i) {
            const uint32_t value = in[i * 2] | (uint32_t)in[i * 2 + 1] << 8;
            out[i] = channel(value, masks[0]) << 16 | channel(value, masks[1]) << 8 | channel(value, masks[2]);
        }
        break;
    case 8: for (int i = 0; i < count; ++i) out[i] = dib->colors[in[x + i]]; break;
    case 4: for (int i = 0; i < count; ++i) out[i] = dib->colors[in[(x + i) / 2] >> ((x + i) & 1 ? 0 : 4) & 15]; break;
    default: for (int i = 0; i < count; ++i) out[i] = dib->colors[in[(x + i) / 8] >> (7 - (x + i) % 8) & 1]; break;
    }
}

/* The bits hold only the rows from start on. A bottom-up bitmap counts its rows, and source_y, from the bottom. */
int WINAPI SetDIBitsToDevice(HDC dc, int x, int y, DWORD width, DWORD height, int source_x, int source_y, UINT start,
                             UINT lines, const void *bits, const BITMAPINFO *info, UINT usage)
{
    KitDib dib;
    HBITMAP out = GetCurrentObject(dc, OBJ_BITMAP);
    RRGdiBitmapInfo to;
    if (!bits || !out || !rr_gdi_bitmap_info(OBJ(out), &to) || !kit_dib_open(&dib, dc, info, bits, usage)) return 0;
    if (dib.own) start = 0, lines = (UINT)dib.height;
    uint32_t *made = malloc((size_t)to.width * 4);
    if (!made) return kit_dib_close(&dib), 0;
    const GdiDC *target = gdi_dc(dc);
    RRGdiPoint at = gdi_to_device(&target->state, x, y);
    x = at.x, y = at.y;
    lines = start < (UINT)dib.height ? min(lines, (UINT)dib.height - start) : 0;
    for (int64_t j = max(0, -(int64_t)y); j < height && y + j < to.height; ++j) {
        int64_t row = source_y + (dib.top_down ? j : (int64_t)height - 1 - j) - start;
        if (row < 0 || row >= lines) continue;
        const int64_t first = max(0, max(-(int64_t)x, -(int64_t)source_x)), last = min((int64_t)width, min((int64_t)to.width - x, (int64_t)dib.width - source_x));
        if (first >= last) break;
        kit_dib_read(&dib, (int)row, (int)(source_x + first), (int)(last - first), made);
        for (int64_t from = first, end; from < last; from = end) { /* without what is outside the clip area */
            bool shows = !target->state.clipped || kit_point_shows(target, (int)(x + from), (int)(y + j));
            for (end = from + 1; end < last && (!target->state.clipped || kit_point_shows(target, (int)(x + end), (int)(y + j)) == shows); ++end) {
                if (!target->state.clipped) end = last - 1;
            }
            if (shows) rr_gdi_write_rgb(OBJ(out), (int)(x + from), (int)(y + j), (int)(end - from), made + (from - first));
        }
    }
    free(made);
    kit_dib_close(&dib);
    kit_dc_changed(dc);
    return (int)lines;
}

/* The source counts from the lower left corner of a bottom-up bitmap, and the picture is drawn upright. */
int WINAPI StretchDIBits(HDC dc, int x, int y, int width, int height, int source_x, int source_y, int source_width, int source_height,
                         const void *bits, const BITMAPINFO *info, UINT usage, DWORD rop)
{
    KitDib dib;
    if (!gdi_dc(dc)) return SetLastError(ERROR_INVALID_HANDLE), 0;
    if (info && info->bmiHeader.biSize >= sizeof(BITMAPINFOHEADER) && (info->bmiHeader.biCompression == 4 || info->bmiHeader.biCompression == 5)) /* BI_JPEG, BI_PNG: for printers */
        return SetLastError(ERROR_NOT_SUPPORTED), (int)GDI_ERROR;
    if (!bits) return SetLastError(ERROR_INVALID_PARAMETER), 0;
    if (!kit_dib_open(&dib, dc, info, bits, usage)) return 0;
    int done = 0;
    if (rop == SRCCOPY && width == source_width && height == source_height && width > 0 && height > 0 && !gdi_mapped(&gdi_dc(dc)->state)) {
        done = SetDIBitsToDevice(dc, x, y, (DWORD)width, (DWORD)height, source_x, source_y, 0, (UINT)dib.height, bits, info, usage) ? dib.height : 0;
        return kit_dib_close(&dib), done;
    }
    HBITMAP bitmap = kit_create_bitmap32(dib.width, dib.height);
    HDC memory = bitmap ? CreateCompatibleDC(dc) : NULL;
    uint32_t *pixels;
    int columns, rows, stride;
    if (memory && kit_bitmap_pixels(bitmap, &pixels, &columns, &rows, &stride)) {
        for (int row = 0; row < dib.height; ++row) kit_dib_read(&dib, dib.top_down ? row : dib.height - 1 - row, 0, dib.width, pixels + (ptrdiff_t)row * stride);
        HGDIOBJ before = SelectObject(memory, bitmap);
        if (!dib.top_down) source_y = dib.height - source_y - source_height;
        if (StretchBlt(dc, x, y, width, height, memory, source_x, source_y, source_width, source_height, rop)) done = dib.height;
        SelectObject(memory, before);
    }
    if (memory) DeleteDC(memory);
    if (bitmap) DeleteObject(bitmap);
    kit_dib_close(&dib);
    return done;
}

static void to_two_colors(uint32_t *row, int count)
{
    for (int i = 0; i < count; ++i) row[i] = (row[i] >> 16 & 255) + (row[i] >> 8 & 255) + (row[i] & 255) >= 383 ? 0xffffff : 0;
}

/* The bitmap's own pixels, whatever is selected or clipped. Pixels of the same form are taken as they are, with their alpha. */
int WINAPI SetDIBits(HDC dc, HBITMAP bitmap, UINT start, UINT lines, const void *bits, const BITMAPINFO *info, UINT usage)
{
    KitDib dib;
    GdiBitmap *to = gdi_typed(bitmap, RR_GDI_BITMAP);
    if (!to || to->base.stock) return SetLastError(ERROR_INVALID_HANDLE), 0;
    if (!bits) return SetLastError(ERROR_INVALID_PARAMETER), 0;
    if (!kit_dib_open(&dib, dc, info, bits, usage)) return 0;
    if (dib.own) start = 0, lines = (UINT)dib.height;
    lines = start < (UINT)dib.height ? min(lines, (UINT)dib.height - start) : 0;
    const int width = min(dib.width, to->width);
    uint32_t *row = malloc((size_t)width * sizeof *row);
    const bool same = !to->two_colors && to->bpp == dib.depth && dib.depth >= 8 && (dib.depth > 8 || (to->color_count >= dib.color_count && !memcmp(to->colors, dib.colors, dib.color_count * sizeof *dib.colors))) &&
                      (dib.depth == 24 || dib.depth == 8 || !memcmp(to->masks, dib.masks, sizeof dib.masks));
    for (UINT i = 0; row && i < lines; ++i) {
        const int y = dib.top_down ? (int)(start + i) : dib.height - 1 - (int)(start + i);
        if (y < 0 || y >= to->height) continue;
        if (same) {
            uint8_t *at = to->bits + (size_t)(to->top_down ? y : to->height - 1 - y) * (size_t)to->stride;
            memcpy(at, dib.bits + dib.stride * i, (size_t)width * (size_t)dib.depth / 8);
            continue;
        }
        kit_dib_read(&dib, (int)i, 0, width, row);
        if (to->two_colors) to_two_colors(row, width);
        rr_gdi_write_rgb(&to->base, 0, y, width, row);
    }
    to->drawn = true;
    free(row);
    kit_dib_close(&dib);
    return row ? (int)lines : 0;
}

/* `header` tells the size, and `info` with `bits` the pixels, for CBM_INIT. CBM_CREATEDIB was for Windows 3. */
HBITMAP WINAPI CreateDIBitmap(HDC dc, const BITMAPINFOHEADER *header, DWORD init, const void *bits, const BITMAPINFO *info, UINT usage)
{
    enum { INIT = 4 };
    if (!header) return SetLastError(ERROR_INVALID_PARAMETER), NULL;
    const Shape shape = shape_of((const BITMAPINFO *)(const void *)header);
    HBITMAP bitmap = CreateCompatibleBitmap(dc, abs(shape.width), abs(shape.height));
    if (bitmap && init & INIT && !SetDIBits(dc, bitmap, 0, (UINT)abs(shape.height), bits, info, usage)) return DeleteObject(bitmap), NULL;
    return bitmap;
}

HBITMAP WINAPI CreateDIBSection(HDC dc, const BITMAPINFO *info, UINT usage, void **bits, HANDLE section, DWORD offset)
{
    KitDib dib;
    if (bits) *bits = NULL;
    if (section || offset || !kit_dib_open(&dib, dc, info, NULL, usage) || kit_dib_is_packed(info)) return NULL;
    return (HBITMAP)rr_gdi_create_dib(dib.width, dib.top_down ? -dib.height : dib.height, (uint16_t)dib.depth, dib.masked ? dib.masks : NULL,
                                      (const uint8_t *)dib.colors, dib.color_count, bits);
}

HBRUSH WINAPI CreateDIBPatternBrushPt(const void *packed, UINT usage)
{
    const BITMAPINFO *info = packed;
    KitDib dib;
    if (!info || !kit_dib_open(&dib, NULL, info, (const BYTE *)packed + kit_dib_bits_at(info, usage), usage)) return SetLastError(ERROR_INVALID_PARAMETER), NULL;
    uint32_t *pixels = malloc((size_t)dib.width * (size_t)dib.height * sizeof *pixels);
    for (int row = 0; pixels && row < dib.height; ++row) kit_dib_read(&dib, dib.top_down ? row : dib.height - 1 - row, 0, dib.width, pixels + (size_t)row * (size_t)dib.width);
    HBRUSH brush = pixels ? (HBRUSH)rr_gdi_create_pattern_brush(pixels, dib.width, dib.height, false) : NULL;
    free(pixels);
    kit_dib_close(&dib);
    return brush;
}
