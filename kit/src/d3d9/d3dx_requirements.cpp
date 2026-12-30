/* D3DXCheckTextureRequirements and its two companions, and the calls that make an empty texture with them: what the
 * device cannot do is changed to the nearest that it can. Written for the kit from Microsoft's public D3DX reference. */
#include "d3dx_extra.h"
#include "d3dx_pictures.h"

#include <algorithm>
#include <cstdlib>

namespace {

enum Kind { Numbers, Floats, Signed, Depth };
/* Bits of each channel. Luminance counts as a channel of its own: it can only become red, green and blue together. */
struct Format {
    D3DFORMAT format;
    Kind kind;
    int red, green, blue, alpha, luminance, palette;
};
const Format formats[] = { /* of two that are as near, the first is taken */
    {D3DFMT_A8R8G8B8, Numbers, 8, 8, 8, 8, 0, 0}, {D3DFMT_X8R8G8B8, Numbers, 8, 8, 8, 0, 0, 0}, {D3DFMT_R5G6B5, Numbers, 5, 6, 5, 0, 0, 0},
    {D3DFMT_X1R5G5B5, Numbers, 5, 5, 5, 0, 0, 0}, {D3DFMT_A1R5G5B5, Numbers, 5, 5, 5, 1, 0, 0}, {D3DFMT_A4R4G4B4, Numbers, 4, 4, 4, 4, 0, 0},
    {D3DFMT_X4R4G4B4, Numbers, 4, 4, 4, 0, 0, 0}, {D3DFMT_R8G8B8, Numbers, 8, 8, 8, 0, 0, 0}, {D3DFMT_R3G3B2, Numbers, 3, 3, 2, 0, 0, 0},
    {D3DFMT_A8R3G3B2, Numbers, 3, 3, 2, 8, 0, 0}, {D3DFMT_A8, Numbers, 0, 0, 0, 8, 0, 0}, {D3DFMT_A8B8G8R8, Numbers, 8, 8, 8, 8, 0, 0},
    {D3DFMT_X8B8G8R8, Numbers, 8, 8, 8, 0, 0, 0}, {D3DFMT_A2R10G10B10, Numbers, 10, 10, 10, 2, 0, 0}, {D3DFMT_A2B10G10R10, Numbers, 10, 10, 10, 2, 0, 0},
    {D3DFMT_G16R16, Numbers, 16, 16, 0, 0, 0, 0}, {D3DFMT_A16B16G16R16, Numbers, 16, 16, 16, 16, 0, 0},
    {D3DFMT_L8, Numbers, 0, 0, 0, 0, 8, 0}, {D3DFMT_A8L8, Numbers, 0, 0, 0, 8, 8, 0}, {D3DFMT_A4L4, Numbers, 0, 0, 0, 4, 4, 0}, {D3DFMT_L16, Numbers, 0, 0, 0, 0, 16, 0},
    {D3DFMT_P8, Numbers, 8, 8, 8, 0, 0, 8}, {D3DFMT_A8P8, Numbers, 8, 8, 8, 8, 0, 8},
    {D3DFMT_R16F, Floats, 16, 0, 0, 0, 0, 0}, {D3DFMT_G16R16F, Floats, 16, 16, 0, 0, 0, 0}, {D3DFMT_A16B16G16R16F, Floats, 16, 16, 16, 16, 0, 0},
    {D3DFMT_R32F, Floats, 32, 0, 0, 0, 0, 0}, {D3DFMT_G32R32F, Floats, 32, 32, 0, 0, 0, 0}, {D3DFMT_A32B32G32R32F, Floats, 32, 32, 32, 32, 0, 0},
    {D3DFMT_V8U8, Signed, 8, 8, 0, 0, 0, 0}, {D3DFMT_V16U16, Signed, 16, 16, 0, 0, 0, 0}, {D3DFMT_L6V5U5, Signed, 5, 5, 0, 0, 6, 0},
    {D3DFMT_X8L8V8U8, Signed, 8, 8, 0, 0, 8, 0}, {D3DFMT_Q8W8V8U8, Signed, 8, 8, 8, 8, 0, 0}, {D3DFMT_Q16W16V16U16, Signed, 16, 16, 16, 16, 0, 0},
    {D3DFMT_A2W10V10U10, Signed, 10, 10, 10, 2, 0, 0},
    {D3DFMT_D16, Depth, 16, 0, 0, 0, 0, 0}, {D3DFMT_D24X8, Depth, 24, 0, 0, 0, 0, 0}, {D3DFMT_D24S8, Depth, 24, 8, 0, 0, 0, 0}, {D3DFMT_D32, Depth, 32, 0, 0, 0, 0, 0},
    /* Compressed ones are only a wish here: nothing becomes compressed that was not. */
    {D3DFMT_DXT1, Numbers, 5, 6, 5, 1, 0, 0}, {D3DFMT_DXT2, Numbers, 5, 6, 5, 4, 0, 0}, {D3DFMT_DXT3, Numbers, 5, 6, 5, 4, 0, 0},
    {D3DFMT_DXT4, Numbers, 5, 6, 5, 8, 0, 0}, {D3DFMT_DXT5, Numbers, 5, 6, 5, 8, 0, 0},
};

const Format *described(D3DFORMAT format)
{
    for (const Format &f : formats)
        if (f.format == format) return &f;
    return nullptr;
}

/* How far `have` is from what was asked for, or -1 when a channel would be lost. The order is Microsoft's: first no lost
 * channel, then no new channel, then the same bits, then the same kind. */
int distance(const Format &want, const Format &have)
{
    if ((want.kind == Depth) != (have.kind == Depth)) return -1;
    const int grey = want.luminance && !have.luminance ? want.luminance : 0; /* grey fits into red, green and blue */
    const int wanted[] = {grey ? grey : want.red, grey ? grey : want.green, grey ? grey : want.blue, want.alpha, grey ? 0 : want.luminance};
    const int given[] = {have.red, have.green, have.blue, have.alpha, have.luminance};
    int added = 0, lost_bits = 0, new_bits = 0;
    for (int i = 0; i < 5; ++i) {
        if (wanted[i] && !given[i]) return -1;
        added += !wanted[i] && given[i];
        (given[i] < wanted[i] ? lost_bits : new_bits) += std::abs(given[i] - wanted[i]);
    }
    if (grey) added += 2;
    return added * 100000 + lost_bits * 1000 + new_bits * 10 + (want.kind != have.kind) * 5000;
}

HRESULT nearest_format(IDirect3DDevice9 *device, D3DFORMAT &format, DWORD usage, D3DRESOURCETYPE type)
{
    if (format == D3DFMT_UNKNOWN || format == D3DFMT_FROM_FILE) format = D3DFMT_A8R8G8B8;
    if (d3dx::device_has(device, format, usage, type)) return D3D_OK;
    const Format *want = described(format), *best = nullptr;
    if (!want) return D3DERR_NOTAVAILABLE;
    int least = 0;
    for (const Format &f : formats) {
        if (d3dx::is_compressed(f.format) || f.format == D3DFMT_R8G8B8 || f.palette) continue; /* only when asked for by name */
        const int apart = distance(*want, f);
        if (apart < 0 || (best && apart >= least) || !d3dx::device_has(device, f.format, usage, type)) continue;
        best = &f, least = apart;
    }
    if (!best) return D3DERR_NOTAVAILABLE;
    format = best->format;
    return D3D_OK;
}

UINT power_of_two(UINT size)
{
    UINT power = 1;
    while (power < size) power <<= 1;
    return power;
}

/* sides holds count of them; those of a cube are one. */
HRESULT check(IDirect3DDevice9 *device, UINT *const *sides, int count, UINT *levels, DWORD usage, D3DFORMAT *format, D3DPOOL pool, D3DRESOURCETYPE type)
{
    D3DCAPS9 caps;
    if (!device) return D3DERR_INVALIDCALL;
    HRESULT hr = device->GetDeviceCaps(&caps);
    if (FAILED(hr)) return hr;
    const bool cube = type == D3DRTYPE_CUBETEXTURE, volume = type == D3DRTYPE_VOLUMETEXTURE;
    if (pool == D3DPOOL_SCRATCH) usage = 0;

    D3DFORMAT chosen = format ? *format : D3DFMT_A8R8G8B8;
    if (pool != D3DPOOL_SCRATCH && FAILED(hr = nearest_format(device, chosen, usage, type))) return hr;

    UINT size[3] = {1, 1, 1};
    const DWORD powers = volume ? D3DPTEXTURECAPS_VOLUMEMAP_POW2 : cube ? D3DPTEXTURECAPS_CUBEMAP_POW2 : D3DPTEXTURECAPS_POW2;
    for (int i = 0; i < count; ++i) {
        const UINT most = volume ? caps.MaxVolumeExtent : cube || !i ? caps.MaxTextureWidth : caps.MaxTextureHeight;
        const UINT other = count > 1 && i < 2 && sides[1 - i] && *sides[1 - i] != D3DX_DEFAULT ? *sides[1 - i] : 0;
        size[i] = !sides[i] ? most : *sides[i] != D3DX_DEFAULT ? *sides[i] : i == 2 ? 1 : other ? other : 256;
        size[i] = std::max(size[i], 1u);
        if (caps.TextureCaps & powers && !(!cube && !volume && caps.TextureCaps & D3DPTEXTURECAPS_NONPOW2CONDITIONAL && levels && *levels == 1)) size[i] = power_of_two(size[i]);
        if (d3dx::is_compressed(chosen) && i < 2) size[i] = (std::min(size[i], most) + 3) & ~3u;
        size[i] = std::min(size[i], most);
    }
    for (int i = 0; i < count; ++i)
        if (sides[i]) *sides[i] = size[i];

    if (levels) {
        UINT most = 1;
        while (std::max({size[0], size[1], size[2]}) >> most) ++most;
        const DWORD chains = volume ? D3DPTEXTURECAPS_MIPVOLUMEMAP : cube ? D3DPTEXTURECAPS_MIPCUBEMAP : D3DPTEXTURECAPS_MIPMAP;
        if (!(caps.TextureCaps & chains)) *levels = 1;
        else if (usage & D3DUSAGE_AUTOGENMIPMAP) *levels = *levels == 1 ? 1 : 0; /* the program sees one level, the card has them all */
        else if (!*levels || *levels > most) *levels = most;
    }
    if (format) *format = chosen;
    return D3D_OK;
}

template <class T> bool empty_result(IDirect3DDevice9 *device, T **out)
{
    if (out) *out = nullptr;
    return device && out;
}

}

extern "C" {

HRESULT WINAPI D3DXCheckTextureRequirements(LPDIRECT3DDEVICE9 device, UINT *width, UINT *height, UINT *levels, DWORD usage, D3DFORMAT *format, D3DPOOL pool)
{
    UINT *const sides[] = {width, height};
    return check(device, sides, 2, levels, usage, format, pool, D3DRTYPE_TEXTURE);
}
HRESULT WINAPI D3DXCheckCubeTextureRequirements(LPDIRECT3DDEVICE9 device, UINT *size, UINT *levels, DWORD usage, D3DFORMAT *format, D3DPOOL pool)
{
    return check(device, &size, 1, levels, usage, format, pool, D3DRTYPE_CUBETEXTURE);
}
HRESULT WINAPI D3DXCheckVolumeTextureRequirements(LPDIRECT3DDEVICE9 device, UINT *width, UINT *height, UINT *depth, UINT *levels, DWORD usage, D3DFORMAT *format, D3DPOOL pool)
{
    UINT *const sides[] = {width, height, depth};
    return check(device, sides, 3, levels, usage, format, pool, D3DRTYPE_VOLUMETEXTURE);
}

HRESULT WINAPI D3DXCreateTexture(LPDIRECT3DDEVICE9 device, UINT width, UINT height, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, LPDIRECT3DTEXTURE9 *texture)
{
    if (!empty_result(device, texture)) return D3DERR_INVALIDCALL;
    const HRESULT hr = D3DXCheckTextureRequirements(device, &width, &height, &levels, usage, &format, pool);
    return FAILED(hr) ? hr : device->CreateTexture(width, height, levels, usage, format, pool, texture, nullptr);
}
HRESULT WINAPI D3DXCreateCubeTexture(LPDIRECT3DDEVICE9 device, UINT size, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, LPDIRECT3DCUBETEXTURE9 *texture)
{
    if (!empty_result(device, texture)) return D3DERR_INVALIDCALL;
    const HRESULT hr = D3DXCheckCubeTextureRequirements(device, &size, &levels, usage, &format, pool);
    return FAILED(hr) ? hr : device->CreateCubeTexture(size, levels, usage, format, pool, texture, nullptr);
}
HRESULT WINAPI D3DXCreateVolumeTexture(LPDIRECT3DDEVICE9 device, UINT width, UINT height, UINT depth, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool,
                                       LPDIRECT3DVOLUMETEXTURE9 *texture)
{
    if (!empty_result(device, texture)) return D3DERR_INVALIDCALL;
    const HRESULT hr = D3DXCheckVolumeTextureRequirements(device, &width, &height, &depth, &levels, usage, &format, pool);
    return FAILED(hr) ? hr : device->CreateVolumeTexture(width, height, depth, levels, usage, format, pool, texture, nullptr);
}

}
