/* Drawing from device-independent bitmaps: pixels a program holds in its own memory. */
#include "kit.h"
#include "blit.h"

#include <stdlib.h>
#include <string.h>

typedef struct Dib {
    int width, height, depth;
    bool top_down;
    size_t stride;
    const uint8_t *colors, *bits;
    unsigned color_count;
    uint32_t masks[3];
} Dib;

static bool open_dib(Dib *dib, const BITMAPINFO *info, const void *bits)
{
    const BITMAPINFOHEADER *header = &info->bmiHeader;
    *dib = (Dib){.width = header->biWidth, .height = abs(header->biHeight), .depth = header->biBitCount,
                 .top_down = header->biHeight < 0, .bits = bits};
    bool masked = header->biCompression == BI_BITFIELDS && (dib->depth == 16 || dib->depth == 32);
    if (header->biSize < sizeof *header || dib->width <= 0 || !dib->height || (header->biCompression != BI_RGB && !masked) ||
        (dib->depth != 1 && dib->depth != 4 && dib->depth != 8 && dib->depth != 16 && dib->depth != 24 && dib->depth != 32))
        return false;
    dib->stride = ((size_t)dib->width * (size_t)dib->depth + 31) / 32 * 4;
    dib->colors = (const uint8_t *)info + header->biSize;
    dib->color_count = dib->depth > 8 ? 0 : header->biClrUsed ? header->biClrUsed : 1u << dib->depth;
    static const uint32_t usual[2][3] = {{0x7c00, 0x03e0, 0x001f}, {0xff0000, 0x00ff00, 0x0000ff}};
    memcpy(dib->masks, masked ? (const void *)((const uint8_t *)info + sizeof *header) : usual[dib->depth == 32], sizeof dib->masks);
    return true;
}

static uint32_t channel(uint32_t value, uint32_t mask)
{
    if (!mask) return 0;
    uint32_t top = mask >> __builtin_ctz(mask);
    return (uint32_t)((uint64_t)((value & mask) >> __builtin_ctz(mask)) * 255 / top);
}

static uint32_t dib_pixel(const Dib *dib, const uint8_t *row, int x)
{
    unsigned index;
    switch (dib->depth) {
    case 24: return (uint32_t)row[x * 3 + 2] << 16 | (uint32_t)row[x * 3 + 1] << 8 | row[x * 3];
    case 16:
    case 32: {
        uint32_t value = 0;
        memcpy(&value, row + (size_t)x * (size_t)dib->depth / 8, (size_t)dib->depth / 8);
        return channel(value, dib->masks[0]) << 16 | channel(value, dib->masks[1]) << 8 | channel(value, dib->masks[2]);
    }
    case 8: index = row[x]; break;
    case 4: index = row[x / 2] >> (x & 1 ? 0 : 4) & 15; break;
    default: index = row[x / 8] >> (7 - x % 8) & 1; break;
    }
    if (index >= dib->color_count) return 0;
    const uint8_t *color = dib->colors + index * 4;
    return (uint32_t)color[2] << 16 | (uint32_t)color[1] << 8 | color[0];
}

/* The bits hold only the rows from start on. A bottom-up bitmap counts its rows, and source_y, from the bottom. */
int WINAPI SetDIBitsToDevice(HDC dc, int x, int y, DWORD width, DWORD height, int source_x, int source_y, UINT start,
                             UINT lines, const void *bits, const BITMAPINFO *info, UINT usage)
{
    if (bits && info && kit_dib_is_packed(info)) {
        const void *plain;
        BITMAPINFO *unpacked = kit_dib_unpacked(info, bits, 0, &plain);
        int done = unpacked ? SetDIBitsToDevice(dc, x, y, width, height, source_x, source_y, 0, (UINT)unpacked->bmiHeader.biHeight, plain, unpacked, usage) : 0;
        free(unpacked);
        return done;
    }
    Dib dib;
    HBITMAP out = GetCurrentObject(dc, OBJ_BITMAP);
    RRGdiBitmapInfo to;
    if (!bits || !info || usage != DIB_RGB_COLORS || !open_dib(&dib, info, bits) ||
        !out || !rr_gdi_bitmap_info((RRGdiObject *)(void *)out, &to)) return 0;
    uint32_t *made = malloc((size_t)to.width * 4);
    if (!made) return 0;
    const GdiDC *target = gdi_dc(dc);
    RRGdiPoint at = gdi_to_device(&target->state, x, y);
    x = at.x, y = at.y;
    lines = start < (UINT)dib.height ? min(lines, (UINT)dib.height - start) : 0;
    for (int64_t j = max(0, -(int64_t)y); j < height && y + j < to.height; ++j) {
        int64_t row = source_y + (dib.top_down ? j : (int64_t)height - 1 - j) - start;
        if (row < 0 || row >= lines) continue;
        const uint8_t *in = dib.bits + dib.stride * (size_t)row;
        int64_t first = max(0, max(-(int64_t)x, -(int64_t)source_x)), i = first;
        for (; i < width && x + i < to.width && source_x + i < dib.width; ++i) made[i - first] = dib_pixel(&dib, in, (int)(source_x + i));
        for (int64_t from = first, end; from < i; from = end) { /* without what is outside the clip area */
            bool shows = !target->state.clipped || kit_point_shows(target, (int)(x + from), (int)(y + j));
            for (end = from + 1; end < i && (!target->state.clipped || kit_point_shows(target, (int)(x + end), (int)(y + j)) == shows); ++end) {
                if (!target->state.clipped) end = i - 1;
            }
            if (shows) rr_gdi_write_rgb((RRGdiObject *)(void *)out, (int)(x + from), (int)(y + j), (int)(end - from), made + (from - first));
        }
    }
    free(made);
    kit_dc_changed(dc);
    return (int)lines;
}
