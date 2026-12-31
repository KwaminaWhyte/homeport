/* Reading a bitmap's pixels into memory of the program: GetDIBits. */
#include "dib.h"
#include "../compat/gdi_internal.h"

#include <stdlib.h>
#include <string.h>

enum { CORE = sizeof(BITMAPCOREHEADER) };
static const uint32_t MASKS_16[3] = {0x7c00, 0x03e0, 0x001f}, MASKS_32[3] = {0xff0000, 0x00ff00, 0x0000ff};
static const uint32_t SIXTEEN[16] = {0, 0x800000, 0x008000, 0x808000, 0x000080, 0x800080, 0x008080, 0x808080, 0xc0c0c0, 0xff0000, 0x00ff00, 0xffff00, 0x0000ff, 0xff00ff, 0x00ffff, 0xffffff};

/* What the bitmap is like, told in the header: its own form, or the size of the picture in the form that is asked for. */
static int describe(const GdiBitmap *from, BITMAPINFO *info)
{
    BITMAPINFOHEADER *header = &info->bmiHeader;
    const int depth = from->two_colors ? 1 : from->bpp;
    if (header->biSize == CORE) {
        BITMAPCOREHEADER *core = (BITMAPCOREHEADER *)(void *)info;
        if (!core->bcBitCount) core->bcWidth = (WORD)from->width, core->bcHeight = (WORD)from->height, core->bcPlanes = 1, core->bcBitCount = (WORD)depth;
        return from->height;
    }
    if (header->biBitCount) {
        header->biSizeImage = (DWORD)(kit_dib_stride(header->biWidth, header->biBitCount) * (size_t)abs(header->biHeight));
        return from->height;
    }
    const bool masked = (depth == 16 && memcmp(from->masks, MASKS_16, sizeof MASKS_16)) || (depth == 32 && memcmp(from->masks, MASKS_32, sizeof MASKS_32));
    header->biWidth = from->width, header->biHeight = from->height, header->biPlanes = 1;
    header->biBitCount = (WORD)depth, header->biCompression = masked ? BI_BITFIELDS : BI_RGB;
    header->biSizeImage = (DWORD)(kit_dib_stride(from->width, depth) * (size_t)from->height);
    header->biXPelsPerMeter = header->biYPelsPerMeter = 0, header->biClrUsed = header->biClrImportant = 0;
    if (masked && header->biSize == sizeof *header) memcpy(info->bmiColors, from->masks, sizeof from->masks);
    return from->height;
}

/* The colors of a picture with 8 bits or less, and whether the bitmap's own numbers fit them. */
static bool choose_colors(const GdiBitmap *from, HDC dc, int depth, UINT usage, uint32_t colors[256])
{
    const unsigned count = 1u << depth;
    const GdiDC *target = gdi_dc(dc);
    const bool chosen = target && !target->state.palette->base.stock;
    if (usage != DIB_PAL_COLORS && from->bpp <= depth) {
        memcpy(colors, from->colors, from->color_count * sizeof *colors);
        return true;
    }
    for (unsigned i = 0; i < count; ++i) {
        if (usage == DIB_PAL_COLORS || (chosen && depth == 8)) {
            const uint32_t color = gdi_plain_color(target, 0x01000000u | i);
            colors[i] = (color & 255) << 16 | (color & 0xff00) | color >> 16;
        } else {
            colors[i] = depth == 1 ? (i ? 0xffffff : 0) : depth == 4 ? SIXTEEN[i] : ((i >> 5) * 255 / 7) << 16 | ((i >> 2 & 7) * 255 / 7) << 8 | (i & 3) * 255 / 3;
        }
    }
    return false;
}

static void write_colors(BITMAPINFO *info, int depth, UINT usage, const uint32_t colors[256])
{
    const unsigned count = 1u << depth;
    uint8_t *at = (uint8_t *)info + info->bmiHeader.biSize;
    for (unsigned i = 0; i < count; ++i) {
        const uint16_t index = (uint16_t)i;
        if (usage == DIB_PAL_COLORS) memcpy(at + i * 2, &index, sizeof index);
        else if (info->bmiHeader.biSize == CORE) memcpy(at + i * 3, &colors[i], 3);
        else memcpy(at + i * 4, &colors[i], 4);
    }
}

static unsigned nearest(const uint32_t *colors, unsigned count, uint32_t color)
{
    unsigned best = 0;
    int least = INT32_MAX;
    for (unsigned i = 0; i < count && least; ++i) {
        const int r = (int)(colors[i] >> 16 & 255) - (int)(color >> 16 & 255), g = (int)(colors[i] >> 8 & 255) - (int)(color >> 8 & 255), b = (int)(colors[i] & 255) - (int)(color & 255);
        const int away = r * r + g * g + b * b;
        if (away < least) least = away, best = i;
    }
    return best;
}

static uint32_t packed(uint32_t rgb, const uint32_t masks[3])
{
    uint32_t value = 0;
    for (int i = 0; i < 3; ++i) {
        const uint32_t part = rgb >> (16 - 8 * i) & 255;
        if (masks[i]) value |= (uint32_t)((uint64_t)part * (masks[i] >> __builtin_ctz(masks[i])) / 255) << __builtin_ctz(masks[i]);
    }
    return value;
}

/* Without memory for the pixels it tells what they are like. Rows count from the bottom of a bottom-up picture, from the top of the other. */
int WINAPI GetDIBits(HDC dc, HBITMAP bitmap, UINT start, UINT lines, LPVOID bits, LPBITMAPINFO info, UINT usage)
{
    const GdiBitmap *from = gdi_typed(bitmap, RR_GDI_BITMAP);
    if (!from || !info || usage > DIB_PAL_COLORS || (info->bmiHeader.biSize != CORE && info->bmiHeader.biSize < sizeof(BITMAPINFOHEADER))) return SetLastError(ERROR_INVALID_PARAMETER), 0;
    KitDib to;
    uint32_t colors[256] = {0}, last = 0;
    unsigned index = 0;
    if (!bits) {
        const bool own_form = info->bmiHeader.biSize == CORE ? !((BITMAPCOREHEADER *)(void *)info)->bcBitCount : !info->bmiHeader.biBitCount;
        const int height = describe(from, info), depth = info->bmiHeader.biSize == CORE ? ((BITMAPCOREHEADER *)(void *)info)->bcBitCount : info->bmiHeader.biBitCount;
        if (!own_form && depth <= 8) choose_colors(from, dc, depth, usage, colors), write_colors(info, depth, usage, colors); /* the documentation: a zero depth gets no colors */
        return height;
    }
    if (kit_dib_is_packed(info) || !kit_dib_open(&to, dc, info, NULL, usage)) return SetLastError(ERROR_INVALID_PARAMETER), 0;
    const int width = min(to.width, from->width), depth = to.depth;
    const bool own_numbers = depth <= 8 && choose_colors(from, dc, depth, usage, colors), plain = !to.masked || to.as_shown;
    const bool with_alpha = depth == 32 && to.as_shown && from->bpp == 32 && !memcmp(from->masks, MASKS_32, sizeof MASKS_32);
    uint32_t *row = malloc((size_t)from->width * sizeof *row);
    if (!row) return SetLastError(ERROR_NOT_ENOUGH_MEMORY), 0;
    int done = 0;
    for (UINT i = 0; i < lines && start + i < (UINT)min(to.height, from->height); ++i, ++done) {
        const int y = to.top_down ? (int)(start + i) : from->height - 1 - (int)(start + i);
        uint8_t *out = (uint8_t *)bits + to.stride * i;
        memset(out, 0, to.stride);
        if (with_alpha) {
            memcpy(out, from->bits + (size_t)(from->top_down ? y : from->height - 1 - y) * (size_t)from->stride, (size_t)width * 4);
            continue;
        }
        if (!own_numbers) rr_gdi_read_rgb(&from->base, 0, y, width, row);
        for (int x = 0; x < width; ++x) {
            if (depth <= 8) {
                if (own_numbers) index = gdi_get_pixel(from, x, y);
                else if (!x || row[x] != last) last = row[x], index = nearest(colors, 1u << depth, last);
                out[x * depth / 8] |= (uint8_t)(index << (8 - depth - x * depth % 8));
            } else {
                const uint32_t value = plain && depth != 16 ? row[x] : packed(row[x], to.masks);
                memcpy(out + (size_t)x * (size_t)depth / 8, &value, (size_t)depth / 8);
            }
        }
    }
    free(row);
    if (depth <= 8) write_colors(info, depth, usage, colors);
    if (info->bmiHeader.biSize != CORE) {
        info->bmiHeader.biPlanes = 1, info->bmiHeader.biClrUsed = info->bmiHeader.biClrImportant = 0;
        info->bmiHeader.biSizeImage = (DWORD)(to.stride * (size_t)to.height);
    }
    return done;
}
