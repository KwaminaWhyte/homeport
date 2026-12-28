// Direct3D 9 and D3DX for converted games: creation, adapters and the D3DX entry points they import.
#include "bridge_d3d9.h"
#include "hlsl_compile.h"
#include "../kit/src/d3d9/d3dx_math.h"
#include "../kit/src/d3d9/d3dx_extra.h"
#include "bridge_d3d9_d3dx.h"

#include <algorithm>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

extern "C" BOOL WINAPI D3DXCheckVersion(UINT d3dsdk, UINT d3dxsdk);

SAME_LAYOUT(D3DXVECTOR2, 8);
SAME_LAYOUT(D3DXVECTOR3, 12);
SAME_LAYOUT(D3DXVECTOR4, 16);
SAME_LAYOUT(D3DXMATRIX, 64);
SAME_LAYOUT(D3DXQUATERNION, 16);
SAME_LAYOUT(D3DXPLANE, 16);
SAME_LAYOUT(D3DXCOLOR, 16);
SAME_LAYOUT(D3DVIEWPORT9, 24);
SAME_LAYOUT(D3DXIMAGE_INFO, 28);
SAME_LAYOUT(D3DBOX, 24);


namespace {

/* The guest passes these structures by pointer; Direct3D's 32-bit layouts hold no pointers. */
static_assert(sizeof(D3DXIMAGE_INFO) == 28, "guest D3DXIMAGE_INFO layout");
static_assert(sizeof(PALETTEENTRY) == 4, "guest PALETTEENTRY layout");

void bridge_Direct3DCreate9(Cpu *c)
{
    IDirect3D9 *d3d = Direct3DCreate9(argument(c, 0));
    finish(c, wrap_d3d9(d3d, "IDirect3D9"), 1);
}
void bridge_Direct3DCreate9Ex(Cpu *c)
{
    uint32_t out = argument(c, 1);
    IDirect3D9Ex *d3d = nullptr;
    HRESULT hr = Direct3DCreate9Ex(argument(c, 0), out ? &d3d : nullptr);
    if (out) M32(out) = wrap_d3d9(d3d, "IDirect3D9Ex");
    finish(c, static_cast<uint32_t>(hr), 2);
}
void bridge_D3DXCheckVersion(Cpu *c) { finish(c, static_cast<uint32_t>(D3DXCheckVersion(argument(c, 0), argument(c, 1))), 2); }
void bridge_D3DXGetImageInfoFromFileInMemory(Cpu *c)
{
    D3DXIMAGE_INFO info = {};
    uint32_t into = argument(c, 2);
    HRESULT hr = D3DXGetImageInfoFromFileInMemory(pointer<const void>(argument(c, 0)), argument(c, 1), into ? &info : nullptr);
    if (SUCCEEDED(hr) && into) std::memcpy(&M8(into), &info, sizeof info);
    finish(c, static_cast<uint32_t>(hr), 3);
}
void bridge_D3DXCreateTextureFromFileInMemory(Cpu *c)
{
    auto *device = static_cast<IDirect3DDevice9 *>(d3d9_object(argument(c, 0)));
    uint32_t out = argument(c, 3);
    if (out) M32(out) = 0;
    IDirect3DTexture9 *texture = nullptr;
    HRESULT hr = D3DXCreateTextureFromFileInMemory(device, pointer<const void>(argument(c, 1)), argument(c, 2), out ? &texture : nullptr);
    if (out) M32(out) = wrap_d3d9(texture, "IDirect3DTexture9");
    finish(c, static_cast<uint32_t>(hr), 4);
}
void bridge_D3DXLoadSurfaceFromFileInMemory(Cpu *c)
{
    auto *target = static_cast<IDirect3DSurface9 *>(d3d9_object(argument(c, 0)));
    HRESULT hr = D3DXLoadSurfaceFromFileInMemory(target,
        argument(c, 1) ? pointer<PALETTEENTRY>(argument(c, 1)) : nullptr,
        argument(c, 2) ? pointer<RECT>(argument(c, 2)) : nullptr,
        pointer<const void>(argument(c, 3)), argument(c, 4),
        argument(c, 5) ? pointer<RECT>(argument(c, 5)) : nullptr,
        argument(c, 6), argument(c, 7),
        argument(c, 8) ? pointer<D3DXIMAGE_INFO>(argument(c, 8)) : nullptr);
    finish(c, static_cast<uint32_t>(hr), 9);
}
void bridge_D3DXLoadSurfaceFromMemory(Cpu *c)
{
    auto *target = static_cast<IDirect3DSurface9 *>(d3d9_object(argument(c, 0)));
    HRESULT hr = D3DXLoadSurfaceFromMemory(target,
        argument(c, 1) ? pointer<PALETTEENTRY>(argument(c, 1)) : nullptr,
        argument(c, 2) ? pointer<RECT>(argument(c, 2)) : nullptr,
        pointer<const void>(argument(c, 3)), static_cast<D3DFORMAT>(argument(c, 4)), argument(c, 5),
        argument(c, 6) ? pointer<PALETTEENTRY>(argument(c, 6)) : nullptr,
        argument(c, 7) ? pointer<RECT>(argument(c, 7)) : nullptr,
        argument(c, 8), argument(c, 9));
    finish(c, static_cast<uint32_t>(hr), 10);
}
void bridge_D3DXLoadSurfaceFromSurface(Cpu *c)
{
    auto *target = static_cast<IDirect3DSurface9 *>(d3d9_object(argument(c, 0)));
    auto *source = static_cast<IDirect3DSurface9 *>(d3d9_object(argument(c, 3)));
    HRESULT hr = D3DXLoadSurfaceFromSurface(target,
        argument(c, 1) ? pointer<PALETTEENTRY>(argument(c, 1)) : nullptr,
        argument(c, 2) ? pointer<RECT>(argument(c, 2)) : nullptr,
        source,
        argument(c, 4) ? pointer<PALETTEENTRY>(argument(c, 4)) : nullptr,
        argument(c, 5) ? pointer<RECT>(argument(c, 5)) : nullptr,
        argument(c, 6), argument(c, 7));
    finish(c, static_cast<uint32_t>(hr), 8);
}
void bridge_D3DXFilterTexture(Cpu *c)
{
    auto *texture = static_cast<IDirect3DBaseTexture9 *>(d3d9_object(argument(c, 0)));
    HRESULT hr = D3DXFilterTexture(texture,
        argument(c, 1) ? pointer<PALETTEENTRY>(argument(c, 1)) : nullptr,
        argument(c, 2), argument(c, 3));
    finish(c, static_cast<uint32_t>(hr), 4);
}
void bridge_D3DXCreateTextureFromFileInMemoryEx(Cpu *c)
{
    auto *device = static_cast<IDirect3DDevice9 *>(d3d9_object(argument(c, 0)));
    uint32_t out = argument(c, 14);
    if (out) M32(out) = 0;
    IDirect3DTexture9 *texture = nullptr;
    HRESULT hr = E_INVALIDARG;
    if (device && argument(c, 1) && argument(c, 2)) {
        hr = D3DXCreateTextureFromFileInMemoryEx(device, pointer<const void>(argument(c, 1)), argument(c, 2), argument(c, 3),
            argument(c, 4), argument(c, 5), argument(c, 6), static_cast<D3DFORMAT>(argument(c, 7)), static_cast<D3DPOOL>(argument(c, 8)),
            argument(c, 9), argument(c, 10), argument(c, 11), argument(c, 12) ? pointer<D3DXIMAGE_INFO>(argument(c, 12)) : nullptr,
            argument(c, 13) ? pointer<PALETTEENTRY>(argument(c, 13)) : nullptr, out ? &texture : nullptr);
    }
    if (out) M32(out) = wrap_d3d9(texture, "IDirect3DTexture9");
    finish(c, static_cast<uint32_t>(hr), 15);
}

template <bool Wide> void bridge_D3DXGetImageInfoFromFile(Cpu *c)
{
    uint32_t into = argument(c, 1);
    D3DXIMAGE_INFO info = {};
    std::vector<BYTE> bytes;
    HRESULT hr = read_guest_file(argument(c, 0), Wide, bytes)
        ? D3DXGetImageInfoFromFileInMemory(bytes.data(), static_cast<UINT>(bytes.size()), into ? &info : nullptr)
        : D3DXERR_INVALIDDATA;
    if (SUCCEEDED(hr) && into) std::memcpy(&M8(into), &info, sizeof info);
    finish(c, static_cast<uint32_t>(hr), 2);
}

template <bool Wide> void bridge_D3DXCreateTextureFromFile(Cpu *c)
{
    auto *device = static_cast<IDirect3DDevice9 *>(d3d9_object(argument(c, 0)));
    uint32_t out = argument(c, 2);
    if (out) M32(out) = 0;
    if (!device || !out) return finish(c, static_cast<uint32_t>(D3DERR_INVALIDCALL), 3);
    std::vector<BYTE> bytes;
    if (!read_guest_file(argument(c, 1), Wide, bytes)) return finish(c, static_cast<uint32_t>(D3DXERR_INVALIDDATA), 3);
    IDirect3DTexture9 *texture = nullptr;
    HRESULT hr = D3DXCreateTextureFromFileInMemory(device, bytes.data(), static_cast<UINT>(bytes.size()), &texture);
    if (SUCCEEDED(hr)) M32(out) = wrap_d3d9(texture, "IDirect3DTexture9");
    finish(c, static_cast<uint32_t>(hr), 3);
}

template <bool Wide> void bridge_D3DXCreateTextureFromFileEx(Cpu *c)
{
    auto *device = static_cast<IDirect3DDevice9 *>(d3d9_object(argument(c, 0)));
    uint32_t out = argument(c, 13);
    if (out) M32(out) = 0;
    if (!device || !out) return finish(c, static_cast<uint32_t>(D3DERR_INVALIDCALL), 14);
    std::vector<BYTE> bytes;
    if (!read_guest_file(argument(c, 1), Wide, bytes)) return finish(c, static_cast<uint32_t>(D3DXERR_INVALIDDATA), 14);
    uint32_t info_at = argument(c, 11), palette_at = argument(c, 12);
    D3DXIMAGE_INFO info = {};
    PALETTEENTRY palette[256] = {};
    IDirect3DTexture9 *texture = nullptr;
    HRESULT hr = D3DXCreateTextureFromFileInMemoryEx(device, bytes.data(), static_cast<UINT>(bytes.size()),
        argument(c, 2), argument(c, 3), argument(c, 4), argument(c, 5), static_cast<D3DFORMAT>(argument(c, 6)),
        static_cast<D3DPOOL>(argument(c, 7)), argument(c, 8), argument(c, 9), argument(c, 10),
        info_at ? &info : nullptr, palette_at ? palette : nullptr, &texture);
    if (SUCCEEDED(hr)) {
        if (info_at) std::memcpy(&M8(info_at), &info, sizeof info);
        if (palette_at) std::memcpy(&M8(palette_at), palette, sizeof palette);
        M32(out) = wrap_d3d9(texture, "IDirect3DTexture9");
    } else if (texture) {
        texture->Release();
    }
    finish(c, static_cast<uint32_t>(hr), 14);
}

template <bool Wide> void bridge_D3DXLoadSurfaceFromFile(Cpu *c)
{
    auto *target = static_cast<IDirect3DSurface9 *>(d3d9_object(argument(c, 0)));
    if (!target) return finish(c, static_cast<uint32_t>(D3DERR_INVALIDCALL), 8);
    std::vector<BYTE> bytes;
    if (!read_guest_file(argument(c, 3), Wide, bytes)) return finish(c, static_cast<uint32_t>(D3DXERR_INVALIDDATA), 8);
    uint32_t info_at = argument(c, 7);
    D3DXIMAGE_INFO info = {};
    HRESULT hr = D3DXLoadSurfaceFromFileInMemory(target,
        argument(c, 1) ? pointer<PALETTEENTRY>(argument(c, 1)) : nullptr,
        argument(c, 2) ? pointer<RECT>(argument(c, 2)) : nullptr,
        bytes.data(), static_cast<UINT>(bytes.size()),
        argument(c, 4) ? pointer<RECT>(argument(c, 4)) : nullptr,
        argument(c, 5), argument(c, 6),
        info_at ? &info : nullptr);
    if (SUCCEEDED(hr) && info_at) std::memcpy(&M8(info_at), &info, sizeof info);
    finish(c, static_cast<uint32_t>(hr), 8);
}

/* The kit's texture loaders cover 2D images; these wrappers create an empty resource on the device. */
void bridge_D3DXCreateTexture(Cpu *c)
{
    auto *device = static_cast<IDirect3DDevice9 *>(d3d9_object(argument(c, 0)));
    uint32_t out = argument(c, 7);
    if (out) M32(out) = 0;
    if (!device || !out) return finish(c, static_cast<uint32_t>(D3DERR_INVALIDCALL), 8);
    UINT levels = argument(c, 3) == D3DX_DEFAULT ? 0 : argument(c, 3);
    IDirect3DTexture9 *texture = nullptr;
    HRESULT hr = device->CreateTexture(argument(c, 1), argument(c, 2), levels, argument(c, 4),
        static_cast<D3DFORMAT>(argument(c, 5)), static_cast<D3DPOOL>(argument(c, 6)), &texture, nullptr);
    if (SUCCEEDED(hr)) M32(out) = wrap_d3d9(texture, "IDirect3DTexture9");
    finish(c, static_cast<uint32_t>(hr), 8);
}
void bridge_D3DXCreateCubeTexture(Cpu *c)
{
    auto *device = static_cast<IDirect3DDevice9 *>(d3d9_object(argument(c, 0)));
    uint32_t out = argument(c, 6);
    if (out) M32(out) = 0;
    if (!device || !out) return finish(c, static_cast<uint32_t>(D3DERR_INVALIDCALL), 7);
    UINT levels = argument(c, 2) == D3DX_DEFAULT ? 0 : argument(c, 2);
    IDirect3DCubeTexture9 *cube = nullptr;
    HRESULT hr = device->CreateCubeTexture(argument(c, 1), levels, argument(c, 3),
        static_cast<D3DFORMAT>(argument(c, 4)), static_cast<D3DPOOL>(argument(c, 5)), &cube, nullptr);
    if (SUCCEEDED(hr)) M32(out) = wrap_d3d9(cube, "IDirect3DCubeTexture9");
    finish(c, static_cast<uint32_t>(hr), 7);
}
void bridge_D3DXCreateVolumeTexture(Cpu *c)
{
    auto *device = static_cast<IDirect3DDevice9 *>(d3d9_object(argument(c, 0)));
    uint32_t out = argument(c, 8);
    if (out) M32(out) = 0;
    if (!device || !out) return finish(c, static_cast<uint32_t>(D3DERR_INVALIDCALL), 9);
    UINT levels = argument(c, 4) == D3DX_DEFAULT ? 0 : argument(c, 4);
    IDirect3DVolumeTexture9 *volume = nullptr;
    HRESULT hr = device->CreateVolumeTexture(argument(c, 1), argument(c, 2), argument(c, 3), levels, argument(c, 5),
        static_cast<D3DFORMAT>(argument(c, 6)), static_cast<D3DPOOL>(argument(c, 7)), &volume, nullptr);
    if (SUCCEEDED(hr)) M32(out) = wrap_d3d9(volume, "IDirect3DVolumeTexture9");
    finish(c, static_cast<uint32_t>(hr), 9);
}

/* Image, cube and volume D3DX calls that need the guest's buffers, palettes or memory. */
void bridge_D3DXSaveSurfaceToFileInMemory(Cpu *c)
{
    uint32_t out = argument(c, 0), format = argument(c, 1), pal_at = argument(c, 3), rect_at = argument(c, 4);
    auto *surface = static_cast<IDirect3DSurface9 *>(d3d9_object(argument(c, 2)));
    if (out) M32(out) = 0;
    ID3DXBuffer *host = nullptr;
    HRESULT hr = D3DXSaveSurfaceToFileInMemory(&host, static_cast<D3DXIMAGE_FILEFORMAT>(format), surface,
        pal_at ? pointer<const PALETTEENTRY>(pal_at) : nullptr, rect_at ? pointer<const RECT>(rect_at) : nullptr);
    if (SUCCEEDED(hr) && host && out) M32(out) = make_buffer_number(host->GetBufferPointer(), host->GetBufferSize());
    if (host) host->Release();
    finish(c, static_cast<uint32_t>(hr), 5);
}
void bridge_D3DXSaveTextureToFileInMemory(Cpu *c)
{
    uint32_t out = argument(c, 0), format = argument(c, 1), pal_at = argument(c, 3);
    auto *texture = static_cast<IDirect3DBaseTexture9 *>(d3d9_object(argument(c, 2)));
    if (out) M32(out) = 0;
    ID3DXBuffer *host = nullptr;
    HRESULT hr = D3DXSaveTextureToFileInMemory(&host, static_cast<D3DXIMAGE_FILEFORMAT>(format), texture,
        pal_at ? pointer<const PALETTEENTRY>(pal_at) : nullptr);
    if (SUCCEEDED(hr) && host && out) M32(out) = make_buffer_number(host->GetBufferPointer(), host->GetBufferSize());
    if (host) host->Release();
    finish(c, static_cast<uint32_t>(hr), 4);
}
void bridge_D3DXCreateCubeTextureFromFileInMemory(Cpu *c)
{
    auto *device = static_cast<IDirect3DDevice9 *>(d3d9_object(argument(c, 0)));
    uint32_t data = argument(c, 1), size = argument(c, 2), out = argument(c, 3);
    if (out) M32(out) = 0;
    if (!device || !data || !size || !out) return finish(c, static_cast<uint32_t>(D3DERR_INVALIDCALL), 4);
    IDirect3DCubeTexture9 *cube = nullptr;
    HRESULT hr = D3DXCreateCubeTextureFromFileInMemory(device, pointer<const void>(data), size, &cube);
    if (SUCCEEDED(hr)) M32(out) = wrap_d3d9(cube, "IDirect3DCubeTexture9");
    else if (cube) cube->Release();
    finish(c, static_cast<uint32_t>(hr), 4);
}
void bridge_D3DXCreateCubeTextureFromFileInMemoryEx(Cpu *c)
{
    auto *device = static_cast<IDirect3DDevice9 *>(d3d9_object(argument(c, 0)));
    uint32_t data = argument(c, 1), size = argument(c, 2), out = argument(c, 13);
    uint32_t info_at = argument(c, 11), pal_at = argument(c, 12);
    if (out) M32(out) = 0;
    if (!device || !data || !size || !out) return finish(c, static_cast<uint32_t>(D3DERR_INVALIDCALL), 14);
    D3DXIMAGE_INFO info = {};
    PALETTEENTRY palette[256] = {};
    IDirect3DCubeTexture9 *cube = nullptr;
    HRESULT hr = D3DXCreateCubeTextureFromFileInMemoryEx(device, pointer<const void>(data), size, argument(c, 3),
        argument(c, 4), argument(c, 5), static_cast<D3DFORMAT>(argument(c, 6)), static_cast<D3DPOOL>(argument(c, 7)),
        argument(c, 8), argument(c, 9), argument(c, 10), info_at ? &info : nullptr, pal_at ? palette : nullptr, &cube);
    if (SUCCEEDED(hr)) {
        if (info_at) std::memcpy(&M8(info_at), &info, sizeof info);
        if (pal_at) std::memcpy(&M8(pal_at), palette, sizeof palette);
        M32(out) = wrap_d3d9(cube, "IDirect3DCubeTexture9");
    } else if (cube) cube->Release();
    finish(c, static_cast<uint32_t>(hr), 14);
}
template <bool Wide> void bridge_D3DXCreateCubeTextureFromFile(Cpu *c)
{
    auto *device = static_cast<IDirect3DDevice9 *>(d3d9_object(argument(c, 0)));
    uint32_t out = argument(c, 2);
    if (out) M32(out) = 0;
    if (!device || !out) return finish(c, static_cast<uint32_t>(D3DERR_INVALIDCALL), 3);
    std::vector<BYTE> bytes;
    if (!read_guest_file(argument(c, 1), Wide, bytes)) return finish(c, static_cast<uint32_t>(D3DXERR_INVALIDDATA), 3);
    IDirect3DCubeTexture9 *cube = nullptr;
    HRESULT hr = D3DXCreateCubeTextureFromFileInMemory(device, bytes.data(), static_cast<UINT>(bytes.size()), &cube);
    if (SUCCEEDED(hr)) M32(out) = wrap_d3d9(cube, "IDirect3DCubeTexture9");
    else if (cube) cube->Release();
    finish(c, static_cast<uint32_t>(hr), 3);
}
template <bool Wide> void bridge_D3DXCreateCubeTextureFromFileEx(Cpu *c)
{
    auto *device = static_cast<IDirect3DDevice9 *>(d3d9_object(argument(c, 0)));
    uint32_t out = argument(c, 12), info_at = argument(c, 10), pal_at = argument(c, 11);
    if (out) M32(out) = 0;
    if (!device || !out) return finish(c, static_cast<uint32_t>(D3DERR_INVALIDCALL), 13);
    std::vector<BYTE> bytes;
    if (!read_guest_file(argument(c, 1), Wide, bytes)) return finish(c, static_cast<uint32_t>(D3DXERR_INVALIDDATA), 13);
    D3DXIMAGE_INFO info = {};
    PALETTEENTRY palette[256] = {};
    IDirect3DCubeTexture9 *cube = nullptr;
    HRESULT hr = D3DXCreateCubeTextureFromFileInMemoryEx(device, bytes.data(), static_cast<UINT>(bytes.size()),
        argument(c, 2), argument(c, 3), argument(c, 4), static_cast<D3DFORMAT>(argument(c, 5)),
        static_cast<D3DPOOL>(argument(c, 6)), argument(c, 7), argument(c, 8), argument(c, 9),
        info_at ? &info : nullptr, pal_at ? palette : nullptr, &cube);
    if (SUCCEEDED(hr)) {
        if (info_at) std::memcpy(&M8(info_at), &info, sizeof info);
        if (pal_at) std::memcpy(&M8(pal_at), palette, sizeof palette);
        M32(out) = wrap_d3d9(cube, "IDirect3DCubeTexture9");
    } else if (cube) cube->Release();
    finish(c, static_cast<uint32_t>(hr), 13);
}
void bridge_D3DXCreateVolumeTextureFromFileInMemory(Cpu *c)
{
    auto *device = static_cast<IDirect3DDevice9 *>(d3d9_object(argument(c, 0)));
    uint32_t data = argument(c, 1), size = argument(c, 2), out = argument(c, 3);
    if (out) M32(out) = 0;
    if (!device || !data || !size || !out) return finish(c, static_cast<uint32_t>(D3DERR_INVALIDCALL), 4);
    IDirect3DVolumeTexture9 *volume = nullptr;
    HRESULT hr = D3DXCreateVolumeTextureFromFileInMemory(device, pointer<const void>(data), size, &volume);
    if (SUCCEEDED(hr)) M32(out) = wrap_d3d9(volume, "IDirect3DVolumeTexture9");
    else if (volume) volume->Release();
    finish(c, static_cast<uint32_t>(hr), 4);
}
void bridge_D3DXCreateVolumeTextureFromFileInMemoryEx(Cpu *c)
{
    auto *device = static_cast<IDirect3DDevice9 *>(d3d9_object(argument(c, 0)));
    uint32_t data = argument(c, 1), size = argument(c, 2), out = argument(c, 15);
    uint32_t info_at = argument(c, 13), pal_at = argument(c, 14);
    if (out) M32(out) = 0;
    if (!device || !data || !size || !out) return finish(c, static_cast<uint32_t>(D3DERR_INVALIDCALL), 16);
    D3DXIMAGE_INFO info = {};
    PALETTEENTRY palette[256] = {};
    IDirect3DVolumeTexture9 *volume = nullptr;
    HRESULT hr = D3DXCreateVolumeTextureFromFileInMemoryEx(device, pointer<const void>(data), size, argument(c, 3),
        argument(c, 4), argument(c, 5), argument(c, 6), argument(c, 7), static_cast<D3DFORMAT>(argument(c, 8)),
        static_cast<D3DPOOL>(argument(c, 9)), argument(c, 10), argument(c, 11), argument(c, 12),
        info_at ? &info : nullptr, pal_at ? palette : nullptr, &volume);
    if (SUCCEEDED(hr)) {
        if (info_at) std::memcpy(&M8(info_at), &info, sizeof info);
        if (pal_at) std::memcpy(&M8(pal_at), palette, sizeof palette);
        M32(out) = wrap_d3d9(volume, "IDirect3DVolumeTexture9");
    } else if (volume) volume->Release();
    finish(c, static_cast<uint32_t>(hr), 16);
}
template <bool Wide> void bridge_D3DXCreateVolumeTextureFromFile(Cpu *c)
{
    auto *device = static_cast<IDirect3DDevice9 *>(d3d9_object(argument(c, 0)));
    uint32_t out = argument(c, 2);
    if (out) M32(out) = 0;
    if (!device || !out) return finish(c, static_cast<uint32_t>(D3DERR_INVALIDCALL), 3);
    std::vector<BYTE> bytes;
    if (!read_guest_file(argument(c, 1), Wide, bytes)) return finish(c, static_cast<uint32_t>(D3DXERR_INVALIDDATA), 3);
    IDirect3DVolumeTexture9 *volume = nullptr;
    HRESULT hr = D3DXCreateVolumeTextureFromFileInMemory(device, bytes.data(), static_cast<UINT>(bytes.size()), &volume);
    if (SUCCEEDED(hr)) M32(out) = wrap_d3d9(volume, "IDirect3DVolumeTexture9");
    else if (volume) volume->Release();
    finish(c, static_cast<uint32_t>(hr), 3);
}
template <bool Wide> void bridge_D3DXCreateVolumeTextureFromFileEx(Cpu *c)
{
    auto *device = static_cast<IDirect3DDevice9 *>(d3d9_object(argument(c, 0)));
    uint32_t out = argument(c, 14), info_at = argument(c, 12), pal_at = argument(c, 13);
    if (out) M32(out) = 0;
    if (!device || !out) return finish(c, static_cast<uint32_t>(D3DERR_INVALIDCALL), 15);
    std::vector<BYTE> bytes;
    if (!read_guest_file(argument(c, 1), Wide, bytes)) return finish(c, static_cast<uint32_t>(D3DXERR_INVALIDDATA), 15);
    D3DXIMAGE_INFO info = {};
    PALETTEENTRY palette[256] = {};
    IDirect3DVolumeTexture9 *volume = nullptr;
    HRESULT hr = D3DXCreateVolumeTextureFromFileInMemoryEx(device, bytes.data(), static_cast<UINT>(bytes.size()),
        argument(c, 2), argument(c, 3), argument(c, 4), argument(c, 5), argument(c, 6),
        static_cast<D3DFORMAT>(argument(c, 7)), static_cast<D3DPOOL>(argument(c, 8)), argument(c, 9),
        argument(c, 10), argument(c, 11), info_at ? &info : nullptr, pal_at ? palette : nullptr, &volume);
    if (SUCCEEDED(hr)) {
        if (info_at) std::memcpy(&M8(info_at), &info, sizeof info);
        if (pal_at) std::memcpy(&M8(pal_at), palette, sizeof palette);
        M32(out) = wrap_d3d9(volume, "IDirect3DVolumeTexture9");
    } else if (volume) volume->Release();
    finish(c, static_cast<uint32_t>(hr), 15);
}

void bridge_IDirect3D9_GetAdapterIdentifier(Cpu *c)
{
    auto *d3d = static_cast<IDirect3D9 *>(d3d9_object(argument(c, 0)));
    uint32_t out = argument(c, 3);
    D3DADAPTER_IDENTIFIER9 id = {};
    HRESULT hr = d3d->GetAdapterIdentifier(argument(c, 1), argument(c, 2), out ? &id : nullptr);
    if (SUCCEEDED(hr) && out) std::memcpy(&M8(out), &id, 1100);
    finish_method(c, static_cast<uint32_t>(hr), 3);
}
void bridge_IDirect3D9Ex_GetAdapterIdentifier(Cpu *c) { bridge_IDirect3D9_GetAdapterIdentifier(c); }
void bridge_IDirect3D9_GetAdapterMonitor(Cpu *c)
{
    auto *d3d = static_cast<IDirect3D9 *>(d3d9_object(argument(c, 0)));
    HMONITOR monitor = d3d->GetAdapterMonitor(argument(c, 1));
    finish_method(c, static_cast<uint32_t>(number_of(monitor)), 1);
}
void bridge_IDirect3D9Ex_GetAdapterMonitor(Cpu *c) { bridge_IDirect3D9_GetAdapterMonitor(c); }
void bridge_IDirect3D9_CreateDevice(Cpu *c)
{
    auto *d3d = static_cast<IDirect3D9 *>(d3d9_object(argument(c, 0)));
    uint32_t params_at = argument(c, 5), out = argument(c, 6);
    D3DPRESENT_PARAMETERS params = read_present(params_at);
    HWND focus = argument(c, 3) ? static_cast<HWND>(object_of(argument(c, 3))) : nullptr;
    IDirect3DDevice9 *device = nullptr;
    HRESULT hr = d3d->CreateDevice(argument(c, 1), static_cast<D3DDEVTYPE>(argument(c, 2)), focus, argument(c, 4),
        params_at ? &params : nullptr, out ? &device : nullptr);
    if (SUCCEEDED(hr)) write_present(params_at, params);
    if (out) M32(out) = wrap_d3d9(device, "IDirect3DDevice9");
    finish_method(c, static_cast<uint32_t>(hr), 6);
}
void bridge_IDirect3D9Ex_CreateDevice(Cpu *c) { bridge_IDirect3D9_CreateDevice(c); }
void bridge_IDirect3D9Ex_CreateDeviceEx(Cpu *c)
{
    auto *d3d = static_cast<IDirect3D9Ex *>(d3d9_object(argument(c, 0)));
    uint32_t params_at = argument(c, 5), out = argument(c, 7);
    D3DPRESENT_PARAMETERS params = read_present(params_at);
    HWND focus = argument(c, 3) ? static_cast<HWND>(object_of(argument(c, 3))) : nullptr;
    IDirect3DDevice9Ex *device = nullptr;
    D3DDISPLAYMODEEX *mode = argument(c, 6) ? pointer<D3DDISPLAYMODEEX>(argument(c, 6)) : nullptr;
    HRESULT hr = d3d->CreateDeviceEx(argument(c, 1), static_cast<D3DDEVTYPE>(argument(c, 2)), focus, argument(c, 4),
        params_at ? &params : nullptr, mode, out ? &device : nullptr);
    if (SUCCEEDED(hr)) write_present(params_at, params);
    if (out) M32(out) = wrap_d3d9(device, "IDirect3DDevice9Ex");
    finish_method(c, static_cast<uint32_t>(hr), 7);
}

template <bool Wide> void bridge_D3DXLoadVolumeFromFile(Cpu *c)
{
    auto *target = static_cast<IDirect3DVolume9 *>(d3d9_object(argument(c, 0)));
    uint32_t pal_at = argument(c, 1), box_at = argument(c, 2), src_box_at = argument(c, 4), info_at = argument(c, 7);
    if (!target) return finish(c, static_cast<uint32_t>(D3DERR_INVALIDCALL), 8);
    std::vector<BYTE> bytes;
    if (!read_guest_file(argument(c, 3), Wide, bytes)) return finish(c, static_cast<uint32_t>(D3DXERR_INVALIDDATA), 8);
    D3DXIMAGE_INFO info = {};
    HRESULT hr = D3DXLoadVolumeFromFileInMemory(target, pal_at ? pointer<const PALETTEENTRY>(pal_at) : nullptr,
        box_at ? pointer<const D3DBOX>(box_at) : nullptr, bytes.data(), static_cast<UINT>(bytes.size()),
        src_box_at ? pointer<const D3DBOX>(src_box_at) : nullptr, argument(c, 5), argument(c, 6), info_at ? &info : nullptr);
    if (SUCCEEDED(hr) && info_at) std::memcpy(&M8(info_at), &info, sizeof info);
    finish(c, static_cast<uint32_t>(hr), 8);
}

template <class T> struct GuestParam {
    static T get(uint32_t raw)
    {
        if constexpr (std::is_same_v<T, float>) {
            float value = 0;
            std::memcpy(&value, &raw, 4);
            return value;
        } else if constexpr (std::is_pointer_v<T>) {
            return take<T>(raw);
        } else {
            return static_cast<T>(raw);
        }
    }
};
template <class R> void finish_guest_result(Cpu *c, R value, size_t args)
{
    if constexpr (std::is_pointer_v<R>) {
        finish(c, value ? give(value) : 0, args);
    } else if constexpr (std::is_same_v<R, float>) {
        c->top = (c->top - 1) & 7;
        c->st[c->top & 7] = double(value);
        finish(c, 0, args);
    } else if constexpr (std::is_same_v<R, HRESULT>) {
        finish(c, static_cast<uint32_t>(value), args);
    } else {
        finish(c, static_cast<uint64_t>(value), args);
    }
}
template <class R, class... A, size_t... I>
void invoke_guest_args(Cpu *c, R (*function)(A...), std::index_sequence<I...>)
{
    if constexpr (std::is_void_v<R>) {
        function(GuestParam<A>::get(argument(c, I))...);
        finish(c, 0, sizeof...(A));
    } else {
        R result = function(GuestParam<A>::get(argument(c, I))...);
        finish_guest_result(c, result, sizeof...(A));
    }
}
template <auto F> void auto_math(Cpu *c) { invoke_guest_args(c, F, indices(F)); }

} // namespace

#define MATH(name) {#name, auto_math<name>}

BRIDGE_TABLE(guest_bridge_d3d9_core) {
    // D3DX math: the guest structures hold only floats, so the same routines take them in place.
    MATH(D3DXMatrixIdentity), MATH(D3DXMatrixIsIdentity), MATH(D3DXMatrixTranslation), MATH(D3DXMatrixScaling), MATH(D3DXMatrixRotationX), MATH(D3DXMatrixRotationY), MATH(D3DXMatrixRotationZ), MATH(D3DXMatrixRotationAxis),
    MATH(D3DXMatrixRotationQuaternion), MATH(D3DXMatrixRotationYawPitchRoll), MATH(D3DXMatrixLookAtLH), MATH(D3DXMatrixLookAtRH), MATH(D3DXMatrixPerspectiveLH), MATH(D3DXMatrixPerspectiveRH), MATH(D3DXMatrixPerspectiveFovLH), MATH(D3DXMatrixPerspectiveFovRH),
    MATH(D3DXMatrixPerspectiveOffCenterLH), MATH(D3DXMatrixPerspectiveOffCenterRH), MATH(D3DXMatrixOrthoLH), MATH(D3DXMatrixOrthoRH), MATH(D3DXMatrixOrthoOffCenterLH), MATH(D3DXMatrixOrthoOffCenterRH), MATH(D3DXMatrixMultiply), MATH(D3DXMatrixMultiplyTranspose),
    MATH(D3DXMatrixTranspose), MATH(D3DXMatrixInverse), MATH(D3DXMatrixDeterminant), MATH(D3DXMatrixAffineTransformation), MATH(D3DXMatrixAffineTransformation2D), MATH(D3DXMatrixTransformation), MATH(D3DXMatrixTransformation2D), MATH(D3DXMatrixDecompose),
    MATH(D3DXMatrixReflect), MATH(D3DXMatrixShadow), MATH(D3DXVec2Add), MATH(D3DXVec2Subtract), MATH(D3DXVec2Scale), MATH(D3DXVec2Lerp), MATH(D3DXVec2Minimize), MATH(D3DXVec2Maximize),
    MATH(D3DXVec2Normalize), MATH(D3DXVec2CatmullRom), MATH(D3DXVec2Hermite), MATH(D3DXVec2BaryCentric), MATH(D3DXVec2Dot), MATH(D3DXVec2Length), MATH(D3DXVec2LengthSq), MATH(D3DXVec2Transform),
    MATH(D3DXVec2TransformCoord), MATH(D3DXVec2TransformNormal), MATH(D3DXVec2TransformArray), MATH(D3DXVec2TransformCoordArray), MATH(D3DXVec2TransformNormalArray), MATH(D3DXVec3Add), MATH(D3DXVec3Subtract), MATH(D3DXVec3Scale),
    MATH(D3DXVec3Lerp), MATH(D3DXVec3Minimize), MATH(D3DXVec3Maximize), MATH(D3DXVec3Normalize), MATH(D3DXVec3Cross), MATH(D3DXVec3CatmullRom), MATH(D3DXVec3Hermite), MATH(D3DXVec3BaryCentric),
    MATH(D3DXVec3Dot), MATH(D3DXVec3Length), MATH(D3DXVec3LengthSq), MATH(D3DXVec3Transform), MATH(D3DXVec3TransformCoord), MATH(D3DXVec3TransformNormal), MATH(D3DXVec3TransformArray), MATH(D3DXVec3TransformCoordArray),
    MATH(D3DXVec3TransformNormalArray), MATH(D3DXVec3Project), MATH(D3DXVec3Unproject), MATH(D3DXVec4Add), MATH(D3DXVec4Subtract), MATH(D3DXVec4Scale), MATH(D3DXVec4Lerp), MATH(D3DXVec4Minimize),
    MATH(D3DXVec4Maximize), MATH(D3DXVec4Normalize), MATH(D3DXVec4Cross), MATH(D3DXVec4CatmullRom), MATH(D3DXVec4Hermite), MATH(D3DXVec4BaryCentric), MATH(D3DXVec4Dot), MATH(D3DXVec4Length),
    MATH(D3DXVec4LengthSq), MATH(D3DXVec4Transform), MATH(D3DXVec4TransformArray), MATH(D3DXQuaternionIdentity), MATH(D3DXQuaternionIsIdentity), MATH(D3DXQuaternionConjugate), MATH(D3DXQuaternionInverse), MATH(D3DXQuaternionNormalize),
    MATH(D3DXQuaternionMultiply), MATH(D3DXQuaternionRotationAxis), MATH(D3DXQuaternionRotationMatrix), MATH(D3DXQuaternionRotationYawPitchRoll), MATH(D3DXQuaternionSlerp), MATH(D3DXQuaternionSquad), MATH(D3DXQuaternionBaryCentric), MATH(D3DXQuaternionExp),
    MATH(D3DXQuaternionLn), MATH(D3DXQuaternionToAxisAngle), MATH(D3DXQuaternionSquadSetup), MATH(D3DXQuaternionDot), MATH(D3DXQuaternionLength), MATH(D3DXQuaternionLengthSq), MATH(D3DXPlaneFromPointNormal), MATH(D3DXPlaneFromPoints), MATH(D3DXPlaneNormalize), MATH(D3DXPlaneScale),
    MATH(D3DXPlaneDot), MATH(D3DXPlaneDotCoord), MATH(D3DXPlaneDotNormal), MATH(D3DXPlaneIntersectLine), MATH(D3DXPlaneTransform), MATH(D3DXPlaneTransformArray), MATH(D3DXColorAdjustSaturation), MATH(D3DXColorAdjustContrast),
    MATH(D3DXColorLerp), MATH(D3DXColorModulate), MATH(D3DXColorNegative), MATH(D3DXColorAdd), MATH(D3DXColorSubtract), MATH(D3DXColorScale),
    {"Direct3DCreate9", bridge_Direct3DCreate9}, {"Direct3DCreate9Ex", bridge_Direct3DCreate9Ex},
    {"D3DXCheckVersion", bridge_D3DXCheckVersion}, {"D3DXCompileShader", bridge_D3DXCompileShader},
    {"D3DXGetImageInfoFromFileInMemory", bridge_D3DXGetImageInfoFromFileInMemory},
    {"D3DXGetImageInfoFromFileA", bridge_D3DXGetImageInfoFromFile<false>},
    {"D3DXGetImageInfoFromFileW", bridge_D3DXGetImageInfoFromFile<true>},
    {"D3DXCreateTexture", bridge_D3DXCreateTexture},
    {"D3DXCreateCubeTexture", bridge_D3DXCreateCubeTexture},
    {"D3DXCreateVolumeTexture", bridge_D3DXCreateVolumeTexture},
    {"D3DXCreateTextureFromFileInMemory", bridge_D3DXCreateTextureFromFileInMemory},
    {"D3DXCreateTextureFromFileInMemoryEx", bridge_D3DXCreateTextureFromFileInMemoryEx},
    {"D3DXCreateTextureFromFileA", bridge_D3DXCreateTextureFromFile<false>},
    {"D3DXCreateTextureFromFileW", bridge_D3DXCreateTextureFromFile<true>},
    {"D3DXCreateTextureFromFileExA", bridge_D3DXCreateTextureFromFileEx<false>},
    {"D3DXCreateTextureFromFileExW", bridge_D3DXCreateTextureFromFileEx<true>},
    {"D3DXLoadSurfaceFromFileInMemory", bridge_D3DXLoadSurfaceFromFileInMemory},
    {"D3DXLoadSurfaceFromMemory", bridge_D3DXLoadSurfaceFromMemory},
    {"D3DXLoadSurfaceFromSurface", bridge_D3DXLoadSurfaceFromSurface},
    {"D3DXLoadSurfaceFromFileA", bridge_D3DXLoadSurfaceFromFile<false>},
    {"D3DXLoadSurfaceFromFileW", bridge_D3DXLoadSurfaceFromFile<true>},
    {"D3DXFilterTexture", bridge_D3DXFilterTexture},
    MATH(D3DXFilterCubeTexture), MATH(D3DXFilterVolumeTexture),
    MATH(D3DXLoadVolumeFromMemory), MATH(D3DXLoadVolumeFromFileInMemory), MATH(D3DXLoadVolumeFromVolume),
    {"D3DXLoadVolumeFromFileA", bridge_D3DXLoadVolumeFromFile<false>}, {"D3DXLoadVolumeFromFileW", bridge_D3DXLoadVolumeFromFile<true>},
    MATH(D3DXComputeNormalMap),
    MATH(D3DXSaveSurfaceToFileA), MATH(D3DXSaveSurfaceToFileW),
    {"D3DXSaveSurfaceToFileInMemory", bridge_D3DXSaveSurfaceToFileInMemory},
    MATH(D3DXSaveTextureToFileA), MATH(D3DXSaveTextureToFileW),
    {"D3DXSaveTextureToFileInMemory", bridge_D3DXSaveTextureToFileInMemory},
    {"D3DXCreateCubeTextureFromFileInMemory", bridge_D3DXCreateCubeTextureFromFileInMemory},
    {"D3DXCreateCubeTextureFromFileInMemoryEx", bridge_D3DXCreateCubeTextureFromFileInMemoryEx},
    {"D3DXCreateCubeTextureFromFileA", bridge_D3DXCreateCubeTextureFromFile<false>},
    {"D3DXCreateCubeTextureFromFileW", bridge_D3DXCreateCubeTextureFromFile<true>},
    {"D3DXCreateCubeTextureFromFileExA", bridge_D3DXCreateCubeTextureFromFileEx<false>},
    {"D3DXCreateCubeTextureFromFileExW", bridge_D3DXCreateCubeTextureFromFileEx<true>},
    {"D3DXCreateVolumeTextureFromFileInMemory", bridge_D3DXCreateVolumeTextureFromFileInMemory},
    {"D3DXCreateVolumeTextureFromFileInMemoryEx", bridge_D3DXCreateVolumeTextureFromFileInMemoryEx},
    {"D3DXCreateVolumeTextureFromFileA", bridge_D3DXCreateVolumeTextureFromFile<false>},
    {"D3DXCreateVolumeTextureFromFileW", bridge_D3DXCreateVolumeTextureFromFile<true>},
    {"D3DXCreateVolumeTextureFromFileExA", bridge_D3DXCreateVolumeTextureFromFileEx<false>},
    {"D3DXCreateVolumeTextureFromFileExW", bridge_D3DXCreateVolumeTextureFromFileEx<true>},
    {"D3DXCompileShaderFromFileA", bridge_D3DXCompileShaderFromFileA},
    {"D3DXCompileShaderFromFileW", bridge_D3DXCompileShaderFromFileW},
    // D3DX families the kit does not provide; each returns E_NOTIMPL and says so on stderr.
    {"D3DXCreateFontA", bridge_D3DXCreateFontA}, {"D3DXCreateFontW", bridge_D3DXCreateFontW},
    {"D3DXCreateFontIndirectA", bridge_D3DXCreateFontIndirectA}, {"D3DXCreateFontIndirectW", bridge_D3DXCreateFontIndirectW},
    {"D3DXCreateSprite", bridge_D3DXCreateSprite}, {"D3DXCreateLine", bridge_D3DXCreateLine},
    {"D3DXSaveVolumeToFileInMemory", bridge_D3DXSaveVolumeToFileInMemory},
    {"D3DXSaveVolumeToFileA", bridge_D3DXSaveVolumeToFileA}, {"D3DXSaveVolumeToFileW", bridge_D3DXSaveVolumeToFileW},
    {"D3DXCreateRenderToSurface", bridge_D3DXCreateRenderToSurface}, {"D3DXCreateRenderToEnvMap", bridge_D3DXCreateRenderToEnvMap},
    {"D3DXFillTexture", bridge_D3DXFillTexture}, {"D3DXFillCubeTexture", bridge_D3DXFillCubeTexture},
    {"D3DXFillVolumeTexture", bridge_D3DXFillVolumeTexture},
    {"D3DXCheckTextureRequirements", bridge_D3DXCheckTextureRequirements},
    {"D3DXCheckCubeTextureRequirements", bridge_D3DXCheckCubeTextureRequirements},
    {"D3DXCheckVolumeTextureRequirements", bridge_D3DXCheckVolumeTextureRequirements},
    {"D3DXCreateBox", bridge_D3DXCreateBox}, {"D3DXCreateSphere", bridge_D3DXCreateSphere},
    {"D3DXCreateCylinder", bridge_D3DXCreateCylinder}, {"D3DXCreateTeapot", bridge_D3DXCreateTeapot},
    {"D3DXCreateTorus", bridge_D3DXCreateTorus}, {"D3DXCreatePolygon", bridge_D3DXCreatePolygon},
    {"D3DXCreateTextA", bridge_D3DXCreateTextA}, {"D3DXCreateTextW", bridge_D3DXCreateTextW},
    {"D3DXCreateMesh", bridge_D3DXCreateMesh}, {"D3DXCreateMeshFVF", bridge_D3DXCreateMeshFVF},
    {"D3DXCreateSkinInfo", bridge_D3DXCreateSkinInfo}, {"D3DXCreateSkinInfoFVF", bridge_D3DXCreateSkinInfoFVF},
    {"D3DXCreateSkinInfoFromBlendedMesh", bridge_D3DXCreateSkinInfoFromBlendedMesh},
    {"D3DXLoadMeshFromXA", bridge_D3DXLoadMeshFromXA}, {"D3DXLoadMeshFromXW", bridge_D3DXLoadMeshFromXW},
    {"D3DXLoadMeshFromXInMemory", bridge_D3DXLoadMeshFromXInMemory},
    {"D3DXLoadMeshFromXResource", bridge_D3DXLoadMeshFromXResource}, {"D3DXLoadMeshFromXof", bridge_D3DXLoadMeshFromXof},
    {"D3DXLoadSkinMeshFromXof", bridge_D3DXLoadSkinMeshFromXof},
    {"D3DXSaveMeshToXA", bridge_D3DXSaveMeshToXA}, {"D3DXSaveMeshToXW", bridge_D3DXSaveMeshToXW},
    {"D3DXCleanMesh", bridge_D3DXCleanMesh}, {"D3DXSimplifyMesh", bridge_D3DXSimplifyMesh},
    {"D3DXComputeNormals", bridge_D3DXComputeNormals}, {"D3DXComputeTangent", bridge_D3DXComputeTangent},
    {"D3DXComputeTangentFrameEx", bridge_D3DXComputeTangentFrameEx}, {"D3DXValidMesh", bridge_D3DXValidMesh},
    {"D3DXCreateBuffer", bridge_D3DXCreateBuffer},
    {"D3DXCreateTextureGutterHelper", bridge_D3DXCreateTextureGutterHelper},
    {"D3DXCreateEffectPool", bridge_D3DXCreateEffectPool}, {"D3DXCreateEffect", bridge_D3DXCreateEffect},
    {"D3DXCreateEffectEx", bridge_D3DXCreateEffectEx},
    {"D3DXCreateEffectFromFileA", bridge_D3DXCreateEffectFromFileA}, {"D3DXCreateEffectFromFileW", bridge_D3DXCreateEffectFromFileW},
    {"D3DXCreateEffectFromFileExA", bridge_D3DXCreateEffectFromFileExA}, {"D3DXCreateEffectFromFileExW", bridge_D3DXCreateEffectFromFileExW},
    {"D3DXCreateEffectFromResourceA", bridge_D3DXCreateEffectFromResourceA}, {"D3DXCreateEffectFromResourceW", bridge_D3DXCreateEffectFromResourceW},
    {"D3DXCreateEffectFromResourceExA", bridge_D3DXCreateEffectFromResourceExA}, {"D3DXCreateEffectFromResourceExW", bridge_D3DXCreateEffectFromResourceExW},
    {"D3DXCreateEffectCompiler", bridge_D3DXCreateEffectCompiler},
    {"D3DXCreateEffectCompilerFromFileA", bridge_D3DXCreateEffectCompilerFromFileA}, {"D3DXCreateEffectCompilerFromFileW", bridge_D3DXCreateEffectCompilerFromFileW},
    {"D3DXCreateEffectCompilerFromResourceA", bridge_D3DXCreateEffectCompilerFromResourceA}, {"D3DXCreateEffectCompilerFromResourceW", bridge_D3DXCreateEffectCompilerFromResourceW},
    {"D3DXCreateAnimationController", bridge_D3DXCreateAnimationController},
    {"D3DXCreateKeyframedAnimationSet", bridge_D3DXCreateKeyframedAnimationSet},
    {"D3DXCreateCompressedAnimationSet", bridge_D3DXCreateCompressedAnimationSet},
    {"D3DXLoadMeshHierarchyFromXA", bridge_D3DXLoadMeshHierarchyFromXA}, {"D3DXLoadMeshHierarchyFromXW", bridge_D3DXLoadMeshHierarchyFromXW},
    {"D3DXLoadMeshHierarchyFromXInMemory", bridge_D3DXLoadMeshHierarchyFromXInMemory},
    {"D3DXSaveMeshHierarchyToFileA", bridge_D3DXSaveMeshHierarchyToFileA}, {"D3DXSaveMeshHierarchyToFileW", bridge_D3DXSaveMeshHierarchyToFileW},
    {"D3DXGetImageInfoFromResourceA", bridge_D3DXGetImageInfoFromResourceA}, {"D3DXGetImageInfoFromResourceW", bridge_D3DXGetImageInfoFromResourceW},
    {"D3DXLoadSurfaceFromResourceA", bridge_D3DXLoadSurfaceFromResourceA}, {"D3DXLoadSurfaceFromResourceW", bridge_D3DXLoadSurfaceFromResourceW},
    {"D3DXLoadVolumeFromResourceA", bridge_D3DXLoadVolumeFromResourceA}, {"D3DXLoadVolumeFromResourceW", bridge_D3DXLoadVolumeFromResourceW},
    {"D3DXCreateTextureFromResourceA", bridge_D3DXCreateTextureFromResourceA}, {"D3DXCreateTextureFromResourceW", bridge_D3DXCreateTextureFromResourceW},
    {"D3DXCreateTextureFromResourceExA", bridge_D3DXCreateTextureFromResourceExA}, {"D3DXCreateTextureFromResourceExW", bridge_D3DXCreateTextureFromResourceExW},
    {"D3DXCreateCubeTextureFromResourceA", bridge_D3DXCreateCubeTextureFromResourceA}, {"D3DXCreateCubeTextureFromResourceW", bridge_D3DXCreateCubeTextureFromResourceW},
    {"D3DXCreateCubeTextureFromResourceExA", bridge_D3DXCreateCubeTextureFromResourceExA}, {"D3DXCreateCubeTextureFromResourceExW", bridge_D3DXCreateCubeTextureFromResourceExW},
    {"D3DXCreateVolumeTextureFromResourceA", bridge_D3DXCreateVolumeTextureFromResourceA}, {"D3DXCreateVolumeTextureFromResourceW", bridge_D3DXCreateVolumeTextureFromResourceW},
    {"D3DXCreateVolumeTextureFromResourceExA", bridge_D3DXCreateVolumeTextureFromResourceExA}, {"D3DXCreateVolumeTextureFromResourceExW", bridge_D3DXCreateVolumeTextureFromResourceExW},
    {"D3DXAssembleShader", bridge_D3DXAssembleShader}, {"D3DXAssembleShaderFromFileA", bridge_D3DXAssembleShaderFromFileA},
    {"D3DXAssembleShaderFromFileW", bridge_D3DXAssembleShaderFromFileW},
    {"D3DXDisassembleShader", bridge_D3DXDisassembleShader},
    {"D3DXPreprocessShader", bridge_D3DXPreprocessShader},
    {"D3DXPreprocessShaderFromFileA", bridge_D3DXPreprocessShaderFromFileA}, {"D3DXPreprocessShaderFromFileW", bridge_D3DXPreprocessShaderFromFileW},
    {"D3DXFindShaderComment", bridge_D3DXFindShaderComment}, {"D3DXGetShaderConstantTable", bridge_D3DXGetShaderConstantTable},
    {"ID3DXBuffer::QueryInterface", com_query}, {"ID3DXBuffer::AddRef", com_addref}, {"ID3DXBuffer::Release", com_release},
    {"ID3DXBuffer::GetBufferPointer", bridge_ID3DXBuffer_GetBufferPointer}, {"ID3DXBuffer::GetBufferSize", bridge_ID3DXBuffer_GetBufferSize},
    // IDirect3D9
    { "IDirect3D9::QueryInterface", com_query },
    { "IDirect3D9::AddRef", com_addref },
    { "IDirect3D9::Release", com_release },
    { "IDirect3D9::RegisterSoftwareDevice", method<3, HRESULT, Place> },
    { "IDirect3D9::GetAdapterCount", method<4, UINT> },
    { "IDirect3D9::GetAdapterIdentifier", bridge_IDirect3D9_GetAdapterIdentifier },
    { "IDirect3D9::GetAdapterModeCount", method<6, UINT, UINT, D3DFORMAT> },
    { "IDirect3D9::EnumAdapterModes", method<7, HRESULT, UINT, D3DFORMAT, UINT, Place> },
    { "IDirect3D9::GetAdapterDisplayMode", method<8, HRESULT, UINT, Place> },
    { "IDirect3D9::CheckDeviceType", method<9, HRESULT, UINT, D3DDEVTYPE, D3DFORMAT, D3DFORMAT, BOOL> },
    { "IDirect3D9::CheckDeviceFormat", method<10, HRESULT, UINT, D3DDEVTYPE, D3DFORMAT, DWORD, D3DRESOURCETYPE, D3DFORMAT> },
    { "IDirect3D9::CheckDeviceMultiSampleType", method<11, HRESULT, UINT, D3DDEVTYPE, D3DFORMAT, BOOL, D3DMULTISAMPLE_TYPE, Place> },
    { "IDirect3D9::CheckDepthStencilMatch", method<12, HRESULT, UINT, D3DDEVTYPE, D3DFORMAT, D3DFORMAT, D3DFORMAT> },
    { "IDirect3D9::CheckDeviceFormatConversion", method<13, HRESULT, UINT, D3DDEVTYPE, D3DFORMAT, D3DFORMAT> },
    { "IDirect3D9::GetDeviceCaps", method<14, HRESULT, UINT, D3DDEVTYPE, Place> },
    { "IDirect3D9::GetAdapterMonitor", bridge_IDirect3D9_GetAdapterMonitor },
    { "IDirect3D9::CreateDevice", bridge_IDirect3D9_CreateDevice },
    // IDirect3D9Ex
    { "IDirect3D9Ex::QueryInterface", com_query },
    { "IDirect3D9Ex::AddRef", com_addref },
    { "IDirect3D9Ex::Release", com_release },
    { "IDirect3D9Ex::RegisterSoftwareDevice", method<3, HRESULT, Place> },
    { "IDirect3D9Ex::GetAdapterCount", method<4, UINT> },
    { "IDirect3D9Ex::GetAdapterIdentifier", bridge_IDirect3D9Ex_GetAdapterIdentifier },
    { "IDirect3D9Ex::GetAdapterModeCount", method<6, UINT, UINT, D3DFORMAT> },
    { "IDirect3D9Ex::EnumAdapterModes", method<7, HRESULT, UINT, D3DFORMAT, UINT, Place> },
    { "IDirect3D9Ex::GetAdapterDisplayMode", method<8, HRESULT, UINT, Place> },
    { "IDirect3D9Ex::CheckDeviceType", method<9, HRESULT, UINT, D3DDEVTYPE, D3DFORMAT, D3DFORMAT, BOOL> },
    { "IDirect3D9Ex::CheckDeviceFormat", method<10, HRESULT, UINT, D3DDEVTYPE, D3DFORMAT, DWORD, D3DRESOURCETYPE, D3DFORMAT> },
    { "IDirect3D9Ex::CheckDeviceMultiSampleType", method<11, HRESULT, UINT, D3DDEVTYPE, D3DFORMAT, BOOL, D3DMULTISAMPLE_TYPE, Place> },
    { "IDirect3D9Ex::CheckDepthStencilMatch", method<12, HRESULT, UINT, D3DDEVTYPE, D3DFORMAT, D3DFORMAT, D3DFORMAT> },
    { "IDirect3D9Ex::CheckDeviceFormatConversion", method<13, HRESULT, UINT, D3DDEVTYPE, D3DFORMAT, D3DFORMAT> },
    { "IDirect3D9Ex::GetDeviceCaps", method<14, HRESULT, UINT, D3DDEVTYPE, Place> },
    { "IDirect3D9Ex::GetAdapterMonitor", bridge_IDirect3D9Ex_GetAdapterMonitor },
    { "IDirect3D9Ex::CreateDevice", bridge_IDirect3D9Ex_CreateDevice },
    { "IDirect3D9Ex::GetAdapterModeCountEx", method<17, UINT, UINT, Place> },
    { "IDirect3D9Ex::EnumAdapterModesEx", method<18, HRESULT, UINT, Place, UINT, Place> },
    { "IDirect3D9Ex::GetAdapterDisplayModeEx", method<19, HRESULT, UINT, Place, Place> },
    { "IDirect3D9Ex::CreateDeviceEx", bridge_IDirect3D9Ex_CreateDeviceEx },
    { "IDirect3D9Ex::GetAdapterLUID", method<21, HRESULT, UINT, Place> },
    {nullptr, nullptr},
};
