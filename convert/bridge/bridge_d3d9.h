// Shared pieces of the bridge from converted Direct3D 9 and D3DX calls to the kit's DXVK.
#ifndef BRIDGE_D3D9_H
#define BRIDGE_D3D9_H

#include "bridge_methods.h"
#include "../../kit/include_d3d9/d3d9.h"
#include "../../kit/include_d3d9/d3dx9.h"

#define D3D9_NAME(T) struct Name_##T { static constexpr const char *text = #T; }
D3D9_NAME(IDirect3D9);
D3D9_NAME(IDirect3D9Ex);
D3D9_NAME(IDirect3DDevice9);
D3D9_NAME(IDirect3DDevice9Ex);
D3D9_NAME(IDirect3DStateBlock9);
D3D9_NAME(IDirect3DSwapChain9);
D3D9_NAME(IDirect3DSwapChain9Ex);
D3D9_NAME(IDirect3DResource9);
D3D9_NAME(IDirect3DVertexDeclaration9);
D3D9_NAME(IDirect3DVertexShader9);
D3D9_NAME(IDirect3DPixelShader9);
D3D9_NAME(IDirect3DBaseTexture9);
D3D9_NAME(IDirect3DTexture9);
D3D9_NAME(IDirect3DVolumeTexture9);
D3D9_NAME(IDirect3DCubeTexture9);
D3D9_NAME(IDirect3DVertexBuffer9);
D3D9_NAME(IDirect3DIndexBuffer9);
D3D9_NAME(IDirect3DSurface9);
D3D9_NAME(IDirect3DVolume9);
D3D9_NAME(IDirect3DQuery9);
#undef D3D9_NAME

inline void *d3d9_object(uint32_t guest_address)
{
    return guest_address ? static_cast<void *>(com_object(guest_address)) : nullptr;
}
inline uint32_t wrap_d3d9(void *object, const char *type)
{
    return object ? com_number(static_cast<IUnknown *>(object), type) : 0;
}

// Presentation parameters: the guest's HWND is 32 bits and the host's is 64.
struct GuestPresentParameters {
    uint32_t width, height, format, count, multisample_type, multisample_quality, swap_effect, window;
    int32_t windowed, auto_depth;
    uint32_t auto_depth_format, flags, refresh, interval;
};
static_assert(sizeof(GuestPresentParameters) == 56, "guest D3DPRESENT_PARAMETERS");
inline D3DPRESENT_PARAMETERS read_present(uint32_t at)
{
    D3DPRESENT_PARAMETERS p = {};
    if (!at) return p;
    p.BackBufferWidth = M32(at + 0), p.BackBufferHeight = M32(at + 4), p.BackBufferFormat = static_cast<D3DFORMAT>(M32(at + 8));
    p.BackBufferCount = M32(at + 12), p.MultiSampleType = static_cast<D3DMULTISAMPLE_TYPE>(M32(at + 16));
    p.MultiSampleQuality = M32(at + 20), p.SwapEffect = static_cast<D3DSWAPEFFECT>(M32(at + 24));
    p.hDeviceWindow = M32(at + 28) ? static_cast<HWND>(object_of(M32(at + 28))) : nullptr;
    p.Windowed = static_cast<BOOL>(M32(at + 32)), p.EnableAutoDepthStencil = static_cast<BOOL>(M32(at + 36));
    p.AutoDepthStencilFormat = static_cast<D3DFORMAT>(M32(at + 40)), p.Flags = M32(at + 44);
    p.FullScreen_RefreshRateInHz = M32(at + 48), p.PresentationInterval = M32(at + 52);
    return p;
}
inline void write_present(uint32_t at, const D3DPRESENT_PARAMETERS &p)
{
    if (!at) return;
    M32(at + 0) = p.BackBufferWidth, M32(at + 4) = p.BackBufferHeight, M32(at + 8) = p.BackBufferFormat;
    M32(at + 12) = p.BackBufferCount, M32(at + 16) = p.MultiSampleType, M32(at + 20) = p.MultiSampleQuality;
    M32(at + 24) = p.SwapEffect, M32(at + 28) = p.hDeviceWindow ? number_of(p.hDeviceWindow) : 0;
    M32(at + 32) = p.Windowed, M32(at + 36) = p.EnableAutoDepthStencil, M32(at + 40) = p.AutoDepthStencilFormat;
    M32(at + 44) = p.Flags, M32(at + 48) = p.FullScreen_RefreshRateInHz, M32(at + 52) = p.PresentationInterval;
}

// A size chosen for a lock: rows of pixels, or rows of 4 by 4 blocks for compressed pictures.
inline uint32_t d3d9_lock_size(const D3DSURFACE_DESC &desc, int pitch, const RECT *rect)
{
    uint32_t rows = rect ? static_cast<uint32_t>(rect->bottom - rect->top) : desc.Height;
    bool compressed = desc.Format == D3DFMT_DXT1 || desc.Format == D3DFMT_DXT2 || desc.Format == D3DFMT_DXT3 ||
                      desc.Format == D3DFMT_DXT4 || desc.Format == D3DFMT_DXT5;
    if (compressed) rows = (rows + 3) / 4;
    uint32_t step = pitch < 0 ? static_cast<uint32_t>(-pitch) : static_cast<uint32_t>(pitch);
    uint64_t size = static_cast<uint64_t>(step) * rows;
    return size > 0x7fffffffu ? 0 : static_cast<uint32_t>(size);
}

#endif
