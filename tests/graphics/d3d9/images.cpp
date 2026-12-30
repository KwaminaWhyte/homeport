/* D3DX: files made here byte by byte, loaded as textures, drawn and compared. */
#include "check.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

typedef std::vector<BYTE> Bytes;

static void put(Bytes &to, unsigned long long value, int size)
{
    for (int i = 0; i < size; ++i) to.push_back(BYTE(value >> (8 * i)));
}

/* The picture in every file: 8 by 4, no two rows or columns alike, so that a flip shows. */
static DWORD texel(UINT x, UINT y) { return D3DCOLOR_XRGB(x * 36, y * 80, x == 1 && y == 0 ? 255 : 0); }
enum { ACROSS = 8, DOWN = 4 };

static Bytes bmp(int depth, bool top_down, bool with_file_header = true)
{
    Bytes out;
    int entries = depth <= 8 ? 1 << depth : 0, pitch = (ACROSS * depth + 31) / 32 * 4, offset = 14 + 40 + entries * 4;
    if (with_file_header) put(out, 0x4d42, 2), put(out, offset + pitch * DOWN, 4), put(out, 0, 4), put(out, offset, 4);
    put(out, 40, 4), put(out, ACROSS, 4), put(out, top_down ? -DOWN : DOWN, 4), put(out, 1, 2), put(out, depth, 2), put(out, 0, 24);
    for (int i = 0; i < entries; ++i) put(out, i < ACROSS * DOWN ? texel(i % ACROSS, i / ACROSS) & 0xffffff : 0, 4);
    for (UINT row = 0; row < DOWN; ++row) {
        UINT y = top_down ? row : DOWN - 1 - row;
        for (UINT x = 0; x < ACROSS; ++x) {
            DWORD c = texel(x, y);
            if (depth == 8) put(out, y * ACROSS + x, 1);
            else if (depth == 16) put(out, (c >> 19 & 31) << 10 | (c >> 11 & 31) << 5 | (c >> 3 & 31), 2);
            else put(out, c & 0xffffff, depth / 8);
        }
    }
    return out;
}

static Bytes tga(int depth, bool packed, bool top_down)
{
    Bytes out;
    put(out, 0, 2), put(out, packed ? 10 : 2, 1), put(out, 0, 9), put(out, ACROSS, 2), put(out, DOWN, 2);
    put(out, depth, 1), put(out, (depth == 32 ? 8 : 0) | (top_down ? 0x20 : 0), 1);
    for (UINT row = 0; row < DOWN; ++row) {
        UINT y = top_down ? row : DOWN - 1 - row;
        if (packed) put(out, ACROSS - 1, 1); /* one raw packet a row */
        for (UINT x = 0; x < ACROSS; ++x) put(out, texel(x, y), depth / 8);
    }
    return out;
}

static Bytes dds(D3DFORMAT format, UINT width, UINT height, UINT levels, const Bytes &contents)
{
    Bytes out;
    put(out, 0x20534444, 4), put(out, 124, 4), put(out, 0x21007, 4), put(out, height, 4), put(out, width, 4), put(out, 0, 8);
    put(out, levels, 4);
    out.resize(76);
    if (format == D3DFMT_A8R8G8B8) {
        put(out, 32, 4), put(out, 0x41, 4), put(out, 0, 4), put(out, 32, 4);
        put(out, 0xff0000, 4), put(out, 0xff00, 4), put(out, 0xff, 4), put(out, 0xff000000, 4);
    } else {
        put(out, 32, 4), put(out, 4, 4), put(out, format, 4);
    }
    out.resize(108);
    put(out, 0x401008, 4);
    out.resize(128);
    out.insert(out.end(), contents.begin(), contents.end());
    return out;
}

static Bytes png(SDL_PixelFormat format)
{
    SDL_Surface *surface = SDL_CreateSurface(ACROSS, DOWN, format);
    for (int i = 0; i < ACROSS * DOWN; ++i) {
        DWORD c = texel(UINT(i % ACROSS), UINT(i / ACROSS));
        SDL_WriteSurfacePixel(surface, i % ACROSS, i / ACROSS, BYTE(c >> 16), BYTE(c >> 8), BYTE(c), i == 5 ? 0x40 : 255);
    }
    SDL_IOStream *stream = SDL_IOFromDynamicMem();
    CHECK(SDL_SavePNG_IO(surface, stream, false));
    Bytes out(size_t(SDL_GetIOSize(stream)));
    SDL_SeekIO(stream, 0, SDL_IO_SEEK_SET);
    CHECK(SDL_ReadIO(stream, out.data(), out.size()) == out.size());
    SDL_CloseIO(stream);
    SDL_DestroySurface(surface);
    return out;
}

/* The kinds SDL does not write: 2 is red, green and blue, 3 is a palette, with entry 5 see-through if asked. */
static Bytes small_png(int kind, bool see_through)
{
    Bytes out = {0x89, 'P', 'N', 'G', 13, 10, 26, 10}, body, rows;
    auto big = [](Bytes &to, DWORD value) { for (int i = 3; i >= 0; --i) to.push_back(BYTE(value >> (8 * i))); };
    auto chunk = [&](const char *name) {
        big(out, DWORD(body.size()));
        size_t start = out.size();
        out.insert(out.end(), name, name + 4);
        out.insert(out.end(), body.begin(), body.end());
        big(out, SDL_crc32(0, &out[start], out.size() - start));
        body.clear();
    };
    big(body, ACROSS), big(body, DOWN);
    body.insert(body.end(), {8, BYTE(kind), 0, 0, 0});
    chunk("IHDR");
    if (kind == 3) {
        for (UINT i = 0; i < ACROSS * DOWN; ++i) for (int shift = 16; shift >= 0; shift -= 8) body.push_back(BYTE(texel(i % ACROSS, i / ACROSS) >> shift));
        chunk("PLTE");
        if (see_through) body.assign(6, 255), body[5] = 0x40, chunk("tRNS");
    }
    for (UINT i = 0; i < ACROSS * DOWN; ++i) {
        if (i % ACROSS == 0) rows.push_back(0);
        if (kind == 3) rows.push_back(BYTE(i));
        else for (int shift = 16; shift >= 0; shift -= 8) rows.push_back(BYTE(texel(i % ACROSS, i / ACROSS) >> shift));
    }
    DWORD a = 1, b = 0; /* zlib's check of the contents, which are stored as they are */
    for (BYTE value : rows) a = (a + value) % 65521, b = (b + a) % 65521;
    put(body, 0x010178, 3), put(body, rows.size(), 2), put(body, ~rows.size(), 2);
    body.insert(body.end(), rows.begin(), rows.end());
    big(body, b << 16 | a);
    chunk("IDAT");
    chunk("IEND");
    return out;
}

/* The way Allegiance calls it. */
static IDirect3DTexture9 *load(Rig &rig, const Bytes &file, UINT width, UINT height, UINT levels, D3DCOLOR key)
{
    IDirect3DTexture9 *texture = nullptr;
    OK(D3DXCreateTextureFromFileInMemoryEx(rig.device, file.data(), UINT(file.size()), width, height, levels, 0, D3DFMT_UNKNOWN,
                                           D3DPOOL_MANAGED, D3DX_DEFAULT, D3DX_DEFAULT, key, nullptr, nullptr, &texture));
    return texture;
}

static void d3dx_formats()
{
    Rig rig(64, 90);
    Bytes argb;
    for (UINT i = 0; i < ACROSS * DOWN; ++i) put(argb, texel(i % ACROSS, i / ACROSS), 4);
    const struct { const char *name; Bytes file; D3DXIMAGE_FILEFORMAT kind; D3DFORMAT in_file, made; int steps; } files[] = {
        {"bmp 24", bmp(24, false), D3DXIFF_BMP, D3DFMT_R8G8B8, D3DFMT_X8R8G8B8, 0},
        {"bmp 24 top down", bmp(24, true), D3DXIFF_BMP, D3DFMT_R8G8B8, D3DFMT_X8R8G8B8, 0},
        {"bmp 32", bmp(32, false), D3DXIFF_BMP, D3DFMT_X8R8G8B8, D3DFMT_X8R8G8B8, 0},
        {"bmp 16", bmp(16, false), D3DXIFF_BMP, D3DFMT_X1R5G5B5, D3DFMT_X1R5G5B5, 8},
        {"bmp 8", bmp(8, false), D3DXIFF_BMP, D3DFMT_P8, D3DFMT_X8R8G8B8, 0},
        {"dib 24", bmp(24, false, false), D3DXIFF_DIB, D3DFMT_R8G8B8, D3DFMT_X8R8G8B8, 0},
        {"tga 24", tga(24, false, false), D3DXIFF_TGA, D3DFMT_R8G8B8, D3DFMT_X8R8G8B8, 0},
        {"tga 32 top down", tga(32, false, true), D3DXIFF_TGA, D3DFMT_A8R8G8B8, D3DFMT_A8R8G8B8, 0},
        {"tga 24 packed", tga(24, true, false), D3DXIFF_TGA, D3DFMT_R8G8B8, D3DFMT_X8R8G8B8, 0},
        {"png 24", small_png(2, false), D3DXIFF_PNG, D3DFMT_X8R8G8B8, D3DFMT_X8R8G8B8, 0},
        {"png 8", small_png(3, false), D3DXIFF_PNG, D3DFMT_P8, D3DFMT_X8R8G8B8, 0},
        {"png 8 with alpha", small_png(3, true), D3DXIFF_PNG, D3DFMT_P8, D3DFMT_A8R8G8B8, 0},
        {"png 32", png(SDL_PIXELFORMAT_RGBA32), D3DXIFF_PNG, D3DFMT_A8R8G8B8, D3DFMT_A8R8G8B8, 0},
        {"dds 32", dds(D3DFMT_A8R8G8B8, ACROSS, DOWN, 1, argb), D3DXIFF_DDS, D3DFMT_A8R8G8B8, D3DFMT_A8R8G8B8, 0}};
    OK(rig.device->Clear(0, nullptr, D3DCLEAR_TARGET, WHITE, 1, 0));
    Shot shot;
    UINT row = 0;
    for (const auto &f : files) {
        D3DXIMAGE_INFO info = {};
        D3DSURFACE_DESC desc = {};
        OK(D3DXGetImageInfoFromFileInMemory(f.file.data(), UINT(f.file.size()), &info));
        bool good = info.Width == ACROSS && info.Height == DOWN && info.MipLevels == 1 && info.ImageFileFormat == f.kind
            && info.Format == f.in_file && info.ResourceType == D3DRTYPE_TEXTURE;
        IDirect3DTexture9 *texture = load(rig, f.file, ACROSS, DOWN, 1, 0);
        if (!texture) continue;
        OK(texture->GetLevelDesc(0, &desc));
        good &= desc.Format == f.made && desc.Width == ACROSS && desc.Height == DOWN;
        OK(rig.device->SetTexture(0, texture));
        float top = float(row * 6);
        rig.quad(0, top, ACROSS, top + DOWN, WHITE);
        rig.quad(16, top, 16 + ACROSS * 4, top + DOWN, WHITE);
        OK(rig.device->SetTexture(0, nullptr));
        shot = rig.read();
        UINT wrong = 0;
        for (UINT i = 0; i < ACROSS * DOWN; ++i)
            wrong += !close_to(shot.at(i % ACROSS, row * 6 + i / ACROSS), texel(i % ACROSS, i / ACROSS), f.steps, f.name, __LINE__);
        printf("%-16s format %2u, texture %2u, %u of 32 texels wrong\n", f.name, unsigned(info.Format), unsigned(desc.Format), wrong);
        CHECK(good && !wrong);
        texture->Release();
        ++row;
    }
    shot.save();
    CHECK(row == sizeof files / sizeof files[0]);
}

/* Reads level by level what a lockable texture holds. */
static std::vector<DWORD> level(IDirect3DTexture9 *texture, UINT index)
{
    D3DSURFACE_DESC desc = {};
    D3DLOCKED_RECT locked = {};
    OK(texture->GetLevelDesc(index, &desc));
    OK(texture->LockRect(index, &locked, nullptr, D3DLOCK_READONLY));
    std::vector<DWORD> out(desc.Width * desc.Height);
    for (UINT y = 0; y < desc.Height; ++y) memcpy(&out[y * desc.Width], static_cast<BYTE *>(locked.pBits) + int(y) * locked.Pitch, desc.Width * 4);
    OK(texture->UnlockRect(index));
    return out;
}

/* 16 by 16: red, green on top; blue, yellow below. Made for this test. */
static const unsigned char jpeg[] = {
    0xff, 0xd8, 0xff, 0xe0, 0x00, 0x10, 0x4a, 0x46, 0x49, 0x46, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01,
    0x00, 0x01, 0x00, 0x00, 0xff, 0xdb, 0x00, 0x43, 0x00, 0x02, 0x01, 0x01, 0x01, 0x01, 0x01, 0x02,
    0x01, 0x01, 0x01, 0x02, 0x02, 0x02, 0x02, 0x02, 0x04, 0x03, 0x02, 0x02, 0x02, 0x02, 0x05, 0x04,
    0x04, 0x03, 0x04, 0x06, 0x05, 0x06, 0x06, 0x06, 0x05, 0x06, 0x06, 0x06, 0x07, 0x09, 0x08, 0x06,
    0x07, 0x09, 0x07, 0x06, 0x06, 0x08, 0x0b, 0x08, 0x09, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x06, 0x08,
    0x0b, 0x0c, 0x0b, 0x0a, 0x0c, 0x09, 0x0a, 0x0a, 0x0a, 0xff, 0xdb, 0x00, 0x43, 0x01, 0x02, 0x02,
    0x02, 0x02, 0x02, 0x02, 0x05, 0x03, 0x03, 0x05, 0x0a, 0x07, 0x06, 0x07, 0x0a, 0x0a, 0x0a, 0x0a,
    0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a,
    0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a,
    0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0xff, 0xc0,
    0x00, 0x11, 0x08, 0x00, 0x10, 0x00, 0x10, 0x03, 0x01, 0x11, 0x00, 0x02, 0x11, 0x01, 0x03, 0x11,
    0x01, 0xff, 0xc4, 0x00, 0x1f, 0x00, 0x00, 0x01, 0x05, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09,
    0x0a, 0x0b, 0xff, 0xc4, 0x00, 0xb5, 0x10, 0x00, 0x02, 0x01, 0x03, 0x03, 0x02, 0x04, 0x03, 0x05,
    0x05, 0x04, 0x04, 0x00, 0x00, 0x01, 0x7d, 0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21,
    0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07, 0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xa1, 0x08, 0x23,
    0x42, 0xb1, 0xc1, 0x15, 0x52, 0xd1, 0xf0, 0x24, 0x33, 0x62, 0x72, 0x82, 0x09, 0x0a, 0x16, 0x17,
    0x18, 0x19, 0x1a, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2a, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a,
    0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4a, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5a,
    0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6a, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7a,
    0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8a, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99,
    0x9a, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7, 0xa8, 0xa9, 0xaa, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6, 0xb7,
    0xb8, 0xb9, 0xba, 0xc2, 0xc3, 0xc4, 0xc5, 0xc6, 0xc7, 0xc8, 0xc9, 0xca, 0xd2, 0xd3, 0xd4, 0xd5,
    0xd6, 0xd7, 0xd8, 0xd9, 0xda, 0xe1, 0xe2, 0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea, 0xf1,
    0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xf8, 0xf9, 0xfa, 0xff, 0xc4, 0x00, 0x1f, 0x01, 0x00, 0x03,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01,
    0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0xff, 0xc4, 0x00, 0xb5, 0x11, 0x00,
    0x02, 0x01, 0x02, 0x04, 0x04, 0x03, 0x04, 0x07, 0x05, 0x04, 0x04, 0x00, 0x01, 0x02, 0x77, 0x00,
    0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41, 0x51, 0x07, 0x61, 0x71, 0x13,
    0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91, 0xa1, 0xb1, 0xc1, 0x09, 0x23, 0x33, 0x52, 0xf0, 0x15,
    0x62, 0x72, 0xd1, 0x0a, 0x16, 0x24, 0x34, 0xe1, 0x25, 0xf1, 0x17, 0x18, 0x19, 0x1a, 0x26, 0x27,
    0x28, 0x29, 0x2a, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49,
    0x4a, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5a, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69,
    0x6a, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7a, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88,
    0x89, 0x8a, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9a, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6,
    0xa7, 0xa8, 0xa9, 0xaa, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6, 0xb7, 0xb8, 0xb9, 0xba, 0xc2, 0xc3, 0xc4,
    0xc5, 0xc6, 0xc7, 0xc8, 0xc9, 0xca, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8, 0xd9, 0xda, 0xe2,
    0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xf8, 0xf9,
    0xfa, 0xff, 0xda, 0x00, 0x0c, 0x03, 0x01, 0x00, 0x02, 0x11, 0x03, 0x11, 0x00, 0x3f, 0x00, 0xf8,
    0xbe, 0xbf, 0x94, 0xcf, 0xf7, 0xf0, 0xfd, 0x28, 0xaf, 0xe5, 0xb3, 0xfe, 0x15, 0xcf, 0xc1, 0xba,
    0xff, 0x00, 0xb4, 0xc3, 0xfd, 0x58, 0x3f, 0xb1, 0x4a, 0xff, 0x00, 0x80, 0x33, 0xfa, 0xa0, 0xff,
    0xd9,
};

static bool near_color(DWORD c, int r, int g, int b, int tolerance)
{
    auto close = [&](int a, int b) { return a >= b - tolerance && a <= b + tolerance; };
    return (c >> 24) == 0xff && close(int(c >> 16 & 255), r) && close(int(c >> 8 & 255), g) && close(int(c & 255), b);
}

static void d3dx_jpeg()
{
    Rig rig;
    D3DXIMAGE_INFO info = {};
    OK(D3DXGetImageInfoFromFileInMemory(jpeg, sizeof jpeg, &info));
    CHECK(info.Width == 16 && info.Height == 16 && info.MipLevels == 1 && info.ImageFileFormat == D3DXIFF_JPG
        && info.Format == D3DFMT_A8R8G8B8 && info.ResourceType == D3DRTYPE_TEXTURE);
    IDirect3DTexture9 *texture = nullptr;
    OK(D3DXCreateTextureFromFileInMemory(rig.device, jpeg, sizeof jpeg, &texture));
    CHECK(texture != nullptr);
    if (!texture) return;
    D3DSURFACE_DESC desc = {};
    OK(texture->GetLevelDesc(0, &desc));
    CHECK(desc.Width == 16 && desc.Height == 16 && desc.Format == D3DFMT_A8R8G8B8);
    std::vector<DWORD> pixels = level(texture, 0);
    CHECK(near_color(pixels[2 * 16 + 2], 255, 0, 0, 30));
    CHECK(near_color(pixels[2 * 16 + 13], 0, 255, 0, 30));
    CHECK(near_color(pixels[13 * 16 + 2], 0, 0, 255, 30));
    CHECK(near_color(pixels[13 * 16 + 13], 255, 255, 0, 30));
    texture->Release();
}

static void d3dx_scale()
{
    Rig rig;
    Bytes contents;
    /* 4 by 4: black and white columns above, grey 0x40 below, black key at the first pixel. */
    for (UINT i = 0; i < 16; ++i) put(contents, i < 8 ? (i % 2 ? 0xffffffff : 0xff000000) : 0xff404040, 4);
    Bytes file = dds(D3DFMT_A8R8G8B8, 4, 4, 1, contents);

    /* Asking for more levels than there can be, as Allegiance does with D3DX_SKIP_DDS_MIP_LEVELS. */
    IDirect3DTexture9 *texture = load(rig, file, 4, 4, D3DX_SKIP_DDS_MIP_LEVELS(1, D3DX_FILTER_BOX), 0);
    CHECK(texture->GetLevelCount() == 3);
    std::vector<DWORD> half = level(texture, 1), last = level(texture, 2);
    printf("levels: %08x %08x / %08x %08x, then %08x\n", unsigned(half[0]), unsigned(half[1]), unsigned(half[2]), unsigned(half[3]), unsigned(last[0]));
    CHECK(half[0] == 0xff808080 && half[1] == 0xff808080 && half[2] == 0xff404040 && half[3] == 0xff404040 && last[0] == 0xff606060);

    /* The same picture made smaller from surface to surface. */
    IDirect3DTexture9 *small = nullptr;
    OK(rig.device->CreateTexture(2, 2, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &small, nullptr));
    IDirect3DSurface9 *from = nullptr, *to = nullptr;
    OK(texture->GetSurfaceLevel(0, &from));
    OK(small->GetSurfaceLevel(0, &to));
    OK(D3DXLoadSurfaceFromSurface(to, nullptr, nullptr, from, nullptr, nullptr, D3DX_FILTER_BOX, 0));
    CHECK(level(small, 0)[0] == 0xff808080 && level(small, 0)[3] == 0xff404040);
    OK(D3DXLoadSurfaceFromSurface(to, nullptr, nullptr, from, nullptr, nullptr, D3DX_DEFAULT, 0));
    std::vector<DWORD> tent = level(small, 0);
    printf("triangle filter: %08x %08x / %08x %08x\n", unsigned(tent[0]), unsigned(tent[1]), unsigned(tent[2]), unsigned(tent[3]));
    CHECK((tent[0] >> 24) == 0xff && close_to(tent[0], 0x727272, 8, "triangle", __LINE__));
    from->Release(), to->Release(), small->Release(), texture->Release();

    /* The colour key turns black into transparent black, and gives an opaque file somewhere to hold it. */
    Bytes opaque = bmp(24, false);
    texture = load(rig, opaque, ACROSS, DOWN, 1, 0xff000000);
    D3DSURFACE_DESC desc;
    OK(texture->GetLevelDesc(0, &desc));
    std::vector<DWORD> keyed = level(texture, 0);
    CHECK(desc.Format == D3DFMT_A8R8G8B8 && keyed[0] == 0 && keyed[2] == texel(2, 0));
    texture->Release();

    texture = load(rig, small_png(3, true), ACROSS, DOWN, 1, 0);
    CHECK(level(texture, 0)[5] >> 24 == 0x40 && level(texture, 0)[4] >> 24 == 0xff);
    texture->Release();

    /* A compressed file with one level, given a whole chain: the smaller levels are compressed here. */
    const BYTE red_blue[] = {0x00, 0xf8, 0x1f, 0x00, 0x50, 0x50, 0x50, 0x50}; /* left half red, right half blue */
    Bytes blocks;
    for (int i = 0; i < 16; ++i) blocks.insert(blocks.end(), red_blue, red_blue + 8);
    texture = load(rig, dds(D3DFMT_DXT1, 16, 16, 1, blocks), 16, 16, D3DX_DEFAULT, 0);
    OK(texture->GetLevelDesc(1, &desc));
    CHECK(texture->GetLevelCount() == 5 && desc.Format == D3DFMT_DXT1);
    OK(rig.device->Clear(0, nullptr, D3DCLEAR_TARGET, WHITE, 1, 0));
    OK(rig.device->SetTexture(0, texture));
    OK(rig.device->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_POINT));
    rig.quad(0, 0, 16, 16, WHITE);
    rig.quad(16, 0, 24, 8, WHITE);
    rig.quad(24, 0, 28, 4, WHITE);
    OK(rig.device->SetTexture(0, nullptr));
    Shot shot = rig.read();
    shot.save();
    PIXEL(shot, 1, 8, RED, 0);
    PIXEL(shot, 2, 8, BLUE, 0);
    PIXEL(shot, 16, 4, RED, 8);
    PIXEL(shot, 17, 4, BLUE, 8);
    PIXEL(shot, 26, 2, 0x800080, 8);
    texture->Release();

    /* The card's own memory, and sizes that are not powers of two rounded up as documented. */
    IDirect3DTexture9 *own = nullptr;
    Bytes odd = small_png(2, false);
    OK(D3DXCreateTextureFromFileInMemoryEx(rig.device, odd.data(), UINT(odd.size()), 5, D3DX_DEFAULT, 1, 0, D3DFMT_R5G6B5, D3DPOOL_DEFAULT,
                                           D3DX_FILTER_POINT, D3DX_DEFAULT, 0, nullptr, nullptr, &own));
    if (own) {
        OK(own->GetLevelDesc(0, &desc));
        CHECK(desc.Width == 5 && desc.Height == 4 && desc.Format == D3DFMT_R5G6B5 && desc.Pool == D3DPOOL_DEFAULT);
        own->Release();
    }
}

/* Surface loads from memory and from an image file, and a mip chain filtered straight from level 0. */
static void d3dx_surfaces()
{
    Rig rig(64, 64);
    /* 4 by 4: red, green, blue and white columns. */
    static const DWORD columns[4] = {0xffff0000, 0xff00ff00, 0xff0000ff, 0xffffffff};
    DWORD pixels[16];
    for (int i = 0; i < 16; ++i) pixels[i] = columns[i % 4];

    IDirect3DTexture9 *texture = nullptr;
    IDirect3DSurface9 *surface = nullptr;
    OK(rig.device->CreateTexture(4, 4, 3, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &texture, nullptr));
    OK(texture->GetSurfaceLevel(0, &surface));
    RECT whole_rect = {0, 0, 4, 4};
    OK(D3DXLoadSurfaceFromMemory(surface, nullptr, nullptr, pixels, D3DFMT_A8R8G8B8, 16, nullptr, &whole_rect, D3DX_FILTER_NONE, 0));
    surface->Release();
    std::vector<DWORD> level0 = level(texture, 0);
    CHECK(level0.size() == 16 && level0[0] == 0xffff0000 && level0[1] == 0xff00ff00 && level0[2] == 0xff0000ff && level0[3] == 0xffffffff);
    CHECK(level0[12] == 0xffff0000 && level0[15] == 0xffffffff);

    /* Too short a pitch and an unknown format are refused. */
    OK(texture->GetSurfaceLevel(0, &surface));
    CHECK(D3DXLoadSurfaceFromMemory(surface, nullptr, nullptr, pixels, D3DFMT_A8R8G8B8, 8, nullptr, &whole_rect, D3DX_FILTER_NONE, 0) == D3DERR_INVALIDCALL);
    CHECK(D3DXLoadSurfaceFromMemory(surface, nullptr, nullptr, pixels, D3DFMT_UNKNOWN, 16, nullptr, &whole_rect, D3DX_FILTER_NONE, 0) == D3DERR_INVALIDCALL);
    surface->Release();

    /* Every smaller level from level 0 with the box filter. */
    OK(D3DXFilterTexture(texture, nullptr, D3DX_DEFAULT, D3DX_FILTER_BOX));
    std::vector<DWORD> one = level(texture, 1), two = level(texture, 2);
    CHECK(texture->GetLevelCount() == 3);
    CHECK(one.size() == 4 && one[0] == 0xff808000 && one[1] == 0xff8080ff && one[2] == 0xff808000 && one[3] == 0xff8080ff);
    CHECK(two.size() == 1 && two[0] == 0xff808080);
    texture->Release();

    /* The middle two columns, from memory into a 2 by 2 system-memory surface. */
    IDirect3DSurface9 *small = nullptr;
    D3DLOCKED_RECT locked = {};
    OK(rig.device->CreateOffscreenPlainSurface(2, 2, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &small, nullptr));
    RECT middle = {1, 0, 3, 2};
    OK(D3DXLoadSurfaceFromMemory(small, nullptr, nullptr, pixels, D3DFMT_A8R8G8B8, 16, nullptr, &middle, D3DX_FILTER_NONE, 0));
    OK(small->LockRect(&locked, nullptr, D3DLOCK_READONLY));
    const DWORD *row0 = static_cast<const DWORD *>(locked.pBits);
    CHECK(row0[0] == 0xff00ff00 && row0[1] == 0xff0000ff);
    OK(small->UnlockRect());
    small->Release();

    /* An image file loaded into a 2 by 2 surface, with its description filled in. */
    Bytes file = bmp(24, false);
    D3DXIMAGE_INFO info = {};
    OK(rig.device->CreateOffscreenPlainSurface(2, 2, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &small, nullptr));
    RECT top_left = {0, 0, 2, 2};
    OK(D3DXLoadSurfaceFromFileInMemory(small, nullptr, nullptr, file.data(), UINT(file.size()), &top_left, D3DX_FILTER_NONE, 0, &info));
    CHECK(info.Width == ACROSS && info.Height == DOWN && info.ImageFileFormat == D3DXIFF_BMP && info.Format == D3DFMT_R8G8B8);
    OK(small->LockRect(&locked, nullptr, D3DLOCK_READONLY));
    row0 = static_cast<const DWORD *>(locked.pBits);
    CHECK((row0[0] & 0xffffff) == (texel(0, 0) & 0xffffff) && (row0[1] & 0xffffff) == (texel(1, 0) & 0xffffff));
    OK(small->UnlockRect());
    small->Release();

    /* A cut-short file is refused. */
    OK(rig.device->CreateOffscreenPlainSurface(2, 2, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &small, nullptr));
    CHECK(D3DXLoadSurfaceFromFileInMemory(small, nullptr, nullptr, file.data(), 7, nullptr, D3DX_DEFAULT, 0, nullptr) == D3DXERR_INVALIDDATA);
    small->Release();
}

/* Broken files give an error, never a crash. Every length short of the whole is tried. */
static void d3dx_errors()
{
    Rig rig;
    D3DXIMAGE_INFO info;
    CHECK(D3DXGetImageInfoFromFileInMemory(nullptr, 5, &info) == D3DERR_INVALIDCALL);
    CHECK(D3DXGetImageInfoFromFileInMemory("not a picture, only some words here", 35, &info) == D3DXERR_INVALIDDATA);
    const Bytes files[] = {bmp(24, false), bmp(8, true), tga(24, false, false), tga(24, true, false), png(SDL_PIXELFORMAT_RGBA32),
                           dds(D3DFMT_DXT5, 16, 16, 5, Bytes(256 + 64 + 16 * 3))};
    UINT refused = 0, tried = 0;
    for (const Bytes &whole : files) {
        for (size_t size = 1; size < whole.size(); size += whole.size() > 300 ? 7 : 1) {
            Bytes part(whole.begin(), whole.begin() + ptrdiff_t(size)); /* its own block, so that a memory checker sees */
            IDirect3DTexture9 *texture = nullptr;
            HRESULT hr = D3DXCreateTextureFromFileInMemory(rig.device, part.data(), UINT(part.size()), &texture);
            refused += FAILED(hr), ++tried;
            if (texture) texture->Release();
        }
        IDirect3DTexture9 *texture = nullptr;
        OK(D3DXCreateTextureFromFileInMemory(rig.device, whole.data(), UINT(whole.size()), &texture));
        if (texture) texture->Release();
    }
    printf("%u of %u cut files refused\n", refused, tried);
    CHECK(refused + 40 > tried); /* a .png is whole before its last chunk */
}

/* What the cube program left behind: 480 by 360 less its frame, and full screen. */
static void cube_pictures()
{
    RECT frame = {0, 0, 0, 0};
    AdjustWindowRect(&frame, WS_OVERLAPPEDWINDOW, FALSE);
    const int across = 480 - int(frame.right - frame.left), down = 360 - int(frame.bottom - frame.top);
    const struct { const char *name; int width, height; } files[] = {{"cube_a", across, down}, {"cube_b", across, down}, {"cube_full", 640, 480}, {"cube_c", across, down}};
    std::vector<DWORD> before;
    for (const auto &f : files) {
        char path[1024];
        snprintf(path, sizeof path, "%s/%s.png", getenv("PICTURES") ? getenv("PICTURES") : ".", f.name);
        SDL_Surface *loaded = SDL_LoadPNG(path), *s = loaded ? SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_XRGB8888) : nullptr;
        SDL_DestroySurface(loaded);
        CHECK(s && s->w == f.width && s->h == f.height);
        if (!s) continue;
        std::vector<DWORD> now;
        UINT sky = 0, yellow = 0, brick = 0, moved = 0;
        for (int i = 0; i < s->w * s->h; ++i) {
            DWORD c = reinterpret_cast<DWORD *>(static_cast<BYTE *>(s->pixels) + i / s->w * s->pitch)[i % s->w] & 0xffffff;
            int r = int(c >> 16), g = int(c >> 8 & 255), b = int(c & 255);
            now.push_back(c);
            sky += c == 0x405878, yellow += r > b + 60 && g > b + 50, brick += r > g + 30 && g < b + 50;
        }
        for (size_t i = 0; i < now.size() && now.size() == before.size(); ++i) moved += now[i] != before[i];
        UINT all = UINT(now.size());
        printf("%s: %dx%d, sky %u%%, arrow %u%%, brick %u%%, changed %u%%\n", f.name, s->w, s->h, sky * 100 / all, yellow * 100 / all, brick * 100 / all, moved * 100 / all);
        CHECK(now[0] == 0x405878 && sky > all / 3 && sky < all * 9 / 10 && yellow > all / 200 && brick > all / 50);
        CHECK(now.size() != before.size() || moved > all / 20);
        before = now;
        SDL_DestroySurface(s);
    }
}

/* What the device cannot do is changed to the nearest that it can, as Microsoft's page on D3DXCheckTextureRequirements says. */
static void d3dx_requirements()
{
    Rig rig;
    const auto nearest = [&](D3DFORMAT format) {
        if (FAILED(D3DXCheckTextureRequirements(rig.device, nullptr, nullptr, nullptr, 0, &format, D3DPOOL_MANAGED))) return D3DFMT_UNKNOWN;
        return format;
    };
    CHECK(nearest(D3DFMT_R8G8B8) == D3DFMT_X8R8G8B8 && nearest(D3DFMT_A8R8G8B8) == D3DFMT_A8R8G8B8 && nearest(D3DFMT_DXT1) == D3DFMT_DXT1);
    CHECK(nearest(D3DFMT_A8R3G3B2) == D3DFMT_A8R8G8B8 && nearest(D3DFMT_R3G3B2) != D3DFMT_R8G8B8 && nearest(D3DFMT_UNKNOWN) == D3DFMT_A8R8G8B8);
    CHECK(nearest(D3DFORMAT(0x12345678)) == D3DFMT_UNKNOWN);

    UINT width = 1920, height = 1080, levels = 0;
    OK(D3DXCheckTextureRequirements(rig.device, &width, &height, &levels, 0, nullptr, D3DPOOL_MANAGED));
    CHECK(width == 1920 && height == 1080 && levels == 11);
    width = 0, height = 3, levels = 9;
    OK(D3DXCheckTextureRequirements(rig.device, &width, &height, &levels, 0, nullptr, D3DPOOL_MANAGED));
    CHECK(width == 1 && height == 3 && levels == 2);
    width = height = D3DX_DEFAULT, levels = D3DX_DEFAULT;
    OK(D3DXCheckTextureRequirements(rig.device, &width, &height, &levels, 0, nullptr, D3DPOOL_MANAGED));
    CHECK(width == 256 && height == 256 && levels == 9);
    width = 64, height = D3DX_DEFAULT;
    OK(D3DXCheckTextureRequirements(rig.device, &width, &height, nullptr, 0, nullptr, D3DPOOL_MANAGED));
    CHECK(width == 64 && height == 64);
    width = 1000000, height = 5;
    D3DFORMAT packed = D3DFMT_DXT5;
    OK(D3DXCheckTextureRequirements(rig.device, &width, &height, nullptr, 0, &packed, D3DPOOL_MANAGED));
    CHECK(width == 16384 && height == 8 && packed == D3DFMT_DXT5);
    CHECK(D3DXCheckTextureRequirements(nullptr, &width, &height, nullptr, 0, nullptr, D3DPOOL_MANAGED) == D3DERR_INVALIDCALL);
    UINT edge = 5, chain = 0;
    OK(D3DXCheckCubeTextureRequirements(rig.device, &edge, &chain, 0, nullptr, D3DPOOL_MANAGED));
    CHECK(edge >= 5 && chain >= 3);
    UINT deep = 0;
    width = 8, height = 4, levels = 0;
    OK(D3DXCheckVolumeTextureRequirements(rig.device, &width, &height, &deep, &levels, 0, nullptr, D3DPOOL_MANAGED));
    CHECK(width == 8 && height == 4 && deep == 1 && levels == 4);

    /* A wallpaper from a JPEG, as Ogre makes it: 24 bits, no power of two, six levels. */
    IDirect3DTexture9 *texture = nullptr;
    OK(D3DXCreateTexture(rig.device, 1920, 1080, 6, 0, D3DFMT_R8G8B8, D3DPOOL_MANAGED, &texture));
    D3DSURFACE_DESC desc = {};
    CHECK(texture && texture->GetLevelCount() == 6 && SUCCEEDED(texture->GetLevelDesc(0, &desc)) && desc.Format == D3DFMT_X8R8G8B8 && desc.Width == 1920);
    if (texture) texture->Release();
    OK(D3DXCreateTexture(rig.device, 32, 32, 6, D3DUSAGE_AUTOGENMIPMAP, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &texture)); /* the card makes the levels */
    if (texture) texture->Release();
    CHECK(D3DXCreateTexture(rig.device, 4, 4, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, nullptr) == D3DERR_INVALIDCALL);
}

const Case image_cases[] = {{"d3dx_formats", d3dx_formats}, {"d3dx_jpeg", d3dx_jpeg}, {"d3dx_scale", d3dx_scale}, {"d3dx_requirements", d3dx_requirements}, {"d3dx_surfaces", d3dx_surfaces},
                            {"d3dx_errors", d3dx_errors}, {"cube_pictures", cube_pictures}, {nullptr, nullptr}};
