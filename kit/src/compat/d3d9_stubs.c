/* Stand-ins for the Direct3D 9 and D3DX entry points when a converted game has not linked kit_d3d9. */
#include <stdint.h>
#include <string.h>
#include "../../include_d3d9/d3dx9.h"

#define WEAK __attribute__((weak))

WEAK IDirect3D9 *WINAPI Direct3DCreate9(UINT sdk)
{
    (void)sdk;
    return 0;
}
WEAK HRESULT WINAPI Direct3DCreate9Ex(UINT sdk, IDirect3D9Ex **out)
{
    (void)sdk;
    if (out) *out = 0;
    return (HRESULT)0x80004001u;
}
WEAK BOOL WINAPI D3DXCheckVersion(UINT d3dsdk, UINT d3dxsdk)
{
    (void)d3dsdk, (void)d3dxsdk;
    return FALSE;
}
WEAK HRESULT WINAPI D3DXGetImageInfoFromFileInMemory(LPCVOID data, UINT size, D3DXIMAGE_INFO *info)
{
    (void)data, (void)size;
    if (info) memset(info, 0, sizeof *info);
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXCreateTextureFromFileInMemory(LPDIRECT3DDEVICE9 device, LPCVOID data, UINT size, LPDIRECT3DTEXTURE9 *texture)
{
    (void)device, (void)data, (void)size;
    if (texture) *texture = 0;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXCreateTextureFromFileInMemoryEx(LPDIRECT3DDEVICE9 device, LPCVOID data, UINT size, UINT width,
    UINT height, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, DWORD filter, DWORD mip_filter,
    D3DCOLOR color_key, D3DXIMAGE_INFO *info, PALETTEENTRY *palette, LPDIRECT3DTEXTURE9 *texture)
{
    (void)device, (void)data, (void)size, (void)width, (void)height, (void)levels, (void)usage, (void)format;
    (void)pool, (void)filter, (void)mip_filter, (void)color_key, (void)info, (void)palette;
    if (texture) *texture = 0;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXLoadSurfaceFromFileInMemory(LPDIRECT3DSURFACE9 target, const PALETTEENTRY *target_palette,
    const RECT *target_rect, LPCVOID data, UINT size, const RECT *source_rect, DWORD filter, D3DCOLOR color_key,
    D3DXIMAGE_INFO *info)
{
    (void)target, (void)target_palette, (void)target_rect, (void)data, (void)size, (void)source_rect;
    (void)filter, (void)color_key, (void)info;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXLoadSurfaceFromMemory(LPDIRECT3DSURFACE9 target, const PALETTEENTRY *target_palette,
    const RECT *target_rect, LPCVOID memory, D3DFORMAT format, UINT pitch, const PALETTEENTRY *palette,
    const RECT *source_rect, DWORD filter, D3DCOLOR color_key)
{
    (void)target, (void)target_palette, (void)target_rect, (void)memory, (void)format, (void)pitch;
    (void)palette, (void)source_rect, (void)filter, (void)color_key;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXLoadSurfaceFromSurface(LPDIRECT3DSURFACE9 target, const PALETTEENTRY *target_palette,
    const RECT *target_rect, LPDIRECT3DSURFACE9 source, const PALETTEENTRY *source_palette, const RECT *source_rect,
    DWORD filter, D3DCOLOR color_key)
{
    (void)target, (void)target_palette, (void)target_rect, (void)source, (void)source_palette;
    (void)source_rect, (void)filter, (void)color_key;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXFilterTexture(LPDIRECT3DBASETEXTURE9 texture, const PALETTEENTRY *palette, UINT source_level,
    DWORD filter)
{
    (void)texture, (void)palette, (void)source_level, (void)filter;
    return (HRESULT)0x80004001u;
}
