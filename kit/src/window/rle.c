/* Bitmaps packed as runs, BI_RLE8 and BI_RLE4, made plain again. Microsoft Learn, "Bitmap Compression". */
#include "kit.h"

#include <stdlib.h>
#include <string.h>

enum { LARGEST = 16384, COLORS = 256, END_OF_LINE = 0, END_OF_BITMAP = 1, MOVE = 2 };

typedef struct Rows { uint8_t *at; size_t stride; int width, height, x, y; bool four; } Rows;

static void put(Rows *rows, unsigned value)
{
    if (rows->x < rows->width && rows->y < rows->height) {
        uint8_t *at = rows->at + (size_t)rows->y * rows->stride + (rows->four ? rows->x / 2 : rows->x);
        *at = !rows->four ? (uint8_t)value : rows->x & 1 ? (uint8_t)((*at & 0xf0) | value) : (uint8_t)((*at & 15) | value << 4);
    }
    if (rows->x < rows->width) ++rows->x;
}

/* What a run leaves out has the first color: the documentation says nothing of it. */
static void unpack(Rows *rows, const uint8_t *in, size_t size)
{
    size_t i = 0;
    while (i + 1 < size && rows->y < rows->height) {
        unsigned count = in[i], value = in[i + 1];
        i += 2;
        if (count) {
            for (unsigned n = 0; n < count; ++n) put(rows, !rows->four ? value : n & 1 ? value & 15 : value >> 4);
        } else if (value == END_OF_LINE) {
            rows->x = 0, ++rows->y;
        } else if (value == END_OF_BITMAP) {
            return;
        } else if (value == MOVE) {
            if (i + 1 >= size) return;
            rows->x = min(rows->x + in[i], rows->width), rows->y += in[i + 1];
            i += 2;
        } else { /* so many pixels as they are, up to a whole WORD */
            size_t bytes = rows->four ? (value + 1) / 2 : value;
            if (bytes > size - i) return;
            for (unsigned n = 0; n < value; ++n) put(rows, !rows->four ? in[i + n] : n & 1 ? in[i + n / 2] & 15 : in[i + n / 2] >> 4);
            i += (bytes + 1) & ~(size_t)1;
        }
    }
}

bool kit_dib_is_packed(const BITMAPINFO *info)
{
    const BITMAPINFOHEADER *header = &info->bmiHeader;
    return (header->biCompression == BI_RLE8 && header->biBitCount == 8) || (header->biCompression == BI_RLE4 && header->biBitCount == 4);
}

BITMAPINFO *kit_dib_unpacked(const BITMAPINFO *info, const void *bits, size_t size, const void **plain)
{
    const BITMAPINFOHEADER *header = &info->bmiHeader;
    if (!size) size = header->biSizeImage; /* a packed one has to say it */
    if (!kit_dib_is_packed(info) || !bits || !size || header->biSize < sizeof *header || header->biWidth <= 0 || header->biWidth > LARGEST ||
        header->biHeight <= 0 || header->biHeight > LARGEST) return SetLastError(ERROR_INVALID_PARAMETER), NULL; /* one from the top down cannot be packed */
    Rows rows = {.stride = ((size_t)header->biWidth * header->biBitCount + 31) / 32 * 4, .width = header->biWidth, .height = header->biHeight, .four = header->biBitCount == 4};
    size_t colors = header->biClrUsed ? min(header->biClrUsed, (DWORD)COLORS) : (size_t)1 << header->biBitCount, before = sizeof *header + COLORS * sizeof(RGBQUAD);
    uint8_t *made = calloc(1, before + rows.stride * (size_t)rows.height);
    if (!made) return SetLastError(ERROR_NOT_ENOUGH_MEMORY), NULL;
    BITMAPINFO *out = (BITMAPINFO *)(void *)made;
    out->bmiHeader = *header;
    out->bmiHeader.biSize = sizeof *header, out->bmiHeader.biCompression = BI_RGB, out->bmiHeader.biSizeImage = 0, out->bmiHeader.biClrUsed = (DWORD)colors;
    memcpy(made + sizeof *header, (const uint8_t *)info + header->biSize, colors * sizeof(RGBQUAD));
    rows.at = made + before;
    unpack(&rows, bits, size);
    *plain = rows.at;
    return out;
}
