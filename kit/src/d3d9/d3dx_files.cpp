/* Image files for the D3DX functions: .bmp (including RLE), .dib, .tga, .png, .jpg, .ppm, .pfm, .hdr
 * and .dds (2D, cube, volume and DX10 headers). */
#include "d3dx_pictures.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>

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

bool describe(File &file, D3DXIMAGE_FILEFORMAT kind, UINT width, UINT height, UINT levels, D3DFORMAT format,
              UINT depth = 1, D3DRESOURCETYPE type = D3DRTYPE_TEXTURE)
{
    if (!width || !height || !depth || width > LARGEST || height > LARGEST || depth > LARGEST) return false;
    file.info = {width, height, depth, levels, format, type, kind};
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

bool is_space(BYTE c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f'; }

bool next_token(Bytes in, size_t &at, std::string &out)
{
    out.clear();
    for (;;) {
        while (at < in.size && is_space(in.data[at])) ++at;
        if (at < in.size && in.data[at] == '#') {
            while (at < in.size && in.data[at] != '\n') ++at;
            continue;
        }
        break;
    }
    if (at >= in.size) return false;
    while (at < in.size && !is_space(in.data[at])) out += char(in.data[at++]);
    return !out.empty();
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
    bool rle = compression == 1 || compression == 2;
    if (rle) {
        if (!bottom_up || (compression == 1 && depth != 8) || (compression == 2 && depth != 4)) return false;
    } else if (compression != BI_RGB && !(compression == BI_BITFIELDS && (depth == 16 || depth == 32))) {
        return false;
    }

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
    if (rle) {
        if (!in.has(pixels, 1)) return false;
        if (!contents) return true;
        for (UINT i = 0; i < entries; ++i) {
            const BYTE *e = in.data + table + size_t(i) * entry;
            file.palette[i] = {e[2], e[1], e[0], 255};
        }
        BYTE *out = one_level(file, D3DFMT_P8);
        UINT x = 0;
        int y = int(file.info.Height) - 1;
        size_t at = pixels;
        bool finished = false;
        while (at < in.size && y >= 0 && !finished) {
            UINT count = in.data[at++];
            if (!in.has(at, 1)) return false;
            UINT value = in.data[at++];
            if (count > 0) {
                for (UINT i = 0; i < count; ++i) {
                    BYTE index = depth == 8 ? BYTE(value) : BYTE((i % 2 == 0) ? value >> 4 : value & 0xf);
                    if (x < file.info.Width && y >= 0 && y < int(file.info.Height)) out[size_t(y) * pitch + x] = index;
                    ++x;
                }
            } else if (value == 0) {
                x = 0;
                --y;
            } else if (value == 1) {
                finished = true;
            } else if (value == 2) {
                if (!in.has(at, 2)) return false;
                x += in.data[at];
                y -= int(in.data[at + 1]);
                at += 2;
            } else {
                UINT n = value;
                size_t bytes = depth == 8 ? n : (n + 1) / 2, padded = (bytes + 1) & ~size_t(1);
                if (!in.has(at, padded)) return false;
                for (UINT i = 0; i < n; ++i) {
                    BYTE index = depth == 8 ? in.data[at + i]
                                            : BYTE((i % 2 == 0) ? in.data[at + i / 2] >> 4 : in.data[at + i / 2] & 0xf);
                    if (x < file.info.Width && y >= 0 && y < int(file.info.Height)) out[size_t(y) * pitch + x] = index;
                    ++x;
                }
                at += padded;
            }
        }
        if (!finished && y >= 0) return false;
        return true;
    }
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

/* Portable pixmap: binary P6 or ASCII P3, 8 or 16 bit samples, scaled to 8 bits. */
bool read_ppm(Bytes in, File &file, bool contents)
{
    if (in.size < 3 || in.data[0] != 'P' || (in.data[1] != '6' && in.data[1] != '3') || !is_space(in.data[2])) return false;
    bool binary = in.data[1] == '6';
    size_t at = 2;
    std::string tw, th, tm;
    if (!next_token(in, at, tw) || !next_token(in, at, th) || !next_token(in, at, tm)) return false;
    long width = std::strtol(tw.c_str(), nullptr, 10), height = std::strtol(th.c_str(), nullptr, 10);
    long maxval = std::strtol(tm.c_str(), nullptr, 10);
    if (width <= 0 || height <= 0 || width > LARGEST || height > LARGEST || maxval <= 0 || maxval > 65535) return false;
    if (!describe(file, D3DXIFF_PPM, UINT(width), UINT(height), 1, D3DFMT_R8G8B8)) return false;
    if (!contents) return true;
    size_t samples = size_t(width) * size_t(height) * 3, at_data = at;
    if (binary) {
        if (at_data < in.size && in.data[at_data] == '\r' && at_data + 1 < in.size && in.data[at_data + 1] == '\n') at_data += 2;
        else if (at_data < in.size && is_space(in.data[at_data])) ++at_data;
        else return false;
        size_t bytes = samples * (maxval > 255 ? 2 : 1);
        if (!in.has(at_data, bytes)) return false;
    }
    BYTE *out = one_level(file, D3DFMT_R8G8B8);
    auto to8 = [&](UINT value) { return BYTE(std::min<long>(255, (long(value) * 255 + maxval / 2) / maxval)); };
    if (binary) {
        size_t p = at_data;
        for (UINT y = 0; y < file.info.Height; ++y) {
            BYTE *row = out + y * file.levels[0].pitch;
            for (UINT x = 0; x < file.info.Width; ++x) {
                UINT rgb[3];
                for (int c = 0; c < 3; ++c) {
                    if (maxval > 255) {
                        rgb[c] = in.u8(p) << 8 | in.u8(p + 1);
                        p += 2;
                    } else {
                        rgb[c] = in.u8(p++);
                    }
                }
                row[x * 3 + 0] = to8(rgb[2]);
                row[x * 3 + 1] = to8(rgb[1]);
                row[x * 3 + 2] = to8(rgb[0]);
            }
        }
    } else {
        for (UINT y = 0; y < file.info.Height; ++y) {
            BYTE *row = out + y * file.levels[0].pitch;
            for (UINT x = 0; x < file.info.Width; ++x) {
                std::string t;
                UINT rgb[3];
                for (int c = 0; c < 3; ++c) {
                    if (!next_token(in, at, t)) return false;
                    rgb[c] = UINT(std::strtol(t.c_str(), nullptr, 10));
                }
                row[x * 3 + 0] = to8(rgb[2]);
                row[x * 3 + 1] = to8(rgb[1]);
                row[x * 3 + 2] = to8(rgb[0]);
            }
        }
    }
    return true;
}

/* Portable float map: PF (RGB) or Pf (grey), bottom row first, 32-bit floats. */
bool read_pfm(Bytes in, File &file, bool contents)
{
    if (in.size < 4 || in.data[0] != 'P' || (in.data[1] != 'F' && in.data[1] != 'f') || !is_space(in.data[2])) return false;
    bool colour = in.data[1] == 'F';
    size_t at = 2;
    std::string tw, th, ts;
    if (!next_token(in, at, tw) || !next_token(in, at, th) || !next_token(in, at, ts)) return false;
    long width = std::strtol(tw.c_str(), nullptr, 10), height = std::strtol(th.c_str(), nullptr, 10);
    double scale = std::strtod(ts.c_str(), nullptr);
    if (width <= 0 || height <= 0 || width > LARGEST || height > LARGEST || scale == 0) return false;
    while (at < in.size && in.data[at] != '\n') ++at;
    if (at < in.size) ++at;
    size_t samples = size_t(width) * size_t(height) * (colour ? 3 : 1);
    if (!in.has(at, samples * 4)) return false;
    if (!describe(file, D3DXIFF_PFM, UINT(width), UINT(height), 1, D3DFMT_A32B32G32R32F)) return false;
    if (!contents) return true;
    bool little = scale < 0;
    BYTE *out = one_level(file, D3DFMT_A32B32G32R32F);
    auto read_float = [&](size_t pos) {
        BYTE b[4] = {in.data[pos], in.data[pos + 1], in.data[pos + 2], in.data[pos + 3]};
        if (little != (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)) std::swap(b[0], b[3]), std::swap(b[1], b[2]);
        float v;
        std::memcpy(&v, b, 4);
        return v;
    };
    size_t pos = at;
    for (UINT row = 0; row < file.info.Height; ++row) {
        BYTE *dst = out + (file.info.Height - 1 - row) * file.levels[0].pitch; /* the last line stands first */
        for (UINT x = 0; x < file.info.Width; ++x) {
            float px[4] = {1, 1, 1, 1};
            if (colour) {
                px[0] = read_float(pos), px[1] = read_float(pos + 4), px[2] = read_float(pos + 8), pos += 12;
            } else {
                float v = read_float(pos);
                pos += 4;
                px[0] = px[1] = px[2] = v;
            }
            std::memcpy(dst + x * 16, px, 16);
        }
    }
    (void)samples;
    return true;
}

/* Radiance RGBE .hdr: flat or new-style run-length scanlines; decoded to 32-bit float RGBA. */
bool read_hdr(Bytes in, File &file, bool contents)
{
    if (in.size < 10 || in.data[0] != '#' || in.data[1] != '?') return false;
    size_t at = 0;
    bool have_blank = false;
    while (at < in.size) {
        size_t line_end = at;
        while (line_end < in.size && in.data[line_end] != '\n') ++line_end;
        bool blank = line_end == at || (line_end == at + 1 && in.data[at] == '\r');
        at = line_end < in.size ? line_end + 1 : in.size;
        if (blank) {
            have_blank = true;
            break;
        }
    }
    if (!have_blank) return false;
    std::string t;
    std::string o1, h1, o2, w1;
    if (!next_token(in, at, o1) || !next_token(in, at, h1) || !next_token(in, at, o2) || !next_token(in, at, w1)) return false;
    if (o1 != "-Y" || o2 != "+X") return false;
    long height = std::strtol(h1.c_str(), nullptr, 10), width = std::strtol(w1.c_str(), nullptr, 10);
    if (width <= 0 || height <= 0 || width > LARGEST || height > LARGEST) return false;
    while (at < in.size && in.data[at] != '\n') ++at;
    if (at < in.size) ++at;
    if (!describe(file, D3DXIFF_HDR, UINT(width), UINT(height), 1, D3DFMT_A32B32G32R32F)) return false;
    if (!contents) return true;

    BYTE *out = one_level(file, D3DFMT_A32B32G32R32F);
    std::vector<BYTE> scan(size_t(width) * 4);
    for (UINT y = 0; y < file.info.Height; ++y) {
        size_t start = at;
        if (!in.has(at, 4)) return false;
        UINT r = in.data[at], g = in.data[at + 1], b = in.data[at + 2], e = in.data[at + 3];
        if (r == 2 && g == 2 && b < 0x80 && width >= 8) { /* packed lines begin with 2, 2 and their length, below 32768 */
            UINT count = b << 8 | e;
            if (count != file.info.Width) return false;
            at += 4;
            for (int channel = 0; channel < 4; ++channel) {
                UINT x = 0;
                while (x < count) {
                    if (!in.has(at, 1)) return false;
                    UINT n = in.data[at++];
                    if (n > 128) {
                        UINT run = n - 128;
                        if (run == 0 || x + run > count || !in.has(at, 1)) return false;
                        BYTE value = in.data[at++];
                        for (UINT k = 0; k < run; ++k) scan[(x + k) * 4 + channel] = value;
                        x += run;
                    } else {
                        if (n == 0 || x + n > count || !in.has(at, n)) return false;
                        for (UINT k = 0; k < n; ++k) scan[(x + k) * 4 + channel] = in.data[at++];
                        x += n;
                    }
                }
            }
        } else {
            at = start;
            if (!in.has(at, size_t(width) * 4)) return false;
            std::memcpy(scan.data(), in.data + at, size_t(width) * 4);
            at += size_t(width) * 4;
        }
        BYTE *dst = out + y * file.levels[0].pitch;
        for (UINT x = 0; x < file.info.Width; ++x) {
            BYTE ex = scan[x * 4 + 3];
            float f = ex ? std::ldexp(1.0f, int(ex) - 136) : 0.0f;
            float px[4] = {scan[x * 4] * f, scan[x * 4 + 1] * f, scan[x * 4 + 2] * f, 1.0f};
            std::memcpy(dst + x * 16, px, 16);
        }
    }
    return true;
}

const struct { D3DFORMAT format; UINT bits, red, green, blue, alpha; } masks[] = {
    {D3DFMT_R8G8B8, 24, 0xff0000, 0xff00, 0xff, 0}, {D3DFMT_A8R8G8B8, 32, 0xff0000, 0xff00, 0xff, 0xff000000},
    {D3DFMT_X8R8G8B8, 32, 0xff0000, 0xff00, 0xff, 0}, {D3DFMT_A8B8G8R8, 32, 0xff, 0xff00, 0xff0000, 0xff000000},
    {D3DFMT_X8B8G8R8, 32, 0xff, 0xff00, 0xff0000, 0}, {D3DFMT_R5G6B5, 16, 0xf800, 0x7e0, 0x1f, 0},
    {D3DFMT_A1R5G5B5, 16, 0x7c00, 0x3e0, 0x1f, 0x8000}, {D3DFMT_X1R5G5B5, 16, 0x7c00, 0x3e0, 0x1f, 0},
    {D3DFMT_A4R4G4B4, 16, 0xf00, 0xf0, 0xf, 0xf000}, {D3DFMT_X4R4G4B4, 16, 0xf00, 0xf0, 0xf, 0},
    {D3DFMT_R3G3B2, 8, 0xe0, 0x1c, 0x3, 0}, {D3DFMT_A8R3G3B2, 16, 0xe0, 0x1c, 0x3, 0xff00},
    /* D3DX is known to write and expect these two with red and blue changed round. */
    {D3DFMT_A2B10G10R10, 32, 0x3ff00000, 0xffc00, 0x3ff, 0xc0000000}, {D3DFMT_A2R10G10B10, 32, 0x3ff, 0xffc00, 0x3ff00000, 0xc0000000}};

D3DFORMAT dds_format(Bytes in)
{
    UINT flags = in.u32(80), code = in.u32(84), bits = in.u32(88), red = in.u32(92), green = in.u32(96), blue = in.u32(100);
    UINT alpha = flags & 3 ? in.u32(104) : 0;
    if (flags & 4) {
        D3DFORMAT format = D3DFORMAT(code); /* the fourCC, or the D3DFORMAT number itself */
        return format_size(format) ? format : D3DFMT_UNKNOWN;
    }
    if (flags & 0x20) return bits == 8 ? D3DFMT_P8 : D3DFMT_UNKNOWN;
    if (flags & 0x20000) return bits == 8 ? (alpha ? D3DFMT_A4L4 : D3DFMT_L8) : bits == 16 ? (alpha ? D3DFMT_A8L8 : D3DFMT_L16) : D3DFMT_UNKNOWN;
    if (flags & 2) return bits == 8 ? D3DFMT_A8 : D3DFMT_UNKNOWN;
    for (const auto &m : masks)
        if (m.bits == bits && m.red == red && m.green == green && m.blue == blue && m.alpha == alpha) return m.format;
    return D3DFMT_UNKNOWN;
}

D3DFORMAT dxgi_format(UINT dxgi)
{
    switch (dxgi) {
    case 2: return D3DFMT_A32B32G32R32F; /* R32G32B32A32_FLOAT */
    case 11: return D3DFMT_A16B16G16R16; /* R16G16B16A16_UNORM */
    case 24: return D3DFMT_A2B10G10R10; /* R10G10B10A2_UNORM */
    case 28: case 29: return D3DFMT_A8B8G8R8; /* R8G8B8A8_UNORM/SRGB */
    case 41: return D3DFMT_R32F; /* R32_FLOAT */
    case 61: return D3DFMT_L8; /* R8_UNORM */
    case 65: return D3DFMT_A8; /* A8_UNORM */
    case 71: case 72: return D3DFMT_DXT1; /* BC1 */
    case 74: case 75: return D3DFMT_DXT3; /* BC2 */
    case 77: case 78: return D3DFMT_DXT5; /* BC3 */
    case 87: case 91: return D3DFMT_A8R8G8B8; /* B8G8R8A8_UNORM/SRGB */
    default: return D3DFMT_UNKNOWN;
    }
}

bool read_dds(Bytes in, File &file, bool contents)
{
    if (!in.has(0, 128) || in.u32(4) != 124) return false;
    UINT flags = in.u32(8), height = in.u32(12), width = in.u32(16), header_depth = in.u32(24);
    UINT levels = std::max((flags & 0x20000) ? in.u32(28) : 1u, 1u);
    UINT caps2 = in.u32(112);
    bool cube = (caps2 & 0x200) != 0, volume = (caps2 & 0x200000) != 0;
    D3DFORMAT format = dds_format(in);
    size_t at = 128;
    bool dx10 = in.u32(84) == 0x30315844u;
    if (dx10) {
        if (!in.has(128, 20)) return false;
        UINT dxgi = in.u32(128), dimension = in.u32(132), misc = in.u32(136), array = in.u32(140);
        if (array > 1 || (dimension != 3 && dimension != 4)) return false;
        cube = (misc & 4) != 0, volume = dimension == 4;
        format = dxgi_format(dxgi);
        at = 148;
    }
    if (cube && volume) return false;
    if (levels > 15) return false;
    if (format == D3DFMT_UNKNOWN || !format_size(format)) return false;
    if (cube && !dx10 && (caps2 & 0xFC00) != 0xFC00) return false;
    if (cube && (width != height)) return false;
    if (volume && header_depth == 0) return false;

    if (format == D3DFMT_P8) {
        if (!in.has(at, 1024)) return false;
        std::memcpy(file.palette, in.data + at, 1024);
        file.palette_has_alpha = true;
        at += 1024;
    }
    size_t start = at;
    if (cube) {
        if (!describe(file, D3DXIFF_DDS, width, height, levels, format, 1, D3DRTYPE_CUBETEXTURE)) return false;
        file.cube = true, file.faces = 6;
        for (UINT face = 0; face < 6; ++face) {
            for (UINT i = 0; i < levels; ++i) {
                UINT w = std::max(width >> i, 1u), h = std::max(height >> i, 1u);
                size_t pitch = row_size(format, w), size = pitch * row_count(format, h);
                if (!in.has(at, size)) return false;
                file.levels.push_back({format, w, h, pitch, in.data + at, file.palette});
                at += size;
            }
        }
    } else if (volume) {
        if (!describe(file, D3DXIFF_DDS, width, height, levels, format, header_depth, D3DRTYPE_VOLUMETEXTURE)) return false;
        file.volume = true;
        for (UINT i = 0; i < levels; ++i) {
            UINT w = std::max(width >> i, 1u), h = std::max(height >> i, 1u), d = std::max(header_depth >> i, 1u);
            size_t pitch = row_size(format, w), size = pitch * row_count(format, h) * d;
            if (!in.has(at, size)) return false;
            file.levels.push_back({format, w, h, pitch, in.data + at, file.palette, d});
            at += size;
        }
    } else {
        if (!describe(file, D3DXIFF_DDS, width, height, levels, format)) return false;
        for (UINT i = 0; i < levels; ++i) {
            UINT w = std::max(width >> i, 1u), h = std::max(height >> i, 1u);
            size_t pitch = row_size(format, w), size = pitch * row_count(format, h);
            if (!in.has(at, size)) return false;
            file.levels.push_back({format, w, h, pitch, in.data + at, file.palette});
            at += size;
        }
    }
    if (contents) file.storage.assign(in.data + start, in.data + at);
    for (Memory &level : file.levels) level.bits = contents ? file.storage.data() + (level.bits - in.data - start) : nullptr;
    return true;
}

}

bool dds_pixels(D3DFORMAT format, UINT (&out)[7])
{
    const auto give = [&](UINT flags, UINT code, UINT bits, UINT red, UINT green, UINT blue, UINT alpha) {
        const UINT all[7] = {flags, code, bits, red, green, blue, alpha};
        return std::memcpy(out, all, sizeof all), true;
    };
    for (const auto &m : masks)
        if (m.format == format) return give(m.alpha ? 0x41 : 0x40, 0, m.bits, m.red, m.green, m.blue, m.alpha);
    switch (format) {
    case D3DFMT_P8: return give(0x20, 0, 8, 0, 0, 0, 0);
    case D3DFMT_A8: return give(2, 0, 8, 0, 0, 0, 0xff);
    case D3DFMT_L8: return give(0x20000, 0, 8, 0xff, 0, 0, 0);
    case D3DFMT_L16: return give(0x20000, 0, 16, 0xffff, 0, 0, 0);
    case D3DFMT_A8L8: return give(0x20001, 0, 16, 0xff, 0, 0, 0xff00);
    case D3DFMT_A4L4: return give(0x20001, 0, 8, 0xf, 0, 0, 0xf0);
    default: return format_size(format) ? give(4, UINT(format), 0, 0, 0, 0, 0) : false; /* the letters, or the format's own number */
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
    if (in.data[0] == 'P' && (in.data[1] == '3' || in.data[1] == '6') && size > 2 && is_space(in.data[2])) return read_ppm(in, file, contents);
    if (in.data[0] == 'P' && (in.data[1] == 'F' || in.data[1] == 'f') && size > 2 && is_space(in.data[2])) return read_pfm(in, file, contents);
    if (in.data[0] == '#' && in.data[1] == '?') return read_hdr(in, file, contents);
    return read_dib(in, 0, file, contents, D3DXIFF_DIB) || (file = File(), read_tga(in, file, contents));
}

}
