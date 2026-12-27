#include "pixels.h"

#include <vector>

PixelFormat format_of_depth(DWORD bits)
{
    if (bits == 8) return {8, 0, 0, 0};
    if (bits == 16) return {16, 0xf800, 0x07e0, 0x001f};
    return {bits, 0xff0000, 0x00ff00, 0x0000ff};
}

bool format_from(const DDPIXELFORMAT *in, PixelFormat *out)
{
    if (in->dwFlags & DDPF_PALETTEINDEXED8) {
        *out = format_of_depth(8);
        return true;
    }
    if (!(in->dwFlags & DDPF_RGB) || (in->dwFlags & (DDPF_FOURCC | DDPF_ZBUFFER))) return false;
    if (in->dwRGBBitCount != 16 && in->dwRGBBitCount != 24 && in->dwRGBBitCount != 32) return false;
    if (!in->dwRBitMask || !in->dwGBitMask || !in->dwBBitMask) return false;
    *out = {in->dwRGBBitCount, in->dwRBitMask, in->dwGBitMask, in->dwBBitMask};
    return true;
}

void describe_format(const PixelFormat &format, DDPIXELFORMAT *out)
{
    memset(out, 0, sizeof *out);
    out->dwSize = sizeof *out;
    out->dwFlags = DDPF_RGB | (format.bits == 8 ? DDPF_PALETTEINDEXED8 : 0);
    out->dwRGBBitCount = format.bits;
    out->dwRBitMask = format.red;
    out->dwGBitMask = format.green;
    out->dwBBitMask = format.blue;
}

struct Pixel24 {
    BYTE low, middle, high;
    Pixel24() = default;
    explicit Pixel24(DWORD value) : low((BYTE)value), middle((BYTE)(value >> 8)), high((BYTE)(value >> 16)) {}
    operator DWORD() const { return (DWORD)high << 16 | (DWORD)middle << 8 | low; }
};

template <class Pixel> static Pixel *row_of(const Image &image, LONG y)
{
    return (Pixel *)(void *)(image.pixels + (ptrdiff_t)y * image.pitch);
}

template <class Pixel> static void fill(const Image &to, DWORD color)
{
    for (LONG y = 0; y < to.height; ++y) {
        Pixel *row = row_of<Pixel>(to, y);
        for (LONG x = 0; x < to.width; ++x) row[x] = Pixel(color);
    }
}

void fill_image(const Image &to, DWORD color)
{
    switch (to.bits) {
    case 8: fill<BYTE>(to, color); break;
    case 16: fill<WORD>(to, color); break;
    case 24: fill<Pixel24>(to, color); break;
    default: fill<DWORD>(to, color); break;
    }
}

static bool in_range(DWORD color, const DDCOLORKEY *key)
{
    return color >= key->dwColorSpaceLowValue && color <= key->dwColorSpaceHighValue;
}

template <class Pixel>
static void copy(const Image &to, const Image &from, const ColorKeys &keys, bool mirror_x, bool mirror_y)
{
    std::vector<LONG> column((size_t)to.width);
    for (LONG x = 0; x < to.width; ++x) {
        LONG at = (LONG)((int64_t)x * from.width / to.width);
        column[(size_t)x] = mirror_x ? from.width - 1 - at : at;
    }
    for (LONG y = 0; y < to.height; ++y) {
        LONG at = (LONG)((int64_t)y * from.height / to.height);
        const Pixel *in = row_of<Pixel>(from, mirror_y ? from.height - 1 - at : at);
        Pixel *out = row_of<Pixel>(to, y);
        for (LONG x = 0; x < to.width; ++x) {
            Pixel pixel = in[column[(size_t)x]];
            if (keys.source && in_range(pixel, keys.source)) continue;
            if (keys.destination && !in_range(out[x], keys.destination)) continue;
            out[x] = pixel;
        }
    }
}

void copy_image(const Image &to, const Image &from, const ColorKeys &keys, bool mirror_x, bool mirror_y)
{
    if (to.width <= 0 || to.height <= 0 || from.width <= 0 || from.height <= 0) return;
    size_t bytes = (size_t)from.width * from.bits / 8;
    /* The two may share pixels, when a surface is copied onto itself. */
    bool apart = to.pixels >= from.pixels + (ptrdiff_t)from.pitch * from.height ||
                 from.pixels >= to.pixels + (ptrdiff_t)to.pitch * to.height;
    std::vector<BYTE> saved;
    Image source = from;
    if (!apart) {
        saved.resize(bytes * (size_t)from.height);
        for (LONG y = 0; y < from.height; ++y) memcpy(&saved[bytes * (size_t)y], row_of<BYTE>(from, y), bytes);
        source.pixels = saved.data();
        source.pitch = (LONG)bytes;
    }
    bool plain = !keys.source && !keys.destination && !mirror_x && !mirror_y;
    if (plain && to.width == from.width && to.height == from.height) {
        for (LONG y = 0; y < to.height; ++y) memcpy(row_of<BYTE>(to, y), row_of<BYTE>(source, y), bytes);
        return;
    }
    switch (to.bits) {
    case 8: copy<BYTE>(to, source, keys, mirror_x, mirror_y); break;
    case 16: copy<WORD>(to, source, keys, mirror_x, mirror_y); break;
    case 24: copy<Pixel24>(to, source, keys, mirror_x, mirror_y); break;
    default: copy<DWORD>(to, source, keys, mirror_x, mirror_y); break;
    }
}

/* One colour channel between its place in a pixel and eight bits. */
struct Channel {
    DWORD mask;
    int shift, top;
    explicit Channel(DWORD mask_) : mask(mask_), shift(mask_ ? __builtin_ctz(mask_) : 0), top((int)(mask_ >> shift)) {}
    DWORD wide(DWORD pixel) const { return top ? ((pixel & mask) >> shift) * 255u / (DWORD)top : 0; }
    DWORD packed(DWORD value) const { return ((value * (DWORD)top + 127) / 255 << shift) & mask; }
};

template <class Pixel> static void widen(const Image &from, const PixelFormat &format, uint32_t *to, LONG stride)
{
    Channel red(format.red), green(format.green), blue(format.blue);
    for (LONG y = 0; y < from.height; ++y) {
        const Pixel *in = row_of<Pixel>(from, y);
        for (LONG x = 0; x < from.width; ++x)
            to[y * stride + x] = red.wide(in[x]) << 16 | green.wide(in[x]) << 8 | blue.wide(in[x]);
    }
}

static uint32_t rgb_of(const PALETTEENTRY &color)
{
    return (uint32_t)color.peRed << 16 | (uint32_t)color.peGreen << 8 | color.peBlue;
}

void image_to_rgb(const Image &from, const PixelFormat &format, const PALETTEENTRY *palette, uint32_t *to, LONG stride)
{
    if (format.bits == 8) {
        uint32_t colors[256] = {0};
        for (int i = 0; palette && i < 256; ++i) colors[i] = rgb_of(palette[i]);
        for (LONG y = 0; y < from.height; ++y) {
            const BYTE *in = row_of<BYTE>(from, y);
            for (LONG x = 0; x < from.width; ++x) to[y * stride + x] = colors[in[x]];
        }
    } else if (format.bits == 16) {
        widen<WORD>(from, format, to, stride);
    } else if (format.bits == 24) {
        widen<Pixel24>(from, format, to, stride);
    } else {
        widen<DWORD>(from, format, to, stride);
    }
}

static BYTE nearest(const PALETTEENTRY *palette, uint32_t color)
{
    int best = 0, distance = INT_MAX;
    for (int i = 0; i < 256 && distance; ++i) {
        int red = palette[i].peRed - (int)(color >> 16 & 255), green = palette[i].peGreen - (int)(color >> 8 & 255),
            blue = palette[i].peBlue - (int)(color & 255);
        int away = red * red + green * green + blue * blue;
        if (away < distance) best = i, distance = away;
    }
    return (BYTE)best;
}

void image_from_rgb(const Image &to, const PixelFormat &format, const PALETTEENTRY *palette, const uint32_t *from,
                    const uint32_t *before, LONG stride)
{
    Channel red(format.red), green(format.green), blue(format.blue);
    uint32_t last = 0;
    BYTE last_index = 0;
    bool known = false;
    for (LONG y = 0; y < to.height; ++y) {
        for (LONG x = 0; x < to.width; ++x) {
            uint32_t color = from[y * stride + x] & 0xffffff;
            /* Pixels nobody drew on keep their exact value. */
            if (color == (before[y * stride + x] & 0xffffff)) continue;
            if (format.bits == 8) {
                if (!palette) continue;
                if (!known || color != last) last = color, last_index = nearest(palette, color), known = true;
                row_of<BYTE>(to, y)[x] = last_index;
                continue;
            }
            DWORD pixel = red.packed(color >> 16 & 255) | green.packed(color >> 8 & 255) | blue.packed(color & 255);
            if (format.bits == 16) row_of<WORD>(to, y)[x] = (WORD)pixel;
            else if (format.bits == 24) row_of<Pixel24>(to, y)[x] = Pixel24(pixel);
            else row_of<DWORD>(to, y)[x] = pixel;
        }
    }
}
