/* DXT1 to 5: blocks of 4x4 pixels with two colours and what lies between them, as Microsoft documents them. */
#include "pixels.h"

static uint32_t color_of(DWORD c)
{
    DWORD red = c >> 11 & 31, green = c >> 5 & 63, blue = c & 31;
    return (red << 3 | red >> 2) << 16 | (green << 2 | green >> 4) << 8 | (blue << 3 | blue >> 2);
}

/* `a` and `b` in the shares given, out of their sum. */
static uint32_t between(uint32_t a, uint32_t b, DWORD share_a, DWORD share_b)
{
    uint32_t mixed = 0;
    for (int shift = 0; shift < 24; shift += 8)
        mixed |= ((a >> shift & 255) * share_a + (b >> shift & 255) * share_b) / (share_a + share_b) << shift;
    return mixed;
}

/* Three colours and a clear one are only for DXT1, where the first colour is not the larger. */
static void block_colors(const BYTE *in, bool may_be_clear, uint32_t out[16])
{
    DWORD first = in[0] | (DWORD)in[1] << 8, second = in[2] | (DWORD)in[3] << 8;
    uint32_t colors[4] = {color_of(first), color_of(second), 0, 0};
    if (first > second || !may_be_clear) {
        colors[2] = between(colors[0], colors[1], 2, 1), colors[3] = between(colors[0], colors[1], 1, 2);
        for (uint32_t &color : colors) color |= 0xff000000;
    } else {
        colors[2] = between(colors[0], colors[1], 1, 1);
        for (int i = 0; i < 3; ++i) colors[i] |= 0xff000000;
    }
    for (int i = 0; i < 16; ++i) out[i] = colors[in[4 + i / 4] >> (i % 4 * 2) & 3];
}

/* DXT2 and 3 give each pixel 4 bits of alpha. */
static void plain_alpha(const BYTE *in, uint32_t pixels[16])
{
    for (int i = 0; i < 16; ++i) {
        DWORD alpha = in[i / 2] >> (i % 2 * 4) & 15;
        pixels[i] = (pixels[i] & 0xffffff) | alpha * 17 << 24;
    }
}

/* DXT4 and 5 give each pixel one of eight steps between two. */
static void stepped_alpha(const BYTE *in, uint32_t pixels[16])
{
    DWORD steps[8] = {in[0], in[1], 0, 0, 0, 0, 0, 255};
    DWORD last = in[0] > in[1] ? 7 : 5;
    for (DWORD i = 1; i < last; ++i) steps[i + 1] = (steps[0] * (last - i) + steps[1] * i) / last;
    uint64_t which = 0;
    for (int i = 0; i < 6; ++i) which |= (uint64_t)in[2 + i] << (8 * i);
    for (int i = 0; i < 16; ++i) pixels[i] = (pixels[i] & 0xffffff) | steps[which >> (3 * i) & 7] << 24;
}

void dxt_to_argb(const BYTE *blocks, LONG width, LONG height, DWORD fourcc, uint32_t *to)
{
    for (LONG top = 0; top < height; top += 4) {
        for (LONG left = 0; left < width; left += 4) {
            uint32_t pixels[16];
            block_colors(fourcc == FOURCC_DXT1 ? blocks : blocks + 8, fourcc == FOURCC_DXT1, pixels);
            if (fourcc == FOURCC_DXT2 || fourcc == FOURCC_DXT3) plain_alpha(blocks, pixels);
            if (fourcc == FOURCC_DXT4 || fourcc == FOURCC_DXT5) stepped_alpha(blocks, pixels);
            blocks += fourcc == FOURCC_DXT1 ? 8 : 16;
            for (LONG y = top; y < height && y < top + 4; ++y) {
                for (LONG x = left; x < width && x < left + 4; ++x) to[(ptrdiff_t)y * width + x] = pixels[(y - top) * 4 + x - left];
            }
        }
    }
}
