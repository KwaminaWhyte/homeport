/* Image files for the D3DX functions: .bmp, .dib, .tga, .png, .jpg and two-dimensional .dds.
 * Not read: run-length .bmp, .hdr, .pfm, .ppm, and .dds with cubes, volumes or a DX10 header. */
#include "d3dx_pictures.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cstring>

#if defined(__APPLE__)
/* The Win32 headers define interface as struct, which IOKit's C++ headers do not expect. */
#pragma push_macro("interface")
#undef interface
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#pragma pop_macro("interface")
#endif

namespace d3dx {

namespace {

enum { LARGEST = 16384 };

struct Bytes {
    const BYTE *data;
    size_t size;
    bool has(size_t offset, size_t count) const { return offset <= size && count <= size - offset; }
    UINT u8(size_t at) const { return has(at, 1) ? data[at] : 0; }
    UINT u16(size_t at) const { return u8(at) | u8(at + 1) << 8; }
    UINT u32(size_t at) const { return u16(at) | u16(at + 2) << 16; }
};

bool describe(File &file, D3DXIMAGE_FILEFORMAT kind, UINT width, UINT height, UINT levels, D3DFORMAT format)
{
    if (!width || !height || width > LARGEST || height > LARGEST) return false;
    file.info = {width, height, 1, levels, format, D3DRTYPE_TEXTURE, kind};
    return true;
}

/* Room for the only level, in the file's own format unless told otherwise. */
BYTE *one_level(File &file, D3DFORMAT format)
{
    size_t pitch = row_size(format, file.info.Width);
    file.storage.resize(pitch * file.info.Height);
    file.levels.push_back({format, file.info.Width, file.info.Height, pitch, file.storage.data(), file.palette});
    return file.storage.data();
}

UINT scaled(UINT value, UINT mask)
{
    if (!mask) return 255;
    int shift = __builtin_ctz(mask);
    return UINT(uint64_t((value & mask) >> shift) * 255 / (mask >> shift));
}

/* A bitmap from its BITMAPINFOHEADER or BITMAPCOREHEADER on; pixels is 0 when they follow the header. */
bool read_dib(Bytes in, size_t pixels, File &file, bool contents, D3DXIMAGE_FILEFORMAT kind)
{
    UINT header = in.u32(0);
    bool core = header == 12;
    if (!core && (header < 40 || header > 256)) return false;
    if (!in.has(0, header)) return false;
    int width = core ? int(in.u16(4)) : int(in.u32(4)), height = core ? int(in.u16(6)) : int(in.u32(8));
    UINT depth = core ? in.u16(10) : in.u16(14), compression = core ? 0 : in.u32(16), used = core ? 0 : in.u32(32);
    bool bottom_up = height > 0;
    if (width <= 0 || width > LARGEST || height == 0 || height > LARGEST || height < -LARGEST) return false;
    if (compression != BI_RGB && !(compression == BI_BITFIELDS && (depth == 16 || depth == 32))) return false;

    UINT red = depth == 16 ? 0x7c00 : 0xff0000, green = depth == 16 ? 0x3e0 : 0xff00, blue = depth == 16 ? 0x1f : 0xff, alpha = 0;
    size_t table = header;
    if (compression == BI_BITFIELDS) {
        red = in.u32(40), green = in.u32(44), blue = in.u32(48), alpha = header >= 56 ? in.u32(52) : 0;
        if (header == 40) table += 12;
    }
    D3DFORMAT format;
    if (depth == 1 || depth == 4 || depth == 8) format = D3DFMT_P8;
    else if (depth == 24) format = D3DFMT_R8G8B8;
    else if (depth == 16 && red == 0xf800 && green == 0x7e0 && blue == 0x1f) format = D3DFMT_R5G6B5;
    else if (depth == 16 && red == 0x7c00 && green == 0x3e0 && blue == 0x1f) format = alpha == 0x8000 ? D3DFMT_A1R5G5B5 : D3DFMT_X1R5G5B5;
    else if (depth == 16 || depth == 32) format = alpha ? D3DFMT_A8R8G8B8 : D3DFMT_X8R8G8B8;
    else return false;

    UINT entries = depth <= 8 ? (used ? std::min(used, 1u << depth) : 1u << depth) : 0, entry = core ? 3 : 4;
    if (!describe(file, kind, UINT(width), UINT(abs(height)), 1, format) || !in.has(table, size_t(entries) * entry)) return false;
    if (!pixels) pixels = table + size_t(depth <= 8 ? entries : used) * entry;
    size_t pitch = (size_t(width) * depth + 31) / 32 * 4;
    if (!in.has(pixels, pitch * file.info.Height)) return false;
    if (!contents) return true;

    for (UINT i = 0; i < entries; ++i) {
        const BYTE *e = in.data + table + size_t(i) * entry;
        file.palette[i] = {e[2], e[1], e[0], 255};
    }
    bool as_is = depth == 8 || depth == 24 || format == D3DFMT_R5G6B5 || format == D3DFMT_X1R5G5B5 || format == D3DFMT_A1R5G5B5;
    BYTE *out = one_level(file, format);
    for (UINT y = 0; y < file.info.Height; ++y, out += file.levels[0].pitch) {
        size_t row = pixels + (bottom_up ? file.info.Height - 1 - y : y) * pitch;
        if (as_is) {
            std::memcpy(out, in.data + row, file.levels[0].pitch);
            continue;
        }
        for (UINT x = 0; x < UINT(width); ++x) {
            if (depth < 8) {
                UINT bit = x * depth;
                out[x] = BYTE(in.data[row + bit / 8] >> (8 - depth - bit % 8) & ((1u << depth) - 1));
                continue;
            }
            UINT value = depth == 16 ? in.u16(row + x * 2) : in.u32(row + x * 4);
            UINT argb = D3DCOLOR_ARGB(scaled(value, alpha), scaled(value, red), scaled(value, green), scaled(value, blue));
            std::memcpy(out + x * 4, &argb, 4);
        }
    }
    return true;
}

D3DFORMAT tga_format(UINT depth, UINT alpha_bits)
{
    switch (depth) {
    case 15: return D3DFMT_X1R5G5B5;
    case 16: return alpha_bits ? D3DFMT_A1R5G5B5 : D3DFMT_X1R5G5B5;
    case 24: return D3DFMT_R8G8B8;
    case 32: return D3DFMT_A8R8G8B8;
    default: return D3DFMT_UNKNOWN;
    }
}

/* .tga has no signature, so the header must make sense in every field. */
bool read_tga(Bytes in, File &file, bool contents)
{
    if (!in.has(0, 18)) return false;
    UINT mapped = in.u8(1), type = in.u8(2), first = in.u16(3), entries = in.u16(5), entry_bits = in.u8(7);
    UINT width = in.u16(12), height = in.u16(14), depth = in.u8(16), flags = in.u8(17), kind = type & 7;
    if (mapped > 1 || (type & ~11u) || kind < 1 || kind > 3 || (flags & 0xc0)) return false;
    D3DFORMAT format, entry_format = tga_format(entry_bits, entry_bits == 16 ? 0 : flags & 15);
    if (kind == 1) format = mapped && depth == 8 && entry_format != D3DFMT_UNKNOWN ? D3DFMT_P8 : D3DFMT_UNKNOWN;
    else if (kind == 3) format = depth == 8 ? D3DFMT_L8 : depth == 16 ? D3DFMT_A8L8 : D3DFMT_UNKNOWN;
    else format = tga_format(depth, flags & 15);
    if (format == D3DFMT_UNKNOWN || !describe(file, D3DXIFF_TGA, width, height, 1, format)) return false;

    size_t at = 18 + in.u8(0), entry_size = (entry_bits + 7) / 8, size = format_size(format);
    size_t pixels = at + (mapped ? entries * entry_size : 0);
    if (!in.has(at, pixels - at) || (!(type & 8) && !in.has(pixels, size * width * height))) return false;
    if (!contents) return true;

    if (kind == 1) {
        UINT count = first < 256 ? std::min(entries, 256 - first) : 0;
        Picture colours = decode({entry_format, count, 1, 0, in.data + at, nullptr});
        for (UINT i = 0; i < count; ++i) {
            const Pixel &p = colours.pixels[i];
            file.palette[first + i] = {BYTE(p.r * 255 + 0.5f), BYTE(p.g * 255 + 0.5f), BYTE(p.b * 255 + 0.5f), BYTE(p.a * 255 + 0.5f)};
        }
        file.palette_has_alpha = entry_bits == 32;
    }
    BYTE *out = one_level(file, format);
    size_t count = size_t(width) * height, repeat = 0, raw = 0;
    at = pixels;
    for (size_t i = 0; i < count; ++i) {
        if ((type & 8) && !repeat && !raw) {
            if (!in.has(at, 1)) return false;
            UINT packet = in.data[at++];
            (packet & 0x80 ? repeat : raw) = (packet & 0x7f) + 1;
        }
        if (!in.has(at, size)) return false;
        size_t x = i % width, y = i / width;
        if (flags & 0x10) x = width - 1 - x;
        if (!(flags & 0x20)) y = height - 1 - y;
        std::memcpy(out + (y * width + x) * size, in.data + at, size);
        if (repeat) --repeat;
        else if (raw) --raw;
        if (!repeat) at += size;
    }
    return true;
}

bool read_png(Bytes in, File &file, bool contents)
{
    auto big = [&](size_t at) { return in.u8(at) << 24 | in.u8(at + 1) << 16 | in.u8(at + 2) << 8 | in.u8(at + 3); };
    if (!in.has(0, 33) || big(12) != 0x49484452) return false; /* IHDR */
    bool see_through = false;
    for (size_t at = 8; in.has(at, 12) && big(at + 4) != 0x49444154; at += size_t(big(at)) + 12) /* up to IDAT */
        see_through |= big(at + 4) == 0x74524e53; /* tRNS */
    D3DFORMAT format;
    switch (in.u8(25)) {
    case 0: format = see_through ? D3DFMT_A8L8 : D3DFMT_L8; break;
    case 2: format = see_through ? D3DFMT_A8R8G8B8 : D3DFMT_X8R8G8B8; break;
    case 3: format = D3DFMT_P8; break;
    case 4: format = D3DFMT_A8L8; break;
    case 6: format = D3DFMT_A8R8G8B8; break;
    default: return false;
    }
    if (!describe(file, D3DXIFF_PNG, big(16), big(20), 1, format)) return false;
    if (!contents) return true;

    file.palette_has_alpha = see_through;
    SDL_IOStream *stream = SDL_IOFromConstMem(in.data, in.size);
    SDL_Surface *surface = stream ? SDL_LoadPNG_IO(stream, true) : nullptr;
    SDL_Palette *palette = surface && surface->format == SDL_PIXELFORMAT_INDEX8 ? SDL_GetSurfacePalette(surface) : nullptr;
    if (format == D3DFMT_P8 && palette) {
        for (int i = 0; i < std::min(palette->ncolors, 256); ++i)
            file.palette[i] = {palette->colors[i].r, palette->colors[i].g, palette->colors[i].b, palette->colors[i].a};
    } else if (surface) {
        SDL_Surface *plain = SDL_ConvertSurface(surface, SDL_PIXELFORMAT_ARGB8888);
        SDL_DestroySurface(surface);
        surface = plain;
    }
    if (!surface || UINT(surface->w) != file.info.Width || UINT(surface->h) != file.info.Height) {
        SDL_DestroySurface(surface);
        return false;
    }
    if (format == D3DFMT_P8 && !palette) format = see_through ? D3DFMT_A8R8G8B8 : D3DFMT_X8R8G8B8;
    BYTE *out = one_level(file, format);
    Memory pixels = {D3DFMT_A8R8G8B8, file.info.Width, file.info.Height, size_t(surface->pitch), static_cast<BYTE *>(surface->pixels), nullptr};
    if (format == D3DFMT_L8 || format == D3DFMT_A8L8) {
        encode(decode(pixels), format, out, file.levels[0].pitch);
    } else {
        for (UINT y = 0; y < file.info.Height; ++y)
            std::memcpy(out + y * file.levels[0].pitch, pixels.bits + y * pixels.pitch, file.levels[0].pitch);
    }
    SDL_DestroySurface(surface);
    return true;
}

#if defined(__APPLE__)
/* JPEG through ImageIO, into an opaque A8R8G8B8 level. */
bool read_jpeg(Bytes in, File &file, bool contents)
{
    if (!in.has(0, 3) || in.data[0] != 0xff || in.data[1] != 0xd8 || in.data[2] != 0xff) return false;
    CFDataRef data = CFDataCreateWithBytesNoCopy(kCFAllocatorDefault, in.data, CFIndex(in.size), kCFAllocatorNull);
    CGImageSourceRef source = data ? CGImageSourceCreateWithData(data, nullptr) : nullptr;
    if (data) CFRelease(data);
    if (!source) return false;

    if (!contents) {
        UINT width = 0, height = 0;
        CFDictionaryRef props = CGImageSourceCopyPropertiesAtIndex(source, 0, nullptr);
        CFNumberRef w = props ? (CFNumberRef)CFDictionaryGetValue(props, kCGImagePropertyPixelWidth) : nullptr;
        CFNumberRef h = props ? (CFNumberRef)CFDictionaryGetValue(props, kCGImagePropertyPixelHeight) : nullptr;
        int iw = 0, ih = 0;
        if (w && h && CFNumberGetValue(w, kCFNumberIntType, &iw) && CFNumberGetValue(h, kCFNumberIntType, &ih) && iw > 0 && ih > 0)
            width = UINT(iw), height = UINT(ih);
        if (props) CFRelease(props);
        CFRelease(source);
        return describe(file, D3DXIFF_JPG, width, height, 1, D3DFMT_A8R8G8B8);
    }

    CGImageRef image = CGImageSourceCreateImageAtIndex(source, 0, nullptr);
    CFRelease(source);
    if (!image) return false;
    UINT width = UINT(CGImageGetWidth(image)), height = UINT(CGImageGetHeight(image));
    if (!describe(file, D3DXIFF_JPG, width, height, 1, D3DFMT_A8R8G8B8)) {
        CGImageRelease(image);
        return false;
    }
    BYTE *out = one_level(file, D3DFMT_A8R8G8B8);
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    if (!space) space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = space ? CGBitmapContextCreate(out, width, height, 8, file.levels[0].pitch, space,
        kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little) : nullptr;
    if (space) CGColorSpaceRelease(space);
    if (!context) {
        CGImageRelease(image);
        return false;
    }
    CGContextSetBlendMode(context, kCGBlendModeCopy);
    CGContextSetInterpolationQuality(context, kCGInterpolationNone);
    CGContextDrawImage(context, CGRectMake(0, 0, width, height), image);
    CGContextRelease(context);
    CGImageRelease(image);
    return true;
}
#else
bool read_jpeg(Bytes, File &, bool) { return false; }
#endif

D3DFORMAT dds_format(Bytes in)
{
    UINT flags = in.u32(80), code = in.u32(84), bits = in.u32(88), red = in.u32(92), green = in.u32(96), blue = in.u32(100);
    UINT alpha = flags & 3 ? in.u32(104) : 0;
    if (flags & 4) {
        D3DFORMAT format = D3DFORMAT(code); /* the fourCC, or the D3DFORMAT number itself */
        return is_compressed(format) || format == D3DFMT_A16B16G16R16 ? format : D3DFMT_UNKNOWN;
    }
    if (flags & 0x20) return bits == 8 ? D3DFMT_P8 : D3DFMT_UNKNOWN;
    if (flags & 0x20000) return bits == 8 ? (alpha ? D3DFMT_A4L4 : D3DFMT_L8) : bits == 16 ? (alpha ? D3DFMT_A8L8 : D3DFMT_L16) : D3DFMT_UNKNOWN;
    if (flags & 2) return bits == 8 ? D3DFMT_A8 : D3DFMT_UNKNOWN;
    static const struct { D3DFORMAT format; UINT bits, red, green, blue, alpha; } masks[] = {
        {D3DFMT_R8G8B8, 24, 0xff0000, 0xff00, 0xff, 0}, {D3DFMT_A8R8G8B8, 32, 0xff0000, 0xff00, 0xff, 0xff000000},
        {D3DFMT_X8R8G8B8, 32, 0xff0000, 0xff00, 0xff, 0}, {D3DFMT_A8B8G8R8, 32, 0xff, 0xff00, 0xff0000, 0xff000000},
        {D3DFMT_X8B8G8R8, 32, 0xff, 0xff00, 0xff0000, 0}, {D3DFMT_R5G6B5, 16, 0xf800, 0x7e0, 0x1f, 0},
        {D3DFMT_A1R5G5B5, 16, 0x7c00, 0x3e0, 0x1f, 0x8000}, {D3DFMT_X1R5G5B5, 16, 0x7c00, 0x3e0, 0x1f, 0},
        {D3DFMT_A4R4G4B4, 16, 0xf00, 0xf0, 0xf, 0xf000}, {D3DFMT_X4R4G4B4, 16, 0xf00, 0xf0, 0xf, 0},
        {D3DFMT_R3G3B2, 8, 0xe0, 0x1c, 0x3, 0}, {D3DFMT_A8R3G3B2, 16, 0xe0, 0x1c, 0x3, 0xff00},
        /* D3DX is known to write and expect these two with red and blue changed round. */
        {D3DFMT_A2B10G10R10, 32, 0x3ff00000, 0xffc00, 0x3ff, 0xc0000000}, {D3DFMT_A2R10G10B10, 32, 0x3ff, 0xffc00, 0x3ff00000, 0xc0000000}};
    for (const auto &m : masks)
        if (m.bits == bits && m.red == red && m.green == green && m.blue == blue && m.alpha == alpha) return m.format;
    return D3DFMT_UNKNOWN;
}

bool read_dds(Bytes in, File &file, bool contents)
{
    if (!in.has(0, 128) || in.u32(4) != 124 || (in.u32(112) & 0x200200)) return false; /* cube or volume */
    D3DFORMAT format = dds_format(in);
    UINT width = in.u32(16), height = in.u32(12), levels = std::max((in.u32(8) & 0x20000) ? in.u32(28) : 1u, 1u);
    if (format == D3DFMT_UNKNOWN || levels > 15 || !describe(file, D3DXIFF_DDS, width, height, levels, format)) return false;
    size_t at = 128;
    if (format == D3DFMT_P8) {
        if (!in.has(at, 1024)) return false;
        std::memcpy(file.palette, in.data + at, 1024);
        file.palette_has_alpha = true;
        at += 1024;
    }
    size_t start = at;
    for (UINT i = 0; i < levels; ++i) {
        UINT w = std::max(width >> i, 1u), h = std::max(height >> i, 1u);
        size_t pitch = row_size(format, w), size = pitch * row_count(format, h);
        if (!in.has(at, size)) return false;
        file.levels.push_back({format, w, h, pitch, in.data + at, file.palette});
        at += size;
    }
    if (contents) file.storage.assign(in.data + start, in.data + at);
    for (Memory &level : file.levels) level.bits = contents ? file.storage.data() + (level.bits - in.data - start) : nullptr;
    return true;
}

}

bool read_file(const void *data, size_t size, File &file, bool contents)
{
    Bytes in = {static_cast<const BYTE *>(data), size};
    if (size < 16) return false;
    if (in.u16(0) == 0x4d42) return read_dib({in.data + 14, size - 14}, in.u32(10) > 14 ? in.u32(10) - 14 : 0, file, contents, D3DXIFF_BMP);
    if (!std::memcmp(data, "\x89PNG\r\n\x1a\n", 8)) return read_png(in, file, contents);
    if (in.u8(0) == 0xff && in.u8(1) == 0xd8 && in.u8(2) == 0xff) return read_jpeg(in, file, contents);
    if (!std::memcmp(data, "DDS ", 4)) return read_dds(in, file, contents);
    return read_dib(in, 0, file, contents, D3DXIFF_DIB) || (file = File(), read_tga(in, file, contents));
}

}
