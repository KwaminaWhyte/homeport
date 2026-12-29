/* Reading a bitmap's pixels into memory of the program: GetDIBits. */
#include "kit.h"
#include "../compat/gdi_native.h"

#include <stdlib.h>
#include <string.h>

static size_t stride_of(int width, int depth) { return ((size_t)width * (size_t)depth + 31) / 32 * 4; }

/* Without memory for the pixels it tells what they are like. Rows count from the bottom, whichever way they are asked for. */
int WINAPI GetDIBits(HDC dc, HBITMAP bitmap, UINT start, UINT lines, LPVOID bits, LPBITMAPINFO info, UINT usage)
{
    (void)dc;
    RRGdiBitmapInfo from;
    const RRGdiObject *object = (const RRGdiObject *)(void *)bitmap;
    if (!bitmap || !info || usage != DIB_RGB_COLORS || info->bmiHeader.biSize < sizeof(BITMAPINFOHEADER) || !rr_gdi_bitmap_info(object, &from))
        return SetLastError(ERROR_INVALID_PARAMETER), 0;
    BITMAPINFOHEADER *header = &info->bmiHeader;
    if (!bits) {
        if (!header->biBitCount) {
            header->biWidth = from.width, header->biHeight = from.height, header->biPlanes = 1;
            header->biBitCount = from.bits_per_pixel, header->biCompression = BI_RGB;
            header->biSizeImage = (DWORD)(stride_of(from.width, from.bits_per_pixel) * (size_t)from.height);
            header->biXPelsPerMeter = header->biYPelsPerMeter = 0, header->biClrUsed = header->biClrImportant = 0;
        } else header->biSizeImage = (DWORD)(stride_of(header->biWidth, header->biBitCount) * (size_t)abs(header->biHeight));
        return from.height;
    }
    int depth = header->biBitCount, height = abs(header->biHeight), width = min(header->biWidth, from.width);
    if (header->biCompression != BI_RGB || (depth != 16 && depth != 24 && depth != 32) || width <= 0) return SetLastError(ERROR_INVALID_PARAMETER), 0;
    uint32_t *row = malloc((size_t)from.width * sizeof *row);
    if (!row) return 0;
    size_t stride = stride_of(header->biWidth, depth);
    int done = 0;
    for (UINT i = 0; i < lines && start + i < (UINT)min(height, from.height); ++i, ++done) {
        int y = header->biHeight < 0 ? (int)(start + i) : from.height - 1 - (int)(start + i);
        uint8_t *out = (uint8_t *)bits + stride * i;
        if (!rr_gdi_read_rgb(object, 0, y, width, row)) break;
        memset(out, 0, stride);
        for (int x = 0; x < width; ++x) {
            uint32_t c = row[x];
            uint16_t small = (uint16_t)(c >> 9 & 0x7c00) | (uint16_t)(c >> 6 & 0x3e0) | (uint16_t)(c >> 3 & 0x1f);
            if (depth == 16) memcpy(out + x * 2, &small, 2);
            else memcpy(out + x * depth / 8, &c, depth == 32 ? 4 : 3);
        }
    }
    free(row);
    return done;
}
