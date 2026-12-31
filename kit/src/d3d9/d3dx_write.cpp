/* D3DX 9: the image files that it writes, from Microsoft's documentation of D3DXIMAGE_FILEFORMAT and of the .dds format:
 * all but .tga and .ppm. */
#include "d3dx_pictures.h"
#include "../gdiplus/files.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace d3dx {
namespace {

BYTE to_byte(float value) { return BYTE(std::lround(std::clamp(value, 0.f, 1.f) * 255)); }

void put_u16(std::vector<BYTE> &out, UINT value)
{
    out.push_back(BYTE(value));
    out.push_back(BYTE(value >> 8));
}

void put_u32(std::vector<BYTE> &out, UINT value)
{
    for (int i = 0; i < 4; ++i) out.push_back(BYTE(value >> (8 * i)));
}

void put_u32_at(std::vector<BYTE> &out, size_t at, UINT value)
{
    for (int i = 0; i < 4; ++i) out[at + size_t(i)] = BYTE(value >> (8 * i));
}

void write_bmp(const Picture &picture, std::vector<BYTE> &out)
{
    const UINT width = picture.width, height = picture.height;
    out.push_back('B'), out.push_back('M');
    put_u32(out, 14 + 108 + width * height * 4);
    put_u32(out, 0);
    put_u32(out, 14 + 108);
    put_u32(out, 108), put_u32(out, width), put_u32(out, height);
    put_u16(out, 1), put_u16(out, 32);
    put_u32(out, 3), put_u32(out, width * height * 4);
    put_u32(out, 0), put_u32(out, 0), put_u32(out, 0), put_u32(out, 0);
    put_u32(out, 0x00ff0000), put_u32(out, 0x0000ff00), put_u32(out, 0x000000ff), put_u32(out, 0xff000000);
    put_u32(out, 0x73524742); /* sRGB */
    for (int i = 0; i < 3; ++i) put_u32(out, 0), put_u32(out, 0), put_u32(out, 0);
    put_u32(out, 0), put_u32(out, 0), put_u32(out, 0);
    for (UINT row = 0; row < height; ++row) {
        const Pixel *line = &picture.pixels[size_t(height - 1 - row) * width];
        for (UINT x = 0; x < width; ++x) {
            out.push_back(to_byte(line[x].b));
            out.push_back(to_byte(line[x].g));
            out.push_back(to_byte(line[x].r));
            out.push_back(to_byte(line[x].a));
        }
    }
}

bool write_png(const Picture &picture, std::vector<BYTE> &out)
{
    SDL_Surface *surface = SDL_CreateSurface(int(picture.width), int(picture.height), SDL_PIXELFORMAT_RGBA32);
    if (!surface) return false;
    for (UINT y = 0; y < picture.height; ++y)
        for (UINT x = 0; x < picture.width; ++x) {
            const Pixel &p = picture.pixels[size_t(y) * picture.width + x];
            SDL_WriteSurfacePixel(surface, int(x), int(y), to_byte(p.r), to_byte(p.g), to_byte(p.b), to_byte(p.a));
        }
    SDL_IOStream *stream = SDL_IOFromDynamicMem();
    bool ok = stream && SDL_SavePNG_IO(surface, stream, false);
    if (ok) {
        size_t size = size_t(SDL_GetIOSize(stream));
        out.resize(size);
        ok = SDL_SeekIO(stream, 0, SDL_IO_SEEK_SET) >= 0 && SDL_ReadIO(stream, out.data(), out.size()) == out.size();
    }
    if (stream) SDL_CloseIO(stream);
    SDL_DestroySurface(surface);
    return ok;
}

bool write_jpeg(const Picture &picture, std::vector<BYTE> &out)
{
    FilePicture file;
    file.width = picture.width, file.height = picture.height;
    file.pixels.resize(picture.pixels.size() * 4);
    encode(picture, D3DFMT_X8R8G8B8, file.pixels.data(), size_t(picture.width) * 4);
    return kit_picture_write(file, FileKind::jpeg, -1, out);
}

/* Three floats for each dot, the last line first; -1 says that they are little-endian. */
void write_pfm(const Picture &picture, std::vector<BYTE> &out)
{
    char head[64];
    const int length = std::snprintf(head, sizeof head, "PF\n%u %u\n-1.0\n", picture.width, picture.height);
    out.assign(head, head + length);
    for (UINT y = picture.height; y--;)
        for (UINT x = 0; x < picture.width; ++x) {
            const Pixel &p = picture.pixels[size_t(y) * picture.width + x];
            const float dot[3] = {p.r, p.g, p.b};
            const BYTE *bytes = reinterpret_cast<const BYTE *>(dot);
            out.insert(out.end(), bytes, bytes + sizeof dot);
        }
}

/* Radiance's format: three mantissas and one exponent, each of the four packed for itself in lines of 8 to 32767 dots. */
void write_hdr(const Picture &picture, std::vector<BYTE> &out)
{
    char head[96];
    const int length = std::snprintf(head, sizeof head, "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y %u +X %u\n", picture.height, picture.width);
    out.assign(head, head + length);
    const UINT width = picture.width;
    std::vector<BYTE> line(size_t(width) * 4);
    for (UINT y = 0; y < picture.height; ++y) {
        for (UINT x = 0; x < width; ++x) {
            const Pixel &p = picture.pixels[size_t(y) * width + x];
            const float most = std::max({p.r, p.g, p.b, 0.f});
            int exponent = 0;
            const float scale = most > 1e-32f ? std::frexp(most, &exponent) * 256 / most : 0;
            const float parts[3] = {p.r, p.g, p.b};
            for (int i = 0; i < 3; ++i) line[x * 4 + UINT(i)] = BYTE(std::clamp(parts[i] * scale, 0.f, 255.f));
            line[x * 4 + 3] = scale > 0 ? BYTE(std::clamp(exponent + 128, 0, 255)) : 0;
        }
        if (width < 8 || width > 32767) {
            out.insert(out.end(), line.begin(), line.end());
            continue;
        }
        for (UINT word : {2u, 2u, width >> 8, width & 255}) out.push_back(BYTE(word));
        for (UINT part = 0; part < 4; ++part)
            for (UINT x = 0; x < width;) {
                UINT same = 1;
                while (x + same < width && same < 127 && line[(x + same) * 4 + part] == line[x * 4 + part]) ++same;
                if (same > 2) {
                    out.push_back(BYTE(128 + same)), out.push_back(line[x * 4 + part]);
                    x += same;
                    continue;
                }
                const UINT many = std::min(width - x, 128u);
                out.push_back(BYTE(many));
                for (UINT i = 0; i < many; ++i) out.push_back(line[(x + i) * 4 + part]);
                x += many;
            }
    }
}

}

bool write_dds(const std::vector<Piece> &levels, UINT faces, bool volume, std::vector<BYTE> &out)
{
    UINT pixels[7];
    if (levels.empty() || !dds_pixels(levels[0].format, pixels)) return false;
    const Piece &first = levels[0];
    const UINT mips = UINT(levels.size() / faces), block = is_compressed(first.format) ? 1 : 0;
    out.assign(128, 0);
    std::memcpy(out.data(), "DDS ", 4);
    put_u32_at(out, 4, 124);
    put_u32_at(out, 8, 0x1007 | (block ? 0x80000 : 8) | (mips > 1 ? 0x20000 : 0) | (volume ? 0x800000 : 0));
    put_u32_at(out, 12, first.height);
    put_u32_at(out, 16, first.width);
    put_u32_at(out, 20, UINT(block ? first.bytes.size() / first.depth : row_size(first.format, first.width)));
    put_u32_at(out, 24, volume ? first.depth : 0);
    put_u32_at(out, 28, mips);
    put_u32_at(out, 76, 32);
    for (size_t i = 0; i < 7; ++i) put_u32_at(out, 80 + i * 4, pixels[i]);
    put_u32_at(out, 108, 0x1000 | (mips > 1 ? 0x400008 : 0) | (faces > 1 || volume ? 8 : 0));
    put_u32_at(out, 112, faces > 1 ? 0xfe00 : volume ? 0x200000 : 0);
    if (first.format == D3DFMT_P8) {
        const PALETTEENTRY none[256] = {};
        const BYTE *palette = reinterpret_cast<const BYTE *>(first.palette ? first.palette : none);
        out.insert(out.end(), palette, palette + sizeof none);
    }
    for (const Piece &level : levels) out.insert(out.end(), level.bytes.begin(), level.bytes.end());
    return true;
}

bool write_picture(const Picture &picture, D3DXIMAGE_FILEFORMAT format, std::vector<BYTE> &out)
{
    out.clear();
    switch (format) {
    case D3DXIFF_BMP: return write_bmp(picture, out), true;
    case D3DXIFF_DIB: return write_bmp(picture, out), out.erase(out.begin(), out.begin() + 14), true; /* without the head of a file */
    case D3DXIFF_PNG: return write_png(picture, out);
    case D3DXIFF_JPG: return write_jpeg(picture, out);
    case D3DXIFF_HDR: return write_hdr(picture, out), true;
    case D3DXIFF_PFM: return write_pfm(picture, out), true;
    default: return false;
    }
}

}
