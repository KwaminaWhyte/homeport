/* The formats that films use: brightness for each pixel, and two colour differences for two or four pixels together. The layouts and
 * the numbers are those of Microsoft's "Recommended 8-Bit YUV Formats for Video Rendering", for BT.601. */
#include "pixels.h"

#include <algorithm>

static const struct { DWORD code, bits; } FORMATS[] = {{FOURCC_YUY2, 16}, {FOURCC_UYVY, 16}, {FOURCC_YVYU, 16}, {FOURCC_YV12, 12}, {FOURCC_IYUV, 12}, {FOURCC_I420, 12}};

DWORD yuv_bits(DWORD fourcc)
{
    for (const auto &format : FORMATS) if (format.code == fourcc) return format.bits;
    return 0;
}

static inline uint32_t color_of(int y, int u, int v)
{
    const auto clip = [](int value) { return (uint32_t)std::clamp(value >> 8, 0, 255); };
    const int c = 298 * (y - 16) + 128, d = u - 128, e = v - 128;
    return 0xff000000u | clip(c + 409 * e) << 16 | clip(c - 100 * d - 208 * e) << 8 | clip(c + 516 * d);
}

/* The planes of colour behind that of brightness have half its pitch, and half its lines. */
static LONG half(LONG value) { return (value + 1) / 2; }
size_t planar_size(LONG pitch, LONG height) { return (size_t)pitch * (size_t)height + (size_t)(pitch / 2) * (size_t)half(height) * 2; }

void yuv_to_argb(const Image &from, DWORD fourcc, uint32_t *to)
{
    if (is_planar(fourcc)) {
        const BYTE *first = from.pixels + (ptrdiff_t)from.pitch * from.height, *second = first + (ptrdiff_t)(from.pitch / 2) * half(from.height);
        const BYTE *u = fourcc == FOURCC_YV12 ? second : first, *v = fourcc == FOURCC_YV12 ? first : second;
        for (LONG y = 0; y < from.height; ++y) {
            const BYTE *bright = from.pixels + (ptrdiff_t)y * from.pitch;
            const ptrdiff_t row = (ptrdiff_t)(y / 2) * (from.pitch / 2);
            for (LONG x = 0; x < from.width; ++x) *to++ = color_of(bright[x], u[row + x / 2], v[row + x / 2]);
        }
        return;
    }
    const int bright = fourcc == FOURCC_UYVY ? 1 : 0, u = fourcc == FOURCC_UYVY ? 0 : fourcc == FOURCC_YVYU ? 3 : 1, v = fourcc == FOURCC_UYVY ? 2 : fourcc == FOURCC_YVYU ? 1 : 3;
    for (LONG y = 0; y < from.height; ++y) {
        const BYTE *row = from.pixels + (ptrdiff_t)y * from.pitch;
        for (LONG x = 0; x < from.width; ++x) {
            const BYTE *pair = row + x / 2 * 4;
            *to++ = color_of(pair[bright + x % 2 * 2], pair[u], pair[v]);
        }
    }
}

void copy_planes(const Image &to, const Image &from)
{
    BYTE *out = to.pixels;
    const BYTE *in = from.pixels;
    for (int plane = 0; plane < 3; ++plane) {
        const LONG rows = plane ? half(from.height) : from.height, bytes = plane ? half(from.width) : from.width;
        const LONG out_pitch = plane ? to.pitch / 2 : to.pitch, in_pitch = plane ? from.pitch / 2 : from.pitch;
        for (LONG y = 0; y < rows; ++y, out += out_pitch, in += in_pitch) memmove(out, in, (size_t)bytes);
    }
}
