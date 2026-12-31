/* D3DX 9 texture functions the kit adds beyond d3dx9tex.h: cubes, volumes, saving, filling, resources and normal maps.
 * Written for the kit from Microsoft's public D3DX reference. */
#ifndef KIT_D3DX_EXTRA_H
#define KIT_D3DX_EXTRA_H

#include "../../include_d3d9/d3dx9.h"

#define D3DX_CHANNEL_RED 0
#define D3DX_CHANNEL_GREEN 1
#define D3DX_CHANNEL_BLUE 2
#define D3DX_CHANNEL_ALPHA 3
#define D3DX_CHANNEL_LUMINANCE 4

#define D3DX_NORMALMAP_MIRROR_U (1 << 16)
#define D3DX_NORMALMAP_MIRROR_V (2 << 16)
#define D3DX_NORMALMAP_MIRROR (3 << 16)
#define D3DX_NORMALMAP_INVERTSIGN (8 << 16)
#define D3DX_NORMALMAP_COMPUTE_OCCLUSION (16 << 16)

#ifdef __cplusplus
extern "C" {
#endif

HRESULT WINAPI D3DXCreateCubeTextureFromFileInMemory(LPDIRECT3DDEVICE9 device, LPCVOID data, UINT size,
                                                     LPDIRECT3DCUBETEXTURE9 *texture);
HRESULT WINAPI D3DXCreateCubeTextureFromFileInMemoryEx(LPDIRECT3DDEVICE9 device, LPCVOID data, UINT size, UINT edge,
                                                       UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool,
                                                       DWORD filter, DWORD mip_filter, D3DCOLOR color_key,
                                                       D3DXIMAGE_INFO *info, PALETTEENTRY *palette,
                                                       LPDIRECT3DCUBETEXTURE9 *texture);
HRESULT WINAPI D3DXFilterCubeTexture(LPDIRECT3DCUBETEXTURE9 cube, const PALETTEENTRY *palette, UINT source_level,
                                     DWORD filter);
HRESULT WINAPI D3DXCreateVolumeTextureFromFileInMemory(LPDIRECT3DDEVICE9 device, LPCVOID data, UINT size,
                                                       LPDIRECT3DVOLUMETEXTURE9 *texture);
HRESULT WINAPI D3DXCreateVolumeTextureFromFileInMemoryEx(LPDIRECT3DDEVICE9 device, LPCVOID data, UINT size,
                                                         UINT width, UINT height, UINT depth, UINT levels,
                                                         DWORD usage, D3DFORMAT format, D3DPOOL pool, DWORD filter,
                                                         DWORD mip_filter, D3DCOLOR color_key, D3DXIMAGE_INFO *info,
                                                         PALETTEENTRY *palette, LPDIRECT3DVOLUMETEXTURE9 *texture);
HRESULT WINAPI D3DXFilterVolumeTexture(LPDIRECT3DVOLUMETEXTURE9 volume, const PALETTEENTRY *palette, UINT source_level,
                                       DWORD filter);
HRESULT WINAPI D3DXLoadVolumeFromMemory(LPDIRECT3DVOLUME9 target, const PALETTEENTRY *target_palette,
                                        const D3DBOX *target_box, LPCVOID memory, D3DFORMAT format, UINT row_pitch,
                                        UINT slice_pitch, const PALETTEENTRY *palette, const D3DBOX *source_box,
                                        DWORD filter, D3DCOLOR color_key);
HRESULT WINAPI D3DXLoadVolumeFromFileInMemory(LPDIRECT3DVOLUME9 target, const PALETTEENTRY *target_palette,
                                              const D3DBOX *target_box, LPCVOID data, UINT size,
                                              const D3DBOX *source_box, DWORD filter, D3DCOLOR color_key,
                                              D3DXIMAGE_INFO *info);
HRESULT WINAPI D3DXLoadVolumeFromVolume(LPDIRECT3DVOLUME9 target, const PALETTEENTRY *target_palette,
                                        const D3DBOX *target_box, LPDIRECT3DVOLUME9 source,
                                        const PALETTEENTRY *source_palette, const D3DBOX *source_box, DWORD filter,
                                        D3DCOLOR color_key);
HRESULT WINAPI D3DXComputeNormalMap(LPDIRECT3DTEXTURE9 texture, LPDIRECT3DTEXTURE9 source,
                                    const PALETTEENTRY *palette, DWORD flags, DWORD channel, FLOAT amplitude);
HRESULT WINAPI D3DXSaveSurfaceToFileA(LPCSTR file, D3DXIMAGE_FILEFORMAT format, LPDIRECT3DSURFACE9 surface,
                                      const PALETTEENTRY *palette, const RECT *rect);
HRESULT WINAPI D3DXSaveSurfaceToFileW(LPCWSTR file, D3DXIMAGE_FILEFORMAT format, LPDIRECT3DSURFACE9 surface,
                                      const PALETTEENTRY *palette, const RECT *rect);
HRESULT WINAPI D3DXSaveSurfaceToFileInMemory(ID3DXBuffer **buffer, D3DXIMAGE_FILEFORMAT format,
                                             LPDIRECT3DSURFACE9 surface, const PALETTEENTRY *palette, const RECT *rect);
HRESULT WINAPI D3DXSaveTextureToFileA(LPCSTR file, D3DXIMAGE_FILEFORMAT format, LPDIRECT3DBASETEXTURE9 texture,
                                      const PALETTEENTRY *palette);
HRESULT WINAPI D3DXSaveTextureToFileW(LPCWSTR file, D3DXIMAGE_FILEFORMAT format, LPDIRECT3DBASETEXTURE9 texture,
                                      const PALETTEENTRY *palette);
HRESULT WINAPI D3DXSaveTextureToFileInMemory(ID3DXBuffer **buffer, D3DXIMAGE_FILEFORMAT format,
                                             LPDIRECT3DBASETEXTURE9 texture, const PALETTEENTRY *palette);

HRESULT WINAPI D3DXSaveVolumeToFileA(LPCSTR file, D3DXIMAGE_FILEFORMAT format, LPDIRECT3DVOLUME9 volume, const PALETTEENTRY *palette, const D3DBOX *box);
HRESULT WINAPI D3DXSaveVolumeToFileW(LPCWSTR file, D3DXIMAGE_FILEFORMAT format, LPDIRECT3DVOLUME9 volume, const PALETTEENTRY *palette, const D3DBOX *box);
HRESULT WINAPI D3DXSaveVolumeToFileInMemory(ID3DXBuffer **buffer, D3DXIMAGE_FILEFORMAT format, LPDIRECT3DVOLUME9 volume, const PALETTEENTRY *palette, const D3DBOX *box);

/* The program's function gets the middle of each dot, 0 to 1 (a cube: -1 to 1), and the dot's size; it gives red, green, blue and alpha. */
typedef void(WINAPI *LPD3DXFILL2D)(struct D3DXVECTOR4 *out, const struct D3DXVECTOR2 *at, const struct D3DXVECTOR2 *size, LPVOID data);
typedef void(WINAPI *LPD3DXFILL3D)(struct D3DXVECTOR4 *out, const struct D3DXVECTOR3 *at, const struct D3DXVECTOR3 *size, LPVOID data);
HRESULT WINAPI D3DXFillTexture(LPDIRECT3DTEXTURE9 texture, LPD3DXFILL2D function, LPVOID data);
HRESULT WINAPI D3DXFillCubeTexture(LPDIRECT3DCUBETEXTURE9 texture, LPD3DXFILL3D function, LPVOID data);
HRESULT WINAPI D3DXFillVolumeTexture(LPDIRECT3DVOLUMETEXTURE9 texture, LPD3DXFILL3D function, LPVOID data);

/* Out of the resources of a module: raw data or bitmaps. */
HRESULT WINAPI D3DXGetImageInfoFromResourceA(HMODULE module, LPCSTR name, D3DXIMAGE_INFO *info);
HRESULT WINAPI D3DXGetImageInfoFromResourceW(HMODULE module, LPCWSTR name, D3DXIMAGE_INFO *info);
HRESULT WINAPI D3DXLoadSurfaceFromResourceA(LPDIRECT3DSURFACE9 target, const PALETTEENTRY *palette, const RECT *part, HMODULE module, LPCSTR name, const RECT *source, DWORD filter,
    D3DCOLOR key, D3DXIMAGE_INFO *info);
HRESULT WINAPI D3DXLoadSurfaceFromResourceW(LPDIRECT3DSURFACE9 target, const PALETTEENTRY *palette, const RECT *part, HMODULE module, LPCWSTR name, const RECT *source, DWORD filter,
    D3DCOLOR key, D3DXIMAGE_INFO *info);
HRESULT WINAPI D3DXLoadVolumeFromResourceA(LPDIRECT3DVOLUME9 target, const PALETTEENTRY *palette, const D3DBOX *part, HMODULE module, LPCSTR name, const D3DBOX *source, DWORD filter,
    D3DCOLOR key, D3DXIMAGE_INFO *info);
HRESULT WINAPI D3DXLoadVolumeFromResourceW(LPDIRECT3DVOLUME9 target, const PALETTEENTRY *palette, const D3DBOX *part, HMODULE module, LPCWSTR name, const D3DBOX *source, DWORD filter,
    D3DCOLOR key, D3DXIMAGE_INFO *info);
HRESULT WINAPI D3DXCreateTextureFromResourceA(LPDIRECT3DDEVICE9 device, HMODULE module, LPCSTR name, LPDIRECT3DTEXTURE9 *texture);
HRESULT WINAPI D3DXCreateTextureFromResourceW(LPDIRECT3DDEVICE9 device, HMODULE module, LPCWSTR name, LPDIRECT3DTEXTURE9 *texture);
HRESULT WINAPI D3DXCreateCubeTextureFromResourceA(LPDIRECT3DDEVICE9 device, HMODULE module, LPCSTR name, LPDIRECT3DCUBETEXTURE9 *texture);
HRESULT WINAPI D3DXCreateCubeTextureFromResourceW(LPDIRECT3DDEVICE9 device, HMODULE module, LPCWSTR name, LPDIRECT3DCUBETEXTURE9 *texture);
HRESULT WINAPI D3DXCreateVolumeTextureFromResourceA(LPDIRECT3DDEVICE9 device, HMODULE module, LPCSTR name, LPDIRECT3DVOLUMETEXTURE9 *texture);
HRESULT WINAPI D3DXCreateVolumeTextureFromResourceW(LPDIRECT3DDEVICE9 device, HMODULE module, LPCWSTR name, LPDIRECT3DVOLUMETEXTURE9 *texture);
HRESULT WINAPI D3DXCreateTextureFromResourceExA(LPDIRECT3DDEVICE9 device, HMODULE module, LPCSTR name, UINT width, UINT height, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool,
    DWORD filter, DWORD mip_filter, D3DCOLOR key, D3DXIMAGE_INFO *info, PALETTEENTRY *palette, LPDIRECT3DTEXTURE9 *texture);
HRESULT WINAPI D3DXCreateTextureFromResourceExW(LPDIRECT3DDEVICE9 device, HMODULE module, LPCWSTR name, UINT width, UINT height, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool,
    DWORD filter, DWORD mip_filter, D3DCOLOR key, D3DXIMAGE_INFO *info, PALETTEENTRY *palette, LPDIRECT3DTEXTURE9 *texture);
HRESULT WINAPI D3DXCreateCubeTextureFromResourceExA(LPDIRECT3DDEVICE9 device, HMODULE module, LPCSTR name, UINT size, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool,
    DWORD filter, DWORD mip_filter, D3DCOLOR key, D3DXIMAGE_INFO *info, PALETTEENTRY *palette, LPDIRECT3DCUBETEXTURE9 *texture);
HRESULT WINAPI D3DXCreateCubeTextureFromResourceExW(LPDIRECT3DDEVICE9 device, HMODULE module, LPCWSTR name, UINT size, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool,
    DWORD filter, DWORD mip_filter, D3DCOLOR key, D3DXIMAGE_INFO *info, PALETTEENTRY *palette, LPDIRECT3DCUBETEXTURE9 *texture);
HRESULT WINAPI D3DXCreateVolumeTextureFromResourceExA(LPDIRECT3DDEVICE9 device, HMODULE module, LPCSTR name, UINT width, UINT height, UINT depth, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool,
    DWORD filter, DWORD mip_filter, D3DCOLOR key, D3DXIMAGE_INFO *info, PALETTEENTRY *palette, LPDIRECT3DVOLUMETEXTURE9 *texture);
HRESULT WINAPI D3DXCreateVolumeTextureFromResourceExW(LPDIRECT3DDEVICE9 device, HMODULE module, LPCWSTR name, UINT width, UINT height, UINT depth, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool,
    DWORD filter, DWORD mip_filter, D3DCOLOR key, D3DXIMAGE_INFO *info, PALETTEENTRY *palette, LPDIRECT3DVOLUMETEXTURE9 *texture);

#ifdef __cplusplus
}
#endif

#endif
