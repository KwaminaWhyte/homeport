/* D3DX 9 cube texture loading and filtering for the kit. */
#include "d3dx_extra.h"
#include "d3dx_pictures.h"

#include <algorithm>
#include <cstring>

using namespace d3dx;

namespace {

template <class T> struct Held {
    T *object = nullptr;
    ~Held() { if (object) object->Release(); }
    T *operator->() const { return object; }
};

UINT mip_levels(UINT size, UINT asked, UINT from_file)
{
    UINT most = 1;
    while (std::max(size, 1u) >> most) ++most;
    if (asked == D3DX_FROM_FILE) return std::min(std::max(from_file, 1u), most);
    if (!asked || asked == D3DX_DEFAULT || asked > most) return most;
    return asked;
}

}

HRESULT WINAPI D3DXCreateCubeTextureFromFileInMemoryEx(LPDIRECT3DDEVICE9 device, LPCVOID data, UINT size, UINT edge,
                                                       UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool,
                                                       DWORD filter, DWORD mip_filter, D3DCOLOR color_key,
                                                       D3DXIMAGE_INFO *info, PALETTEENTRY *palette,
                                                       LPDIRECT3DCUBETEXTURE9 *texture)
{
    if (!device || !data || !size || !texture) return D3DERR_INVALIDCALL;
    *texture = nullptr;
    File file;
    if (!read_file(data, size, file, true) || !file.cube) return D3DXERR_INVALIDDATA;

    UINT skip = mip_filter == D3DX_DEFAULT ? 0 : mip_filter >> D3DX_SKIP_DDS_MIP_LEVELS_SHIFT & D3DX_SKIP_DDS_MIP_LEVELS_MASK;
    UINT source_mips = file.info.MipLevels;
    skip = std::min(skip, source_mips - 1);
    if (filter == D3DX_DEFAULT) filter = D3DX_FILTER_TRIANGLE | D3DX_FILTER_DITHER;
    if (mip_filter == D3DX_DEFAULT) mip_filter = D3DX_FILTER_BOX;
    if ((filter & 7) < D3DX_FILTER_NONE || (filter & 7) > D3DX_FILTER_BOX) return D3DERR_INVALIDCALL;

    UINT side_px = side(edge, file.levels[skip].width);
    if (!side_px) return D3DERR_INVALIDCALL;
    UINT want_levels = mip_levels(side_px, levels, source_mips - skip);
    if (format == D3DFMT_UNKNOWN || format == D3DFMT_FROM_FILE) format = texture_format(file, color_key);
    if (format == D3DFMT_P8) format = file.palette_has_alpha ? D3DFMT_A8R8G8B8 : D3DFMT_X8R8G8B8;
    if ((is_compressed(format) && side_px % 4) || !device_has(device, format, usage, D3DRTYPE_CUBETEXTURE))
        format = has_alpha(format) ? D3DFMT_A8R8G8B8 : D3DFMT_X8R8G8B8;

    bool own_levels = (usage & D3DUSAGE_AUTOGENMIPMAP) != 0, staged = pool == D3DPOOL_DEFAULT && !(usage & D3DUSAGE_DYNAMIC);
    Held<IDirect3DCubeTexture9> result, filled;
    HRESULT hr = device->CreateCubeTexture(side_px, own_levels ? 0 : want_levels, usage, format, pool, &result.object, nullptr);
    if (FAILED(hr)) return hr;
    if (staged && FAILED(hr = device->CreateCubeTexture(side_px, own_levels ? 1 : want_levels, 0, format, D3DPOOL_SYSTEMMEM, &filled.object, nullptr)))
        return hr;
    IDirect3DCubeTexture9 *target = staged ? filled.object : result.object;

    UINT loaded = 0;
    for (; loaded < target->GetLevelCount() && loaded < want_levels && loaded < source_mips - skip; ++loaded) {
        for (UINT face = 0; face < 6; ++face) {
            Held<IDirect3DSurface9> surface;
            if (FAILED(hr = target->GetCubeMapSurface(static_cast<D3DCUBEMAP_FACES>(face), loaded, &surface.object))) return hr;
            const Memory &source = file.levels[face * source_mips + skip + loaded];
            if (FAILED(hr = load_surface(surface.object, nullptr, source, nullptr, filter, color_key, nullptr))) return hr;
        }
    }
    if (loaded == 0) return D3DERR_INVALIDCALL;
    if ((mip_filter & 7) != D3DX_FILTER_NONE && loaded < target->GetLevelCount() &&
        FAILED(hr = D3DXFilterCubeTexture(target, nullptr, loaded - 1, mip_filter & 0x3ffffff)))
        return hr;
    if (staged && FAILED(hr = device->UpdateTexture(target, result.object))) return hr;

    if (info) *info = file.info;
    if (palette) std::memcpy(palette, file.palette, sizeof file.palette);
    *texture = result.object;
    result.object = nullptr;
    return D3D_OK;
}

HRESULT WINAPI D3DXCreateCubeTextureFromFileInMemory(LPDIRECT3DDEVICE9 device, LPCVOID data, UINT size,
                                                     LPDIRECT3DCUBETEXTURE9 *texture)
{
    return D3DXCreateCubeTextureFromFileInMemoryEx(device, data, size, D3DX_DEFAULT, D3DX_DEFAULT, 0, D3DFMT_UNKNOWN,
                                                   D3DPOOL_MANAGED, D3DX_DEFAULT, D3DX_DEFAULT, 0, nullptr, nullptr, texture);
}

HRESULT WINAPI D3DXFilterCubeTexture(LPDIRECT3DCUBETEXTURE9 cube, const PALETTEENTRY *palette, UINT source_level,
                                     DWORD filter)
{
    if (!cube || cube->GetType() != D3DRTYPE_CUBETEXTURE) return D3DERR_INVALIDCALL;
    if (source_level == D3DX_DEFAULT) source_level = 0;
    UINT levels = cube->GetLevelCount();
    if (source_level >= levels) return D3DERR_INVALIDCALL;
    if (filter == D3DX_DEFAULT) filter = D3DX_FILTER_BOX;
    HRESULT hr = D3D_OK;
    for (UINT face = 0; face < 6 && SUCCEEDED(hr); ++face) {
        for (UINT level = source_level + 1; level < levels && SUCCEEDED(hr); ++level) {
            Held<IDirect3DSurface9> larger, smaller;
            hr = cube->GetCubeMapSurface(static_cast<D3DCUBEMAP_FACES>(face), level - 1, &larger.object);
            if (SUCCEEDED(hr)) hr = cube->GetCubeMapSurface(static_cast<D3DCUBEMAP_FACES>(face), level, &smaller.object);
            if (SUCCEEDED(hr)) hr = D3DXLoadSurfaceFromSurface(smaller.object, palette, nullptr, larger.object, palette, nullptr, filter, 0);
        }
    }
    return hr;
}
