/* D3DX 9: pictures out of a program's resources. They are raw data (RT_RCDATA) or bitmaps (RT_BITMAP, without the head of a .bmp file). */
#include "d3dx_extra.h"

#include <initializer_list>

namespace {

struct Found {
    const void *data = nullptr;
    UINT size = 0;
    template <class C> Found(HMODULE module, const C *name)
    {
        for (WORD type : {WORD(10) /* RT_RCDATA */, WORD(2) /* RT_BITMAP */}) {
            const HRSRC found = find(module, name, type);
            const HGLOBAL loaded = found ? LoadResource(module, found) : nullptr;
            data = loaded ? LockResource(loaded) : nullptr, size = data ? SizeofResource(module, found) : 0;
            if (size) return;
        }
        data = nullptr;
    }
    static HRSRC find(HMODULE module, LPCSTR name, WORD type) { return FindResourceA(module, name, MAKEINTRESOURCEA(type)); }
    static HRSRC find(HMODULE module, LPCWSTR name, WORD type) { return FindResourceW(module, name, MAKEINTRESOURCEW(type)); }
};

template <class T> void clear(T) {}
template <class I> void clear(I **out) { if (out) *out = nullptr; }

/* The same call for a file in memory, with a module and a name in place of the data and its size. */
template <class C, class... Rest> HRESULT from(HRESULT(WINAPI *memory)(LPCVOID, UINT, Rest...), HMODULE module, const C *name, Rest... rest)
{
    if (!name) return D3DERR_INVALIDCALL;
    const Found found(module, name);
    return found.data ? memory(found.data, found.size, rest...) : D3DXERR_INVALIDDATA;
}
template <class C, class... Rest>
HRESULT from(HRESULT(WINAPI *memory)(LPDIRECT3DDEVICE9, LPCVOID, UINT, Rest...), LPDIRECT3DDEVICE9 device, HMODULE module, const C *name, Rest... rest)
{
    (clear(rest), ...);
    if (!device || !name) return D3DERR_INVALIDCALL;
    const Found found(module, name);
    return found.data ? memory(device, found.data, found.size, rest...) : D3DXERR_INVALIDDATA;
}
template <class C, class Target, class Part, class... Rest>
HRESULT from(HRESULT(WINAPI *memory)(Target, const PALETTEENTRY *, const Part *, LPCVOID, UINT, Rest...), Target target, const PALETTEENTRY *palette, const Part *part, HMODULE module,
             const C *name, Rest... rest)
{
    if (!target || !name) return D3DERR_INVALIDCALL;
    const Found found(module, name);
    return found.data ? memory(target, palette, part, found.data, found.size, rest...) : D3DXERR_INVALIDDATA;
}

}

#define BOTH(name, memory, parameters, ...) \
    HRESULT WINAPI name##A parameters(LPCSTR) { return from(memory, __VA_ARGS__); } \
    HRESULT WINAPI name##W parameters(LPCWSTR) { return from(memory, __VA_ARGS__); }

#define INFO(C) (HMODULE module, C name, D3DXIMAGE_INFO *info)
BOTH(D3DXGetImageInfoFromResource, D3DXGetImageInfoFromFileInMemory, INFO, module, name, info)
#define SURFACE(C) (LPDIRECT3DSURFACE9 target, const PALETTEENTRY *palette, const RECT *part, HMODULE module, C name, const RECT *source, DWORD filter, D3DCOLOR key, D3DXIMAGE_INFO *info)
BOTH(D3DXLoadSurfaceFromResource, D3DXLoadSurfaceFromFileInMemory, SURFACE, target, palette, part, module, name, source, filter, key, info)
#define VOLUME(C) (LPDIRECT3DVOLUME9 target, const PALETTEENTRY *palette, const D3DBOX *part, HMODULE module, C name, const D3DBOX *source, DWORD filter, D3DCOLOR key, D3DXIMAGE_INFO *info)
BOTH(D3DXLoadVolumeFromResource, D3DXLoadVolumeFromFileInMemory, VOLUME, target, palette, part, module, name, source, filter, key, info)

#define TEXTURE(C) (LPDIRECT3DDEVICE9 device, HMODULE module, C name, LPDIRECT3DTEXTURE9 *texture)
BOTH(D3DXCreateTextureFromResource, D3DXCreateTextureFromFileInMemory, TEXTURE, device, module, name, texture)
#define CUBE(C) (LPDIRECT3DDEVICE9 device, HMODULE module, C name, LPDIRECT3DCUBETEXTURE9 *texture)
BOTH(D3DXCreateCubeTextureFromResource, D3DXCreateCubeTextureFromFileInMemory, CUBE, device, module, name, texture)
#define VOLUME_TEXTURE(C) (LPDIRECT3DDEVICE9 device, HMODULE module, C name, LPDIRECT3DVOLUMETEXTURE9 *texture)
BOTH(D3DXCreateVolumeTextureFromResource, D3DXCreateVolumeTextureFromFileInMemory, VOLUME_TEXTURE, device, module, name, texture)

#define TEXTURE_EX(C) (LPDIRECT3DDEVICE9 device, HMODULE module, C name, UINT width, UINT height, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, DWORD filter, \
                       DWORD mip_filter, D3DCOLOR key, D3DXIMAGE_INFO *info, PALETTEENTRY *palette, LPDIRECT3DTEXTURE9 *texture)
BOTH(D3DXCreateTextureFromResourceEx, D3DXCreateTextureFromFileInMemoryEx, TEXTURE_EX, device, module, name, width, height, levels, usage, format, pool, filter, mip_filter, key, info,
     palette, texture)
#define CUBE_EX(C) (LPDIRECT3DDEVICE9 device, HMODULE module, C name, UINT size, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, DWORD filter, DWORD mip_filter, \
                    D3DCOLOR key, D3DXIMAGE_INFO *info, PALETTEENTRY *palette, LPDIRECT3DCUBETEXTURE9 *texture)
BOTH(D3DXCreateCubeTextureFromResourceEx, D3DXCreateCubeTextureFromFileInMemoryEx, CUBE_EX, device, module, name, size, levels, usage, format, pool, filter, mip_filter, key, info, palette,
     texture)
#define VOLUME_EX(C) (LPDIRECT3DDEVICE9 device, HMODULE module, C name, UINT width, UINT height, UINT depth, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, DWORD filter, \
                      DWORD mip_filter, D3DCOLOR key, D3DXIMAGE_INFO *info, PALETTEENTRY *palette, LPDIRECT3DVOLUMETEXTURE9 *texture)
BOTH(D3DXCreateVolumeTextureFromResourceEx, D3DXCreateVolumeTextureFromFileInMemoryEx, VOLUME_EX, device, module, name, width, height, depth, levels, usage, format, pool, filter,
     mip_filter, key, info, palette, texture)
