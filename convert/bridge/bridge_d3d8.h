// Shared pieces of the bridge from converted Direct3D 8 calls to the kit's DXVK. Direct3D 9's header has types with the same
// names and other contents, so no file includes both, and what is shared here has names of its own.
#ifndef BRIDGE_D3D8_H
#define BRIDGE_D3D8_H

#include "bridge_methods.h"
#include "../../kit/include_d3d8/d3d8.h"

#define D3D8_NAME(T) struct Name_##T { static constexpr const char *text = #T; }
D3D8_NAME(IDirect3D8);
D3D8_NAME(IDirect3DDevice8);
D3D8_NAME(IDirect3DSwapChain8);
D3D8_NAME(IDirect3DTexture8);
D3D8_NAME(IDirect3DVolumeTexture8);
D3D8_NAME(IDirect3DCubeTexture8);
D3D8_NAME(IDirect3DVertexBuffer8);
D3D8_NAME(IDirect3DIndexBuffer8);
D3D8_NAME(IDirect3DSurface8);
D3D8_NAME(IDirect3DVolume8);
#undef D3D8_NAME

// These have the same layout in a 32-bit program, so methods get the program's own memory.
static_assert(sizeof(D3DADAPTER_IDENTIFIER8) == 1072 && sizeof(D3DCAPS8) == 212 && sizeof(D3DLIGHT8) == 104 && sizeof(D3DMATERIAL8) == 68 &&
              sizeof(D3DSURFACE_DESC) == 32 && sizeof(D3DVOLUME_DESC) == 32 && sizeof(D3DVERTEXBUFFER_DESC) == 24 && sizeof(D3DRECTPATCH_INFO) == 28,
              "as on Windows");

template <class T> T *d3d8_this(Cpu *c) { return static_cast<T *>(com_object(argument(c, 0))); }
inline HWND d3d8_window(uint32_t number) { return number ? static_cast<HWND>(object_of(number)) : nullptr; }
template <class T> const T *d3d8_place(uint32_t at) { return at ? pointer<const T>(at) : nullptr; }
inline uint32_t d3d8_number(IUnknown *object, const char *type) { return object ? com_number(object, type) : 0; }

// A texture given as the general interface. Programs cast it to the kind they know it is.
inline uint32_t d3d8_texture_number(IDirect3DBaseTexture8 *texture)
{
    if (!texture) return 0;
    D3DRESOURCETYPE type = texture->GetType();
    return com_number(texture, type == D3DRTYPE_CUBETEXTURE ? "IDirect3DCubeTexture8" : type == D3DRTYPE_VOLUMETEXTURE ? "IDirect3DVolumeTexture8" : "IDirect3DTexture8");
}

// D3DPRESENT_PARAMETERS: 13 slots in a 32-bit program, where a window is one of them.
inline D3DPRESENT_PARAMETERS d3d8_read_present(uint32_t at)
{
    D3DPRESENT_PARAMETERS p = {};
    if (!at) return p;
    p.BackBufferWidth = M32(at), p.BackBufferHeight = M32(at + 4), p.BackBufferFormat = static_cast<D3DFORMAT>(M32(at + 8)), p.BackBufferCount = M32(at + 12);
    p.MultiSampleType = static_cast<D3DMULTISAMPLE_TYPE>(M32(at + 16)), p.SwapEffect = static_cast<D3DSWAPEFFECT>(M32(at + 20));
    p.hDeviceWindow = d3d8_window(M32(at + 24)), p.Windowed = static_cast<BOOL>(M32(at + 28));
    p.EnableAutoDepthStencil = static_cast<BOOL>(M32(at + 32)), p.AutoDepthStencilFormat = static_cast<D3DFORMAT>(M32(at + 36)), p.Flags = M32(at + 40);
    p.FullScreen_RefreshRateInHz = M32(at + 44), p.FullScreen_PresentationInterval = M32(at + 48);
    return p;
}
// What the runtime fills in for a program that left it 0.
inline void d3d8_write_present(uint32_t at, const D3DPRESENT_PARAMETERS &p)
{
    M32(at) = p.BackBufferWidth, M32(at + 4) = p.BackBufferHeight, M32(at + 8) = p.BackBufferFormat, M32(at + 12) = p.BackBufferCount;
}

#endif
