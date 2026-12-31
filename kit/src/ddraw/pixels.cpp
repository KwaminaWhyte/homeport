#include "pixels.h"

#include <vector>

PixelFormat format_of_depth(DWORD bits)
{
    if (bits == 8) return {8, 0, 0, 0, 0, DDPF_RGB | DDPF_PALETTEINDEXED8, 0};
    if (bits == 16) return {16, 0xf800, 0x07e0, 0x001f, 0, DDPF_RGB, 0};
    return {bits, 0xff0000, 0x00ff00, 0x0000ff, 0, DDPF_RGB, 0};
}

/* 24 bits of depth take 32 bits of memory, as on the graphics cards of the time. */
PixelFormat z_format_of_depth(DWORD bits)
{
    if (bits == 16) return {16, 0, 0xffff, 0, 0, DDPF_ZBUFFER, 0};
    return {32, 0, bits == 24 ? 0x00ffffffu : 0xffffffffu, 0, 0, DDPF_ZBUFFER, 0};
}

static bool z_format_from(const DDPIXELFORMAT *in, PixelFormat *out)
{
    DWORD bits = in->dwZBufferBitDepth;
    if (bits != 16 && bits != 24 && bits != 32) return false;
    *out = z_format_of_depth(bits);
    if (in->dwZBitMask) out->green = in->dwZBitMask;
    if (!(in->dwFlags & DDPF_STENCILBUFFER)) return true;
    if (!in->dwStencilBitMask || in->dwStencilBitMask & out->green) return false;
    out->flags |= DDPF_STENCILBUFFER;
    out->red = in->dwStencilBitDepth, out->blue = in->dwStencilBitMask;
    return true;
}

bool format_from(const DDPIXELFORMAT *in, PixelFormat *out)
{
    const DWORD flags = in->dwFlags, bits = in->dwRGBBitCount, alpha = flags & DDPF_ALPHAPIXELS ? in->dwRGBAlphaBitMask : 0;
    if (flags & DDPF_PALETTEINDEXED8) {
        *out = format_of_depth(8);
        return true;
    }
    if (flags & DDPF_PALETTEINDEXED4) {
        *out = {4, 0, 0, 0, 0, DDPF_RGB | DDPF_PALETTEINDEXED4, 0};
        return true;
    }
    if (flags & DDPF_FOURCC) {
        if (const DWORD shared = yuv_bits(in->dwFourCC)) {
            *out = {shared, 0, 0, 0, 0, DDPF_FOURCC, in->dwFourCC};
            return true;
        }
        if (in->dwFourCC < FOURCC_DXT1 || in->dwFourCC > FOURCC_DXT5 || (in->dwFourCC ^ FOURCC_DXT1) & 0xffffff) return false;
        *out = {0, 0, 0, 0, 0, DDPF_FOURCC, in->dwFourCC};
        return true;
    }
    if (flags & DDPF_RGB) {
        if (bits != 8 && bits != 16 && bits != 24 && bits != 32) return false;
        if (!in->dwRBitMask || !in->dwGBitMask || !in->dwBBitMask) return false;
        *out = {bits, in->dwRBitMask, in->dwGBitMask, in->dwBBitMask, alpha, DDPF_RGB, 0};
        return true;
    }
    if (flags & DDPF_ZBUFFER) return z_format_from(in, out);
    if (flags & DDPF_LUMINANCE) {
        if ((bits != 8 && bits != 16) || !in->dwLuminanceBitMask) return false;
        *out = {bits, in->dwLuminanceBitMask, 0, 0, alpha, DDPF_LUMINANCE, 0};
        return true;
    }
    if (flags & DDPF_BUMPDUDV) {
        if ((bits != 16 && bits != 24 && bits != 32) || !in->dwBumpDuBitMask || !in->dwBumpDvBitMask) return false;
        DWORD bright = flags & DDPF_BUMPLUMINANCE ? in->dwBumpLuminanceBitMask : 0;
        *out = {bits, in->dwBumpDuBitMask, in->dwBumpDvBitMask, bright, alpha, DDPF_BUMPDUDV | (bright ? (DWORD)DDPF_BUMPLUMINANCE : 0), 0};
        return true;
    }
    if (flags & DDPF_ALPHA && bits == 8) {
        *out = {8, 0, 0, 0, 0, DDPF_ALPHA, 0};
        return true;
    }
    return false;
}

void describe_format(const PixelFormat &format, DDPIXELFORMAT *out)
{
    memset(out, 0, sizeof *out);
    out->dwSize = sizeof *out;
    out->dwFlags = format.flags | (format.alpha ? DDPF_ALPHAPIXELS : 0);
    out->dwFourCC = format.fourcc;
    out->dwRGBBitCount = format.bits;
    out->dwRBitMask = format.red;
    out->dwGBitMask = format.green;
    out->dwBBitMask = format.blue;
    out->dwRGBAlphaBitMask = format.alpha;
}

Block block_of(const PixelFormat &format)
{
    if (is_planar(format.fourcc)) return {1, 1, 1}; /* of the brightness, which comes first */
    if (yuv_bits(format.fourcc)) return {2, 1, 4};
    if (format.fourcc) return {4, 4, format.fourcc == FOURCC_DXT1 ? 8 : 16};
    if (format.bits == 4) return {2, 1, 1};
    return {1, 1, (LONG)(format.bits / 8)};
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

template <class Pixel> static void fill_bits(const Image &to, DWORD value, DWORD mask)
{
    for (LONG y = 0; y < to.height; ++y) {
        Pixel *row = row_of<Pixel>(to, y);
        for (LONG x = 0; x < to.width; ++x) row[x] = Pixel((row[x] & ~mask) | (value & mask));
    }
}

void fill_image_bits(const Image &to, DWORD value, DWORD mask)
{
    if (to.bits == 16) fill_bits<WORD>(to, value, mask);
    else fill_bits<DWORD>(to, value, mask);
}

struct Range {
    Range(const DDCOLORKEY *key, DWORD compared)
        : mask(compared), low(key ? key->dwColorSpaceLowValue & mask : 0), high(key ? key->dwColorSpaceHighValue & mask : 0) {}
    bool has(DWORD color) const { return (color & mask) >= low && (color & mask) <= high; }
    const DWORD mask, low, high;
};

template <class Pixel>
static void copy(const Image &to, const Image &from, const ColorKeys &keys, bool mirror_x, bool mirror_y)
{
    const Range source(keys.source, keys.compared), destination(keys.destination, keys.compared);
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
            if (keys.source && source.has(pixel)) continue;
            if (keys.destination && !destination.has(out[x])) continue;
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
    if (format.flags & DDPF_PALETTEINDEXED8) {
        uint32_t colors[256] = {0};
        for (int i = 0; palette && i < 256; ++i) colors[i] = rgb_of(palette[i]);
        for (LONG y = 0; y < from.height; ++y) {
            const BYTE *in = row_of<BYTE>(from, y);
            for (LONG x = 0; x < from.width; ++x) to[y * stride + x] = colors[in[x]];
        }
    } else if (format.bits == 8) {
        widen<BYTE>(from, format, to, stride);
    } else if (format.bits == 16) {
        widen<WORD>(from, format, to, stride);
    } else if (format.bits == 24) {
        widen<Pixel24>(from, format, to, stride);
    } else {
        widen<DWORD>(from, format, to, stride);
    }
}

void image_to_argb(const Image &from, const PixelFormat &format, uint32_t *to)
{
    image_to_rgb(from, format, NULL, to, from.width);
    std::vector<uint32_t> alpha(format.alpha ? (size_t)from.width * (size_t)from.height : 0);
    const PixelFormat only = {format.bits, 0, 0, format.alpha, 0, DDPF_RGB, 0};
    if (format.alpha) image_to_rgb(from, only, NULL, alpha.data(), from.width);
    for (size_t i = 0; i < (size_t)from.width * (size_t)from.height; ++i) to[i] |= format.alpha ? alpha[i] << 24 : 0xff000000u;
}

static inline void put(const Image &to, LONG x, LONG y, DWORD pixel)
{
    if (to.bits == 16) row_of<WORD>(to, y)[x] = (WORD)pixel;
    else if (to.bits == 24) row_of<Pixel24>(to, y)[x] = Pixel24(pixel);
    else if (to.bits == 8) row_of<BYTE>(to, y)[x] = (BYTE)pixel;
    else row_of<DWORD>(to, y)[x] = pixel;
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
            if (format.flags & DDPF_PALETTEINDEXED8) {
                if (!palette) continue;
                if (!known || color != last) last = color, last_index = nearest(palette, color), known = true;
                row_of<BYTE>(to, y)[x] = last_index;
                continue;
            }
            DWORD pixel = red.packed(color >> 16 & 255) | green.packed(color >> 8 & 255) | blue.packed(color & 255);
            put(to, x, y, pixel);
        }
    }
}

void image_from_argb(const Image &to, const PixelFormat &format, const uint32_t *from, LONG stride)
{
    Channel red(format.red), green(format.green), blue(format.blue), alpha(format.alpha);
    for (LONG y = 0; y < to.height; ++y) {
        for (LONG x = 0; x < to.width; ++x) {
            uint32_t color = from[y * stride + x];
            put(to, x, y, red.packed(color >> 16 & 255) | green.packed(color >> 8 & 255) | blue.packed(color & 255) | alpha.packed(color >> 24));
        }
    }
}
