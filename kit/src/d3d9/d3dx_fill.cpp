/* D3DX 9: textures filled by a function of the program, one dot after the other. */
#include "d3dx_extra.h"
#include "d3dx_fill.h"
#include "d3dx_pictures.h"

#include <algorithm>
#include <vector>

using namespace d3dx;

namespace {

template <class T> struct Held {
    T *object = nullptr;
    ~Held() { if (object) object->Release(); }
};

/* Dots of a level as the function gives them, then into the level's own format. Red, green, blue and alpha are its x, y, z and w. */
HRESULT put(IDirect3DSurface9 *surface, const std::vector<Pixel> &dots, UINT width, UINT height)
{
    const Memory memory = {D3DFMT_A32B32G32R32F, width, height, size_t(width) * sizeof(Pixel), reinterpret_cast<const BYTE *>(dots.data()), nullptr};
    return load_surface(surface, nullptr, memory, nullptr, D3DX_FILTER_NONE, 0, nullptr);
}

}

HRESULT kit_d3dx_fill(IDirect3DBaseTexture9 *base, D3DRESOURCETYPE type, KitD3dxFill fill, void *user)
{
    if (!base || !fill || base->GetType() != type) return D3DERR_INVALIDCALL;
    HRESULT hr = D3D_OK;
    std::vector<Pixel> dots;
    for (UINT level = 0; level < base->GetLevelCount(); ++level) {
        if (type == D3DRTYPE_VOLUMETEXTURE) {
            Held<IDirect3DVolume9> volume;
            D3DVOLUME_DESC desc;
            if (FAILED(hr = static_cast<IDirect3DVolumeTexture9 *>(base)->GetVolumeLevel(level, &volume.object)) || FAILED(hr = volume.object->GetDesc(&desc))) return hr;
            const float size[3] = {1.f / float(desc.Width), 1.f / float(desc.Height), 1.f / float(desc.Depth)};
            dots.resize(size_t(desc.Width) * desc.Height * desc.Depth);
            Pixel *out = dots.data();
            for (UINT z = 0; z < desc.Depth; ++z)
                for (UINT y = 0; y < desc.Height; ++y)
                    for (UINT x = 0; x < desc.Width; ++x) {
                        const float at[3] = {(float(x) + 0.5f) * size[0], (float(y) + 0.5f) * size[1], (float(z) + 0.5f) * size[2]};
                        fill(user, &out++->r, at, size, 3);
                    }
            const D3DBOX all = {0, 0, desc.Width, desc.Height, 0, desc.Depth};
            const UINT row = desc.Width * UINT(sizeof(Pixel));
            hr = D3DXLoadVolumeFromMemory(volume.object, nullptr, nullptr, dots.data(), D3DFMT_A32B32G32R32F, row, row * desc.Height, nullptr, &all, D3DX_FILTER_NONE, 0);
            if (FAILED(hr)) return hr;
            continue;
        }
        const bool cube = type == D3DRTYPE_CUBETEXTURE;
        for (UINT face = 0; face < (cube ? 6u : 1u); ++face) {
            Held<IDirect3DSurface9> surface;
            D3DSURFACE_DESC desc;
            hr = cube ? static_cast<IDirect3DCubeTexture9 *>(base)->GetCubeMapSurface(D3DCUBEMAP_FACES(face), level, &surface.object)
                      : static_cast<IDirect3DTexture9 *>(base)->GetSurfaceLevel(level, &surface.object);
            if (FAILED(hr) || FAILED(hr = surface.object->GetDesc(&desc))) return hr;
            const float width = 1.f / float(desc.Width), height = 1.f / float(desc.Height);
            dots.resize(size_t(desc.Width) * desc.Height);
            Pixel *out = dots.data();
            for (UINT y = 0; y < desc.Height; ++y)
                for (UINT x = 0; x < desc.Width; ++x) {
                    const float u = (float(x) + 0.5f) * width, v = (float(y) + 0.5f) * height;
                    if (cube) {
                        float at[3];
                        kit_d3dx_cube_direction(face, u * 2 - 1, v * 2 - 1, at);
                        const float size[3] = {2 * width, 2 * width, 2 * width};
                        fill(user, &out++->r, at, size, 3);
                    } else {
                        const float at[3] = {u, v, 0}, size[3] = {width, height, 0};
                        fill(user, &out++->r, at, size, 2);
                    }
                }
            if (FAILED(hr = put(surface.object, dots, desc.Width, desc.Height))) return hr;
        }
    }
    return hr;
}

/* The faces of a cube as Direct3D lays them out: to the right and down in the picture of each. */
void kit_d3dx_cube_direction(UINT face, float right, float down, float (&out)[3])
{
    const float all[6][3] = {{1, -down, -right}, {-1, -down, right}, {right, 1, down}, {right, -1, -down}, {right, -down, 1}, {-right, -down, -1}};
    std::copy_n(all[face], 3, out);
}

namespace {

template <class Function, class Vector> struct Native {
    Function function;
    void *data;
    static void call(void *user, float *out, const float *at, const float *size, UINT)
    {
        const Native &self = *static_cast<const Native *>(user);
        self.function(reinterpret_cast<D3DXVECTOR4 *>(out), reinterpret_cast<const Vector *>(at), reinterpret_cast<const Vector *>(size), self.data);
    }
};
template <class Function, class Vector> HRESULT fill_natively(IDirect3DBaseTexture9 *texture, D3DRESOURCETYPE type, Function function, void *data)
{
    Native<Function, Vector> native = {function, data};
    return kit_d3dx_fill(texture, type, function ? native.call : nullptr, &native);
}

}

HRESULT WINAPI D3DXFillTexture(LPDIRECT3DTEXTURE9 texture, LPD3DXFILL2D function, LPVOID data)
{
    return fill_natively<LPD3DXFILL2D, D3DXVECTOR2>(texture, D3DRTYPE_TEXTURE, function, data);
}
HRESULT WINAPI D3DXFillCubeTexture(LPDIRECT3DCUBETEXTURE9 texture, LPD3DXFILL3D function, LPVOID data)
{
    return fill_natively<LPD3DXFILL3D, D3DXVECTOR3>(texture, D3DRTYPE_CUBETEXTURE, function, data);
}
HRESULT WINAPI D3DXFillVolumeTexture(LPDIRECT3DVOLUMETEXTURE9 texture, LPD3DXFILL3D function, LPVOID data)
{
    return fill_natively<LPD3DXFILL3D, D3DXVECTOR3>(texture, D3DRTYPE_VOLUMETEXTURE, function, data);
}
