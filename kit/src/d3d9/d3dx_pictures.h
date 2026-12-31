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
    UINT depth = 1; /* slices of a volume; a cube stores each face as its own level */
};

/* An image file, taken apart. Cube levels are face-major: levels[face * MipLevels + level]. */
struct File {
    D3DXIMAGE_INFO info = {};
    std::vector<BYTE> storage;
    std::vector<Memory> levels;
    PALETTEENTRY palette[256] = {};
    bool palette_has_alpha = false;
    UINT faces = 1;
    bool cube = false;
    bool volume = false;
};

/* d3dx_pixels.cpp. format_size gives 0 for a format it cannot read. */
size_t format_size(D3DFORMAT format); /* bytes per pixel, or per 4 by 4 block */
bool is_compressed(D3DFORMAT format);
bool has_alpha(D3DFORMAT format);
size_t row_size(D3DFORMAT format, UINT width);
UINT row_count(D3DFORMAT format, UINT height);
Picture decode(const Memory &memory);
void encode(const Picture &picture, D3DFORMAT format, BYTE *bits, size_t pitch);
void encode_palette(const Picture &picture, const PALETTEENTRY *palette, BYTE *bits, size_t pitch);

/* d3dx_files.cpp. With contents false only info is filled in. */
bool read_file(const void *data, size_t size, File &file, bool contents);
bool dds_pixels(D3DFORMAT format, UINT (&out)[7]); /* flags, letters, bits and four masks, as a .dds file has them */

/* One level of a texture, a face of a cube or a volume, without gaps between its rows. */
struct Piece {
    D3DFORMAT format = D3DFMT_UNKNOWN;
    UINT width = 0, height = 0, depth = 1;
    const PALETTEENTRY *palette = nullptr;
    std::vector<BYTE> bytes;
    Picture slice(UINT z) const
    {
        const size_t pitch = row_size(format, width);
        return decode({format, width, height, pitch, bytes.data() + z * pitch * row_count(format, height), palette});
    }
};

/* d3dx_write.cpp */
bool write_dds(const std::vector<Piece> &levels, UINT faces, bool volume, std::vector<BYTE> &out); /* the levels of one face after the other */
bool write_picture(const Picture &picture, D3DXIMAGE_FILEFORMAT format, std::vector<BYTE> &out); /* the other formats that D3DX writes */

/* d3dx_save.cpp */
HRESULT take(IDirect3DSurface9 *surface, const PALETTEENTRY *palette, const RECT *rect, Piece &out);
HRESULT take(IDirect3DVolume9 *volume, const PALETTEENTRY *palette, const D3DBOX *box, Piece &out);

/* d3dx_filter.cpp. filter is a D3DX_FILTER_ value. */
Picture resize(const Picture &source, UINT width, UINT height, DWORD filter);
void apply_color_key(Picture &picture, D3DCOLOR key);

/* d3dx_texture.cpp helpers shared with the cube, volume and save code. */
HRESULT load_surface(IDirect3DSurface9 *target, const RECT *target_rect, const Memory &source,
                     const RECT *source_rect, DWORD filter, D3DCOLOR key, const PALETTEENTRY *target_palette);
D3DFORMAT texture_format(const File &file, D3DCOLOR key);
bool device_has(IDirect3DDevice9 *device, D3DFORMAT format, DWORD usage,
                D3DRESOURCETYPE type = D3DRTYPE_TEXTURE);
UINT side(UINT asked, UINT in_file);

}

#endif
