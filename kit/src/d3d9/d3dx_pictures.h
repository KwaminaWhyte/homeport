/* Pictures for the D3DX functions. Written for the kit from Microsoft's D3DX and file format documentation. */
#ifndef KIT_D3DX_PICTURES_H
#define KIT_D3DX_PICTURES_H

#include <d3dx9.h>

#include <vector>

namespace d3dx {

struct Pixel {
    float r, g, b, a;
};

struct Picture {
    UINT width = 0, height = 0;
    std::vector<Pixel> pixels;
    Picture() = default;
    Picture(UINT w, UINT h) : width(w), height(h), pixels(size_t(w) * h) {}
};

/* Pixels in memory, in one of Direct3D's formats. */
struct Memory {
    D3DFORMAT format = D3DFMT_UNKNOWN;
    UINT width = 0, height = 0;
    size_t pitch = 0; /* of a row of blocks when compressed */
    const BYTE *bits = nullptr;
    const PALETTEENTRY *palette = nullptr;
};

/* An image file, taken apart. */
struct File {
    D3DXIMAGE_INFO info = {};
    std::vector<BYTE> storage;
    std::vector<Memory> levels;
    PALETTEENTRY palette[256] = {};
    bool palette_has_alpha = false;
};

/* d3dx_pixels.cpp. format_size gives 0 for a format it cannot read. */
size_t format_size(D3DFORMAT format); /* bytes per pixel, or per 4 by 4 block */
bool is_compressed(D3DFORMAT format);
bool has_alpha(D3DFORMAT format);
size_t row_size(D3DFORMAT format, UINT width);
UINT row_count(D3DFORMAT format, UINT height);
Picture decode(const Memory &memory);
void encode(const Picture &picture, D3DFORMAT format, BYTE *bits, size_t pitch);

/* d3dx_files.cpp. With contents false only info is filled in. */
bool read_file(const void *data, size_t size, File &file, bool contents);

/* d3dx_filter.cpp. filter is a D3DX_FILTER_ value. */
Picture resize(const Picture &source, UINT width, UINT height, DWORD filter);
void apply_color_key(Picture &picture, D3DCOLOR key);

}

#endif
