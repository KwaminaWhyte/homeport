/* The D3DX texture functions. Written for the kit from Microsoft's public D3DX reference.
 * D3DX_FILTER_DITHER is accepted and ignored: colours are rounded to the nearest the format has. */
#include "d3dx_pictures.h"
#include "d3dx_extra.h"

#include <algorithm>
#include <cstring>

using namespace d3dx;

namespace d3dx {

template <class T> struct Held { /* releases what it holds */
    T *object = nullptr;
    ~Held() { if (object) object->Release(); }
    T *operator->() const { return object; }
};

enum { DEFAULT_FILTER = D3DX_FILTER_TRIANGLE | D3DX_FILTER_DITHER, SUBFILTER = 7 };

bool good_filter(DWORD filter) { return (filter & SUBFILTER) >= D3DX_FILTER_NONE && (filter & SUBFILTER) <= D3DX_FILTER_BOX; }

RECT whole(UINT width, UINT height) { return {0, 0, LONG(width), LONG(height)}; }

bool good_rect(const RECT &r, UINT width, UINT height)
{
    return r.left >= 0 && r.top >= 0 && r.left < r.right && r.top < r.bottom && r.right <= LONG(width) && r.bottom <= LONG(height);
}

/* A part of a compressed picture must begin at a block and end at one or at the edge. */
bool on_blocks(const RECT &r, UINT width, UINT height)
{
    return !(r.left % 4) && !(r.top % 4) && (!(r.right % 4) || r.right == LONG(width)) && (!(r.bottom % 4) || r.bottom == LONG(height));
}

/* A plain system memory copy of a surface that cannot be locked. */
HRESULT stand_in(IDirect3DSurface9 *surface, const D3DSURFACE_DESC &desc, Held<IDirect3DDevice9> &device, Held<IDirect3DSurface9> &copy)
{
    HRESULT hr = surface->GetDevice(&device.object);
    return FAILED(hr) ? hr : device->CreateOffscreenPlainSurface(desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM, &copy.object, nullptr);
}

HRESULT load_surface(IDirect3DSurface9 *target, const RECT *target_rect, const Memory &source, const RECT *source_rect,
                     DWORD filter, D3DCOLOR key, const PALETTEENTRY *target_palette)
{
    D3DSURFACE_DESC desc;
    HRESULT hr = target->GetDesc(&desc);
    if (FAILED(hr)) return hr;
    if (filter == D3DX_DEFAULT) filter = DEFAULT_FILTER;
    RECT to = target_rect ? *target_rect : whole(desc.Width, desc.Height);
    RECT from = source_rect ? *source_rect : whole(source.width, source.height);
    if (!good_filter(filter) || !good_rect(to, desc.Width, desc.Height) || !good_rect(from, source.width, source.height)
        || !format_size(desc.Format) || !format_size(source.format)
        || (desc.Format == D3DFMT_P8 && !target_palette)
        || (is_compressed(desc.Format) && !on_blocks(to, desc.Width, desc.Height)))
        return D3DERR_INVALIDCALL;
    UINT width = UINT(to.right - to.left), height = UINT(to.bottom - to.top);

    D3DLOCKED_RECT locked;
    Held<IDirect3DDevice9> device;
    Held<IDirect3DSurface9> copy;
    IDirect3DSurface9 *written = target;
    if (FAILED(target->LockRect(&locked, &to, 0))) {
        if (FAILED(hr = stand_in(target, desc, device, copy))) return hr;
        if (FAILED(hr = copy->LockRect(&locked, &to, 0))) return hr;
        written = copy.object;
    }

    bool same_size = from.right - from.left == LONG(width) && from.bottom - from.top == LONG(height);
    bool whole_blocks = !is_compressed(source.format) || on_blocks(from, source.width, source.height);
    if (source.format == desc.Format && same_size && whole_blocks && !key && desc.Format != D3DFMT_P8) {
        const BYTE *in = source.bits + row_count(source.format, UINT(from.top)) * source.pitch + row_size(source.format, UINT(from.left));
        for (UINT y = 0; y < row_count(desc.Format, height); ++y)
            std::memcpy(static_cast<BYTE *>(locked.pBits) + ptrdiff_t(y) * locked.Pitch, in + y * source.pitch, row_size(desc.Format, width));
    } else {
        Picture part = decode(source);
        if (from.right - from.left != LONG(source.width) || from.bottom - from.top != LONG(source.height)) {
            Picture all = std::move(part);
            part = Picture(UINT(from.right - from.left), UINT(from.bottom - from.top));
            for (UINT y = 0; y < part.height; ++y)
                std::copy_n(&all.pixels[size_t(UINT(from.top) + y) * all.width + UINT(from.left)], part.width, &part.pixels[size_t(y) * part.width]);
        }
        apply_color_key(part, key);
        Picture resized = resize(part, width, height, filter);
        if (desc.Format == D3DFMT_P8)
            encode_palette(resized, target_palette, static_cast<BYTE *>(locked.pBits), size_t(locked.Pitch));
        else
            encode(resized, desc.Format, static_cast<BYTE *>(locked.pBits), size_t(locked.Pitch));
    }
    written->UnlockRect();
    POINT corner = {to.left, to.top};
    return written == target ? D3D_OK : device->UpdateSurface(copy.object, &to, target, &corner);
}

/* The format for a texture when the game leaves the choice to the file. */
D3DFORMAT texture_format(const File &file, D3DCOLOR key)
{
    D3DFORMAT format = file.levels[0].format;
    if (format == D3DFMT_R8G8B8) format = D3DFMT_X8R8G8B8;
    if (format == D3DFMT_P8) format = file.palette_has_alpha ? D3DFMT_A8R8G8B8 : D3DFMT_X8R8G8B8;
    if (is_compressed(format) && (file.info.Width % 4 || file.info.Height % 4)) format = D3DFMT_A8R8G8B8;
    /* A colour key is replaced with transparent black, so there must be somewhere to put the transparency. */
    if (!key || has_alpha(format)) return format;
    switch (format) {
    case D3DFMT_R5G6B5:
    case D3DFMT_X1R5G5B5: return D3DFMT_A1R5G5B5;
    case D3DFMT_X4R4G4B4: return D3DFMT_A4R4G4B4;
    case D3DFMT_L8: return D3DFMT_A8L8;
    default: return D3DFMT_A8R8G8B8;
    }
}

bool device_has(IDirect3DDevice9 *device, D3DFORMAT format, DWORD usage, D3DRESOURCETYPE type)
{
    Held<IDirect3D9> d3d;
    D3DDEVICE_CREATION_PARAMETERS made;
    D3DDISPLAYMODE mode;
    if (FAILED(device->GetDirect3D(&d3d.object)) || FAILED(device->GetCreationParameters(&made)) || FAILED(d3d->GetAdapterDisplayMode(made.AdapterOrdinal, &mode)))
        return false;
    return SUCCEEDED(d3d->CheckDeviceFormat(made.AdapterOrdinal, made.DeviceType, mode.Format, usage & ~DWORD(D3DUSAGE_AUTOGENMIPMAP), type, format));
}

UINT side(UINT asked, UINT in_file)
{
    if (asked == D3DX_DEFAULT_NONPOW2 || asked == D3DX_FROM_FILE) return in_file;
    if (asked && asked != D3DX_DEFAULT) return asked;
    UINT power = 1;
    while (power < in_file) power *= 2;
    return power;
}

}

HRESULT WINAPI D3DXGetImageInfoFromFileInMemory(LPCVOID data, UINT size, D3DXIMAGE_INFO *info)
{
    if (!data || !size) return D3DERR_INVALIDCALL;
    File file;
    if (!read_file(data, size, file, false)) return D3DXERR_INVALIDDATA;
    if (info) *info = file.info;
    return D3D_OK;
}

HRESULT WINAPI D3DXLoadSurfaceFromMemory(LPDIRECT3DSURFACE9 target, const PALETTEENTRY *target_palette, const RECT *target_rect,
                                         LPCVOID memory, D3DFORMAT format, UINT pitch, const PALETTEENTRY *palette,
                                         const RECT *source_rect, DWORD filter, D3DCOLOR color_key)
{
    if (!target || !memory || !source_rect || source_rect->right <= 0 || source_rect->bottom <= 0
        || !format_size(format) || pitch < row_size(format, UINT(source_rect->right)))
        return D3DERR_INVALIDCALL;
    return load_surface(target, target_rect, {format, UINT(source_rect->right), UINT(source_rect->bottom), pitch, static_cast<const BYTE *>(memory), palette},
                source_rect, filter, color_key, target_palette);
}

HRESULT WINAPI D3DXLoadSurfaceFromFileInMemory(LPDIRECT3DSURFACE9 target, const PALETTEENTRY *target_palette,
                                               const RECT *target_rect, LPCVOID data, UINT size, const RECT *source_rect,
                                               DWORD filter, D3DCOLOR color_key, D3DXIMAGE_INFO *info)
{
    if (!target || !data || !size) return D3DERR_INVALIDCALL;
    File file;
    if (!read_file(data, size, file, true)) return D3DXERR_INVALIDDATA;
    if (file.cube || file.volume) return D3DXERR_INVALIDDATA;
    if (info) *info = file.info;
    return load_surface(target, target_rect, file.levels[0], source_rect, filter, color_key, target_palette);
}

HRESULT WINAPI D3DXLoadSurfaceFromSurface(LPDIRECT3DSURFACE9 target, const PALETTEENTRY *target_palette,
                                          const RECT *target_rect, LPDIRECT3DSURFACE9 source,
                                          const PALETTEENTRY *source_palette, const RECT *source_rect, DWORD filter, D3DCOLOR color_key)
{
    if (!target || !source) return D3DERR_INVALIDCALL;
    D3DSURFACE_DESC desc;
    D3DLOCKED_RECT locked;
    Held<IDirect3DDevice9> device;
    Held<IDirect3DSurface9> copy;
    HRESULT hr = source->GetDesc(&desc);
    if (FAILED(hr)) return hr;
    IDirect3DSurface9 *read = source;
    if (FAILED(source->LockRect(&locked, nullptr, D3DLOCK_READONLY))) {
        if (FAILED(hr = stand_in(source, desc, device, copy)) || FAILED(hr = device->GetRenderTargetData(source, copy.object))) return hr;
        if (FAILED(hr = copy->LockRect(&locked, nullptr, D3DLOCK_READONLY))) return hr;
        read = copy.object;
    }
    hr = load_surface(target, target_rect, {desc.Format, desc.Width, desc.Height, size_t(locked.Pitch), static_cast<const BYTE *>(locked.pBits), source_palette},
              source_rect, filter, color_key, target_palette);
    read->UnlockRect();
    return hr;
}

HRESULT WINAPI D3DXFilterTexture(LPDIRECT3DBASETEXTURE9 base, const PALETTEENTRY *palette, UINT source_level, DWORD filter)
{
    if (!base) return D3DERR_INVALIDCALL;
    if (base->GetType() == D3DRTYPE_CUBETEXTURE)
        return D3DXFilterCubeTexture(static_cast<IDirect3DCubeTexture9 *>(base), palette, source_level, filter);
    if (base->GetType() == D3DRTYPE_VOLUMETEXTURE)
        return D3DXFilterVolumeTexture(static_cast<IDirect3DVolumeTexture9 *>(base), palette, source_level, filter);
    if (base->GetType() != D3DRTYPE_TEXTURE) return D3DERR_INVALIDCALL;
    IDirect3DTexture9 *texture = static_cast<IDirect3DTexture9 *>(base);
    if (source_level == D3DX_DEFAULT) source_level = 0;
    if (source_level >= texture->GetLevelCount()) return D3DERR_INVALIDCALL;
    if (filter == D3DX_DEFAULT) filter = D3DX_FILTER_BOX;
    HRESULT hr = D3D_OK;
    for (UINT i = source_level + 1; i < texture->GetLevelCount() && SUCCEEDED(hr); ++i) {
        Held<IDirect3DSurface9> larger, smaller;
        if (FAILED(hr = texture->GetSurfaceLevel(i - 1, &larger.object)) || FAILED(hr = texture->GetSurfaceLevel(i, &smaller.object))) break;
        hr = D3DXLoadSurfaceFromSurface(smaller.object, nullptr, nullptr, larger.object, palette, nullptr, filter, 0);
    }
    return hr;
}

HRESULT WINAPI D3DXCreateTextureFromFileInMemory(LPDIRECT3DDEVICE9 device, LPCVOID data, UINT size, LPDIRECT3DTEXTURE9 *texture)
{
    return D3DXCreateTextureFromFileInMemoryEx(device, data, size, D3DX_DEFAULT, D3DX_DEFAULT, D3DX_DEFAULT, 0, D3DFMT_UNKNOWN,
                                               D3DPOOL_MANAGED, D3DX_DEFAULT, D3DX_DEFAULT, 0, nullptr, nullptr, texture);
}

HRESULT WINAPI D3DXCreateTextureFromFileInMemoryEx(LPDIRECT3DDEVICE9 device, LPCVOID data, UINT size, UINT width, UINT height, UINT levels,
                                                   DWORD usage, D3DFORMAT format, D3DPOOL pool, DWORD filter, DWORD mip_filter,
                                                   D3DCOLOR color_key, D3DXIMAGE_INFO *info, PALETTEENTRY *palette, LPDIRECT3DTEXTURE9 *texture)
{
    if (!device || !data || !size || !texture) return D3DERR_INVALIDCALL;
    *texture = nullptr;
    File file;
    if (!read_file(data, size, file, true)) return D3DXERR_INVALIDDATA;
    if (file.cube || file.volume) return D3DXERR_INVALIDDATA;

    UINT skip = mip_filter == D3DX_DEFAULT ? 0 : mip_filter >> D3DX_SKIP_DDS_MIP_LEVELS_SHIFT & D3DX_SKIP_DDS_MIP_LEVELS_MASK;
    skip = std::min(skip, UINT(file.levels.size()) - 1);
    file.levels.erase(file.levels.begin(), file.levels.begin() + skip);
    if (filter == D3DX_DEFAULT) filter = DEFAULT_FILTER;
    if (mip_filter == D3DX_DEFAULT) mip_filter = D3DX_FILTER_BOX;

    width = side(width, file.levels[0].width), height = side(height, file.levels[0].height);
    UINT most = 1; /* a longer chain than there can be is cut, however many levels were asked for */
    while (std::max(width, height) >> most) ++most;
    if (levels == D3DX_FROM_FILE) levels = UINT(file.levels.size());
    if (!levels || levels > most) levels = most;
    if (format == D3DFMT_UNKNOWN || format == D3DFMT_FROM_FILE) format = texture_format(file, color_key);
    if ((is_compressed(format) && (width % 4 || height % 4)) || !device_has(device, format, usage))
        format = has_alpha(format) ? D3DFMT_A8R8G8B8 : D3DFMT_X8R8G8B8;

    /* Memory of the card's own is filled from a copy in system memory. */
    bool own_levels = usage & D3DUSAGE_AUTOGENMIPMAP, staged = pool == D3DPOOL_DEFAULT && !(usage & D3DUSAGE_DYNAMIC);
    Held<IDirect3DTexture9> result, filled;
    HRESULT hr = device->CreateTexture(width, height, own_levels ? 0 : levels, usage, format, pool, &result.object, nullptr);
    if (FAILED(hr)) return hr;
    if (staged && FAILED(hr = device->CreateTexture(width, height, own_levels ? 1 : levels, 0, format, D3DPOOL_SYSTEMMEM, &filled.object, nullptr))) return hr;
    IDirect3DTexture9 *target = staged ? filled.object : result.object;

    UINT loaded = 0;
    for (; loaded < target->GetLevelCount() && loaded < file.levels.size(); ++loaded) {
        Held<IDirect3DSurface9> surface;
        if (FAILED(hr = target->GetSurfaceLevel(loaded, &surface.object))) return hr;
        if (FAILED(hr = load_surface(surface.object, nullptr, file.levels[loaded], nullptr, filter, color_key, nullptr))) return hr;
    }
    if ((mip_filter & SUBFILTER) != D3DX_FILTER_NONE && FAILED(hr = D3DXFilterTexture(target, nullptr, loaded - 1, mip_filter & 0x3ffffff))) return hr;
    if (staged && FAILED(hr = device->UpdateTexture(target, result.object))) return hr;

    if (info) *info = file.info;
    if (palette) std::memcpy(palette, file.palette, sizeof file.palette);
    *texture = result.object;
    result.object = nullptr;
    return D3D_OK;
}

BOOL WINAPI D3DXCheckVersion(UINT d3dsdk, UINT d3dxsdk)
{
    return d3dsdk == D3D_SDK_VERSION && d3dxsdk == D3DX_SDK_VERSION;
}
