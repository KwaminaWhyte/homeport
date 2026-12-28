/* D3DX 9 texture functions the kit adds beyond d3dx9tex.h: cubes, volumes, saving and normal maps.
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
struct ID3DXBuffer : public IUnknown {
    virtual LPVOID STDMETHODCALLTYPE GetBufferPointer() = 0;
    virtual UINT STDMETHODCALLTYPE GetBufferSize() = 0;
};
#else
typedef struct ID3DXBuffer ID3DXBuffer;
#endif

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

#ifdef __cplusplus
}
#endif

#endif
