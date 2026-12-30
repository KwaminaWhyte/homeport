/* Stand-ins for the Direct3D 9 and D3DX entry points when a converted game has not linked kit_d3d9. */
#include <stdint.h>
#include <string.h>
#include "../../include_d3d9/d3dx9.h"
#include "../../src/d3d9/d3dx_math.h"
#include "../../src/d3d9/d3dx_extra.h"

#define WEAK __attribute__((weak))
#define WEAK0(ret, name, ...) WEAK ret WINAPI name(__VA_ARGS__) { return (ret)0; }
#define WEAK_VOID(name, ...) WEAK void WINAPI name(__VA_ARGS__) {}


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

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-parameter"

/* D3DX math functions: without kit_d3d9 they only need to exist so a converted program links. */
WEAK0(D3DXMATRIX *, D3DXMatrixIdentity, D3DXMATRIX * p0)
WEAK0(BOOL, D3DXMatrixIsIdentity, const D3DXMATRIX * p0)
WEAK0(D3DXMATRIX *, D3DXMatrixTranslation, D3DXMATRIX * p0, FLOAT p1, FLOAT p2, FLOAT p3)
WEAK0(D3DXMATRIX *, D3DXMatrixScaling, D3DXMATRIX * p0, FLOAT p1, FLOAT p2, FLOAT p3)
WEAK0(D3DXMATRIX *, D3DXMatrixRotationX, D3DXMATRIX * p0, FLOAT p1)
WEAK0(D3DXMATRIX *, D3DXMatrixRotationY, D3DXMATRIX * p0, FLOAT p1)
WEAK0(D3DXMATRIX *, D3DXMatrixRotationZ, D3DXMATRIX * p0, FLOAT p1)
WEAK0(D3DXMATRIX *, D3DXMatrixRotationAxis, D3DXMATRIX * p0, const D3DXVECTOR3 * p1, FLOAT p2)
WEAK0(D3DXMATRIX *, D3DXMatrixRotationQuaternion, D3DXMATRIX * p0, const D3DXQUATERNION * p1)
WEAK0(D3DXMATRIX *, D3DXMatrixRotationYawPitchRoll, D3DXMATRIX * p0, FLOAT p1, FLOAT p2, FLOAT p3)
WEAK0(D3DXMATRIX *, D3DXMatrixLookAtLH, D3DXMATRIX * p0, const D3DXVECTOR3 * p1, const D3DXVECTOR3 * p2, const D3DXVECTOR3 * p3)
WEAK0(D3DXMATRIX *, D3DXMatrixLookAtRH, D3DXMATRIX * p0, const D3DXVECTOR3 * p1, const D3DXVECTOR3 * p2, const D3DXVECTOR3 * p3)
WEAK0(D3DXMATRIX *, D3DXMatrixPerspectiveLH, D3DXMATRIX * p0, FLOAT p1, FLOAT p2, FLOAT p3, FLOAT p4)
WEAK0(D3DXMATRIX *, D3DXMatrixPerspectiveRH, D3DXMATRIX * p0, FLOAT p1, FLOAT p2, FLOAT p3, FLOAT p4)
WEAK0(D3DXMATRIX *, D3DXMatrixPerspectiveFovLH, D3DXMATRIX * p0, FLOAT p1, FLOAT p2, FLOAT p3, FLOAT p4)
WEAK0(D3DXMATRIX *, D3DXMatrixPerspectiveFovRH, D3DXMATRIX * p0, FLOAT p1, FLOAT p2, FLOAT p3, FLOAT p4)
WEAK0(D3DXMATRIX *, D3DXMatrixPerspectiveOffCenterLH, D3DXMATRIX * p0, FLOAT p1, FLOAT p2, FLOAT p3, FLOAT p4, FLOAT p5, FLOAT p6)
WEAK0(D3DXMATRIX *, D3DXMatrixPerspectiveOffCenterRH, D3DXMATRIX * p0, FLOAT p1, FLOAT p2, FLOAT p3, FLOAT p4, FLOAT p5, FLOAT p6)
WEAK0(D3DXMATRIX *, D3DXMatrixOrthoLH, D3DXMATRIX * p0, FLOAT p1, FLOAT p2, FLOAT p3, FLOAT p4)
WEAK0(D3DXMATRIX *, D3DXMatrixOrthoRH, D3DXMATRIX * p0, FLOAT p1, FLOAT p2, FLOAT p3, FLOAT p4)
WEAK0(D3DXMATRIX *, D3DXMatrixOrthoOffCenterLH, D3DXMATRIX * p0, FLOAT p1, FLOAT p2, FLOAT p3, FLOAT p4, FLOAT p5, FLOAT p6)
WEAK0(D3DXMATRIX *, D3DXMatrixOrthoOffCenterRH, D3DXMATRIX * p0, FLOAT p1, FLOAT p2, FLOAT p3, FLOAT p4, FLOAT p5, FLOAT p6)
WEAK0(D3DXMATRIX *, D3DXMatrixMultiply, D3DXMATRIX * p0, const D3DXMATRIX * p1, const D3DXMATRIX * p2)
WEAK0(D3DXMATRIX *, D3DXMatrixMultiplyTranspose, D3DXMATRIX * p0, const D3DXMATRIX * p1, const D3DXMATRIX * p2)
WEAK0(D3DXMATRIX *, D3DXMatrixTranspose, D3DXMATRIX * p0, const D3DXMATRIX * p1)
WEAK0(D3DXMATRIX *, D3DXMatrixInverse, D3DXMATRIX * p0, FLOAT * p1, const D3DXMATRIX * p2)
WEAK0(FLOAT, D3DXMatrixDeterminant, const D3DXMATRIX * p0)
WEAK0(D3DXMATRIX *, D3DXMatrixAffineTransformation, D3DXMATRIX * p0, FLOAT p1, const D3DXVECTOR3 * p2, const D3DXQUATERNION * p3, const D3DXVECTOR3 * p4)
WEAK0(D3DXMATRIX *, D3DXMatrixAffineTransformation2D, D3DXMATRIX * p0, FLOAT p1, const D3DXVECTOR2 * p2, FLOAT p3, const D3DXVECTOR2 * p4)
WEAK0(D3DXMATRIX *, D3DXMatrixTransformation, D3DXMATRIX * p0, const D3DXVECTOR3 * p1, const D3DXQUATERNION * p2, const D3DXVECTOR3 * p3, const D3DXVECTOR3 * p4, const D3DXQUATERNION * p5, const D3DXVECTOR3 * p6)
WEAK0(D3DXMATRIX *, D3DXMatrixTransformation2D, D3DXMATRIX * p0, const D3DXVECTOR2 * p1, FLOAT p2, const D3DXVECTOR2 * p3, const D3DXVECTOR2 * p4, FLOAT p5, const D3DXVECTOR2 * p6)
WEAK0(HRESULT, D3DXMatrixDecompose, D3DXVECTOR3 * p0, D3DXQUATERNION * p1, D3DXVECTOR3 * p2, const D3DXMATRIX * p3)
WEAK0(D3DXMATRIX *, D3DXMatrixReflect, D3DXMATRIX * p0, const D3DXPLANE * p1)
WEAK0(D3DXMATRIX *, D3DXMatrixShadow, D3DXMATRIX * p0, const D3DXVECTOR4 * p1, const D3DXPLANE * p2)
WEAK0(D3DXVECTOR2 *, D3DXVec2Add, D3DXVECTOR2 * p0, const D3DXVECTOR2 * p1, const D3DXVECTOR2 * p2)
WEAK0(D3DXVECTOR2 *, D3DXVec2Subtract, D3DXVECTOR2 * p0, const D3DXVECTOR2 * p1, const D3DXVECTOR2 * p2)
WEAK0(D3DXVECTOR2 *, D3DXVec2Scale, D3DXVECTOR2 * p0, const D3DXVECTOR2 * p1, FLOAT p2)
WEAK0(D3DXVECTOR2 *, D3DXVec2Lerp, D3DXVECTOR2 * p0, const D3DXVECTOR2 * p1, const D3DXVECTOR2 * p2, FLOAT p3)
WEAK0(D3DXVECTOR2 *, D3DXVec2Minimize, D3DXVECTOR2 * p0, const D3DXVECTOR2 * p1, const D3DXVECTOR2 * p2)
WEAK0(D3DXVECTOR2 *, D3DXVec2Maximize, D3DXVECTOR2 * p0, const D3DXVECTOR2 * p1, const D3DXVECTOR2 * p2)
WEAK0(D3DXVECTOR2 *, D3DXVec2Normalize, D3DXVECTOR2 * p0, const D3DXVECTOR2 * p1)
WEAK0(D3DXVECTOR2 *, D3DXVec2CatmullRom, D3DXVECTOR2 * p0, const D3DXVECTOR2 * p1, const D3DXVECTOR2 * p2, const D3DXVECTOR2 * p3, const D3DXVECTOR2 * p4, FLOAT p5)
WEAK0(D3DXVECTOR2 *, D3DXVec2Hermite, D3DXVECTOR2 * p0, const D3DXVECTOR2 * p1, const D3DXVECTOR2 * p2, const D3DXVECTOR2 * p3, const D3DXVECTOR2 * p4, FLOAT p5)
WEAK0(D3DXVECTOR2 *, D3DXVec2BaryCentric, D3DXVECTOR2 * p0, const D3DXVECTOR2 * p1, const D3DXVECTOR2 * p2, const D3DXVECTOR2 * p3, FLOAT p4, FLOAT p5)
WEAK0(FLOAT, D3DXVec2Dot, const D3DXVECTOR2 * p0, const D3DXVECTOR2 * p1)
WEAK0(FLOAT, D3DXVec2Length, const D3DXVECTOR2 * p0)
WEAK0(FLOAT, D3DXVec2LengthSq, const D3DXVECTOR2 * p0)
WEAK0(D3DXVECTOR4 *, D3DXVec2Transform, D3DXVECTOR4 * p0, const D3DXVECTOR2 * p1, const D3DXMATRIX * p2)
WEAK0(D3DXVECTOR2 *, D3DXVec2TransformCoord, D3DXVECTOR2 * p0, const D3DXVECTOR2 * p1, const D3DXMATRIX * p2)
WEAK0(D3DXVECTOR2 *, D3DXVec2TransformNormal, D3DXVECTOR2 * p0, const D3DXVECTOR2 * p1, const D3DXMATRIX * p2)
WEAK0(D3DXVECTOR4 *, D3DXVec2TransformArray, D3DXVECTOR4 * p0, UINT p1, const D3DXVECTOR2 * p2, UINT p3, const D3DXMATRIX * p4, UINT p5)
WEAK0(D3DXVECTOR2 *, D3DXVec2TransformCoordArray, D3DXVECTOR2 * p0, UINT p1, const D3DXVECTOR2 * p2, UINT p3, const D3DXMATRIX * p4, UINT p5)
WEAK0(D3DXVECTOR2 *, D3DXVec2TransformNormalArray, D3DXVECTOR2 * p0, UINT p1, const D3DXVECTOR2 * p2, UINT p3, const D3DXMATRIX * p4, UINT p5)
WEAK0(D3DXVECTOR3 *, D3DXVec3Add, D3DXVECTOR3 * p0, const D3DXVECTOR3 * p1, const D3DXVECTOR3 * p2)
WEAK0(D3DXVECTOR3 *, D3DXVec3Subtract, D3DXVECTOR3 * p0, const D3DXVECTOR3 * p1, const D3DXVECTOR3 * p2)
WEAK0(D3DXVECTOR3 *, D3DXVec3Scale, D3DXVECTOR3 * p0, const D3DXVECTOR3 * p1, FLOAT p2)
WEAK0(D3DXVECTOR3 *, D3DXVec3Lerp, D3DXVECTOR3 * p0, const D3DXVECTOR3 * p1, const D3DXVECTOR3 * p2, FLOAT p3)
WEAK0(D3DXVECTOR3 *, D3DXVec3Minimize, D3DXVECTOR3 * p0, const D3DXVECTOR3 * p1, const D3DXVECTOR3 * p2)
WEAK0(D3DXVECTOR3 *, D3DXVec3Maximize, D3DXVECTOR3 * p0, const D3DXVECTOR3 * p1, const D3DXVECTOR3 * p2)
WEAK0(D3DXVECTOR3 *, D3DXVec3Normalize, D3DXVECTOR3 * p0, const D3DXVECTOR3 * p1)
WEAK0(D3DXVECTOR3 *, D3DXVec3Cross, D3DXVECTOR3 * p0, const D3DXVECTOR3 * p1, const D3DXVECTOR3 * p2)
WEAK0(D3DXVECTOR3 *, D3DXVec3CatmullRom, D3DXVECTOR3 * p0, const D3DXVECTOR3 * p1, const D3DXVECTOR3 * p2, const D3DXVECTOR3 * p3, const D3DXVECTOR3 * p4, FLOAT p5)
WEAK0(D3DXVECTOR3 *, D3DXVec3Hermite, D3DXVECTOR3 * p0, const D3DXVECTOR3 * p1, const D3DXVECTOR3 * p2, const D3DXVECTOR3 * p3, const D3DXVECTOR3 * p4, FLOAT p5)
WEAK0(D3DXVECTOR3 *, D3DXVec3BaryCentric, D3DXVECTOR3 * p0, const D3DXVECTOR3 * p1, const D3DXVECTOR3 * p2, const D3DXVECTOR3 * p3, FLOAT p4, FLOAT p5)
WEAK0(FLOAT, D3DXVec3Dot, const D3DXVECTOR3 * p0, const D3DXVECTOR3 * p1)
WEAK0(FLOAT, D3DXVec3Length, const D3DXVECTOR3 * p0)
WEAK0(FLOAT, D3DXVec3LengthSq, const D3DXVECTOR3 * p0)
WEAK0(D3DXVECTOR4 *, D3DXVec3Transform, D3DXVECTOR4 * p0, const D3DXVECTOR3 * p1, const D3DXMATRIX * p2)
WEAK0(D3DXVECTOR3 *, D3DXVec3TransformCoord, D3DXVECTOR3 * p0, const D3DXVECTOR3 * p1, const D3DXMATRIX * p2)
WEAK0(D3DXVECTOR3 *, D3DXVec3TransformNormal, D3DXVECTOR3 * p0, const D3DXVECTOR3 * p1, const D3DXMATRIX * p2)
WEAK0(D3DXVECTOR4 *, D3DXVec3TransformArray, D3DXVECTOR4 * p0, UINT p1, const D3DXVECTOR3 * p2, UINT p3, const D3DXMATRIX * p4, UINT p5)
WEAK0(D3DXVECTOR3 *, D3DXVec3TransformCoordArray, D3DXVECTOR3 * p0, UINT p1, const D3DXVECTOR3 * p2, UINT p3, const D3DXMATRIX * p4, UINT p5)
WEAK0(D3DXVECTOR3 *, D3DXVec3TransformNormalArray, D3DXVECTOR3 * p0, UINT p1, const D3DXVECTOR3 * p2, UINT p3, const D3DXMATRIX * p4, UINT p5)
WEAK0(D3DXVECTOR3 *, D3DXVec3Project, D3DXVECTOR3 * p0, const D3DXVECTOR3 * p1, const D3DVIEWPORT9 * p2, const D3DXMATRIX * p3, const D3DXMATRIX * p4, const D3DXMATRIX * p5)
WEAK0(D3DXVECTOR3 *, D3DXVec3Unproject, D3DXVECTOR3 * p0, const D3DXVECTOR3 * p1, const D3DVIEWPORT9 * p2, const D3DXMATRIX * p3, const D3DXMATRIX * p4, const D3DXMATRIX * p5)
WEAK0(D3DXVECTOR4 *, D3DXVec4Add, D3DXVECTOR4 * p0, const D3DXVECTOR4 * p1, const D3DXVECTOR4 * p2)
WEAK0(D3DXVECTOR4 *, D3DXVec4Subtract, D3DXVECTOR4 * p0, const D3DXVECTOR4 * p1, const D3DXVECTOR4 * p2)
WEAK0(D3DXVECTOR4 *, D3DXVec4Scale, D3DXVECTOR4 * p0, const D3DXVECTOR4 * p1, FLOAT p2)
WEAK0(D3DXVECTOR4 *, D3DXVec4Lerp, D3DXVECTOR4 * p0, const D3DXVECTOR4 * p1, const D3DXVECTOR4 * p2, FLOAT p3)
WEAK0(D3DXVECTOR4 *, D3DXVec4Minimize, D3DXVECTOR4 * p0, const D3DXVECTOR4 * p1, const D3DXVECTOR4 * p2)
WEAK0(D3DXVECTOR4 *, D3DXVec4Maximize, D3DXVECTOR4 * p0, const D3DXVECTOR4 * p1, const D3DXVECTOR4 * p2)
WEAK0(D3DXFLOAT16 *, D3DXFloat32To16Array, D3DXFLOAT16 * p0, const FLOAT * p1, UINT p2)
WEAK0(FLOAT *, D3DXFloat16To32Array, FLOAT * p0, const D3DXFLOAT16 * p1, UINT p2)
WEAK0(D3DXVECTOR4 *, D3DXVec4Normalize, D3DXVECTOR4 * p0, const D3DXVECTOR4 * p1)
WEAK0(D3DXVECTOR4 *, D3DXVec4Cross, D3DXVECTOR4 * p0, const D3DXVECTOR4 * p1, const D3DXVECTOR4 * p2, const D3DXVECTOR4 * p3)
WEAK0(D3DXVECTOR4 *, D3DXVec4CatmullRom, D3DXVECTOR4 * p0, const D3DXVECTOR4 * p1, const D3DXVECTOR4 * p2, const D3DXVECTOR4 * p3, const D3DXVECTOR4 * p4, FLOAT p5)
WEAK0(D3DXVECTOR4 *, D3DXVec4Hermite, D3DXVECTOR4 * p0, const D3DXVECTOR4 * p1, const D3DXVECTOR4 * p2, const D3DXVECTOR4 * p3, const D3DXVECTOR4 * p4, FLOAT p5)
WEAK0(D3DXVECTOR4 *, D3DXVec4BaryCentric, D3DXVECTOR4 * p0, const D3DXVECTOR4 * p1, const D3DXVECTOR4 * p2, const D3DXVECTOR4 * p3, FLOAT p4, FLOAT p5)
WEAK0(FLOAT, D3DXVec4Dot, const D3DXVECTOR4 * p0, const D3DXVECTOR4 * p1)
WEAK0(FLOAT, D3DXVec4Length, const D3DXVECTOR4 * p0)
WEAK0(FLOAT, D3DXVec4LengthSq, const D3DXVECTOR4 * p0)
WEAK0(D3DXVECTOR4 *, D3DXVec4Transform, D3DXVECTOR4 * p0, const D3DXVECTOR4 * p1, const D3DXMATRIX * p2)
WEAK0(D3DXVECTOR4 *, D3DXVec4TransformArray, D3DXVECTOR4 * p0, UINT p1, const D3DXVECTOR4 * p2, UINT p3, const D3DXMATRIX * p4, UINT p5)
WEAK0(D3DXQUATERNION *, D3DXQuaternionIdentity, D3DXQUATERNION * p0)
WEAK0(BOOL, D3DXQuaternionIsIdentity, const D3DXQUATERNION * p0)
WEAK0(D3DXQUATERNION *, D3DXQuaternionConjugate, D3DXQUATERNION * p0, const D3DXQUATERNION * p1)
WEAK0(D3DXQUATERNION *, D3DXQuaternionInverse, D3DXQUATERNION * p0, const D3DXQUATERNION * p1)
WEAK0(D3DXQUATERNION *, D3DXQuaternionNormalize, D3DXQUATERNION * p0, const D3DXQUATERNION * p1)
WEAK0(D3DXQUATERNION *, D3DXQuaternionMultiply, D3DXQUATERNION * p0, const D3DXQUATERNION * p1, const D3DXQUATERNION * p2)
WEAK0(D3DXQUATERNION *, D3DXQuaternionRotationAxis, D3DXQUATERNION * p0, const D3DXVECTOR3 * p1, FLOAT p2)
WEAK0(D3DXQUATERNION *, D3DXQuaternionRotationMatrix, D3DXQUATERNION * p0, const D3DXMATRIX * p1)
WEAK0(D3DXQUATERNION *, D3DXQuaternionRotationYawPitchRoll, D3DXQUATERNION * p0, FLOAT p1, FLOAT p2, FLOAT p3)
WEAK0(D3DXQUATERNION *, D3DXQuaternionSlerp, D3DXQUATERNION * p0, const D3DXQUATERNION * p1, const D3DXQUATERNION * p2, FLOAT p3)
WEAK0(D3DXQUATERNION *, D3DXQuaternionSquad, D3DXQUATERNION * p0, const D3DXQUATERNION * p1, const D3DXQUATERNION * p2, const D3DXQUATERNION * p3, const D3DXQUATERNION * p4, FLOAT p5)
WEAK_VOID(D3DXQuaternionSquadSetup, D3DXQUATERNION * p0, D3DXQUATERNION * p1, D3DXQUATERNION * p2, const D3DXQUATERNION * p3, const D3DXQUATERNION * p4, const D3DXQUATERNION * p5, const D3DXQUATERNION * p6)
WEAK0(D3DXQUATERNION *, D3DXQuaternionBaryCentric, D3DXQUATERNION * p0, const D3DXQUATERNION * p1, const D3DXQUATERNION * p2, const D3DXQUATERNION * p3, FLOAT p4, FLOAT p5)
WEAK0(D3DXQUATERNION *, D3DXQuaternionExp, D3DXQUATERNION * p0, const D3DXQUATERNION * p1)
WEAK0(D3DXQUATERNION *, D3DXQuaternionLn, D3DXQUATERNION * p0, const D3DXQUATERNION * p1)
WEAK_VOID(D3DXQuaternionToAxisAngle, const D3DXQUATERNION * p0, D3DXVECTOR3 * p1, FLOAT * p2)
WEAK0(FLOAT, D3DXQuaternionDot, const D3DXQUATERNION * p0, const D3DXQUATERNION * p1)
WEAK0(FLOAT, D3DXQuaternionLength, const D3DXQUATERNION * p0)
WEAK0(FLOAT, D3DXQuaternionLengthSq, const D3DXQUATERNION * p0)
WEAK0(D3DXPLANE *, D3DXPlaneFromPointNormal, D3DXPLANE * p0, const D3DXVECTOR3 * p1, const D3DXVECTOR3 * p2)
WEAK0(D3DXPLANE *, D3DXPlaneFromPoints, D3DXPLANE * p0, const D3DXVECTOR3 * p1, const D3DXVECTOR3 * p2, const D3DXVECTOR3 * p3)
WEAK0(D3DXPLANE *, D3DXPlaneNormalize, D3DXPLANE * p0, const D3DXPLANE * p1)
WEAK0(D3DXPLANE *, D3DXPlaneScale, D3DXPLANE * p0, const D3DXPLANE * p1, FLOAT p2)
WEAK0(FLOAT, D3DXPlaneDot, const D3DXPLANE * p0, const D3DXVECTOR4 * p1)
WEAK0(FLOAT, D3DXPlaneDotCoord, const D3DXPLANE * p0, const D3DXVECTOR3 * p1)
WEAK0(FLOAT, D3DXPlaneDotNormal, const D3DXPLANE * p0, const D3DXVECTOR3 * p1)
WEAK0(D3DXVECTOR3 *, D3DXPlaneIntersectLine, D3DXVECTOR3 * p0, const D3DXPLANE * p1, const D3DXVECTOR3 * p2, const D3DXVECTOR3 * p3)
WEAK0(D3DXPLANE *, D3DXPlaneTransform, D3DXPLANE * p0, const D3DXPLANE * p1, const D3DXMATRIX * p2)
WEAK0(D3DXPLANE *, D3DXPlaneTransformArray, D3DXPLANE * p0, UINT p1, const D3DXPLANE * p2, UINT p3, const D3DXMATRIX * p4, UINT p5)
WEAK0(D3DXCOLOR *, D3DXColorAdjustSaturation, D3DXCOLOR * p0, const D3DXCOLOR * p1, FLOAT p2)
WEAK0(D3DXCOLOR *, D3DXColorAdjustContrast, D3DXCOLOR * p0, const D3DXCOLOR * p1, FLOAT p2)
WEAK0(D3DXCOLOR *, D3DXColorLerp, D3DXCOLOR * p0, const D3DXCOLOR * p1, const D3DXCOLOR * p2, FLOAT p3)
WEAK0(D3DXCOLOR *, D3DXColorModulate, D3DXCOLOR * p0, const D3DXCOLOR * p1, const D3DXCOLOR * p2)
WEAK0(D3DXCOLOR *, D3DXColorNegative, D3DXCOLOR * p0, const D3DXCOLOR * p1)
WEAK0(D3DXCOLOR *, D3DXColorAdd, D3DXCOLOR * p0, const D3DXCOLOR * p1, const D3DXCOLOR * p2)
WEAK0(D3DXCOLOR *, D3DXColorSubtract, D3DXCOLOR * p0, const D3DXCOLOR * p1, const D3DXCOLOR * p2)
WEAK0(D3DXCOLOR *, D3DXColorScale, D3DXCOLOR * p0, const D3DXCOLOR * p1, FLOAT p2)
WEAK HRESULT WINAPI D3DXComputeBoundingBox(const D3DXVECTOR3 *first, DWORD count, DWORD stride, D3DXVECTOR3 *low, D3DXVECTOR3 *high)
{
    (void)first;
    (void)count;
    (void)stride;
    (void)low;
    (void)high;
    return E_FAIL;
}
WEAK HRESULT WINAPI D3DXComputeBoundingSphere(const D3DXVECTOR3 *first, DWORD count, DWORD stride, D3DXVECTOR3 *center, FLOAT *radius)
{
    (void)first;
    (void)count;
    (void)stride;
    (void)center;
    (void)radius;
    return E_FAIL;
}
WEAK0(BOOL, D3DXSphereBoundProbe, const D3DXVECTOR3 *center, FLOAT radius, const D3DXVECTOR3 *position, const D3DXVECTOR3 *direction)
WEAK0(BOOL, D3DXBoxBoundProbe, const D3DXVECTOR3 *low, const D3DXVECTOR3 *high, const D3DXVECTOR3 *position, const D3DXVECTOR3 *direction)
WEAK0(BOOL, D3DXIntersectTri, const D3DXVECTOR3 *v0, const D3DXVECTOR3 *v1, const D3DXVECTOR3 *v2, const D3DXVECTOR3 *position, const D3DXVECTOR3 *direction, FLOAT *u, FLOAT *v, FLOAT *distance)


/* Cube, volume, save and normal map D3DX entry points the bridge calls when kit_d3d9 is not linked. */
WEAK HRESULT WINAPI D3DXCreateCubeTextureFromFileInMemory(LPDIRECT3DDEVICE9 p0, LPCVOID p1, UINT p2, LPDIRECT3DCUBETEXTURE9 *p3)
{
    (void)p0; (void)p1; (void)p2;
    if (p3) *p3 = 0;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXCreateCubeTextureFromFileInMemoryEx(LPDIRECT3DDEVICE9 p0, LPCVOID p1, UINT p2, UINT p3, UINT p4,
    DWORD p5, D3DFORMAT p6, D3DPOOL p7, DWORD p8, DWORD p9, D3DCOLOR p10, D3DXIMAGE_INFO *p11, PALETTEENTRY *p12,
    LPDIRECT3DCUBETEXTURE9 *p13)
{
    if (p13) *p13 = 0;
    if (p11) memset(p11, 0, sizeof *p11);
    (void)p0; (void)p1; (void)p2; (void)p3; (void)p4; (void)p5; (void)p6; (void)p7; (void)p8; (void)p9; (void)p10; (void)p12;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXFilterCubeTexture(LPDIRECT3DCUBETEXTURE9 p0, const PALETTEENTRY *p1, UINT p2, DWORD p3)
{
    (void)p0; (void)p1; (void)p2; (void)p3;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXCheckTextureRequirements(LPDIRECT3DDEVICE9 p0, UINT *p1, UINT *p2, UINT *p3, DWORD p4, D3DFORMAT *p5, D3DPOOL p6)
{
    (void)p0; (void)p1; (void)p2; (void)p3; (void)p4; (void)p5; (void)p6;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXCheckCubeTextureRequirements(LPDIRECT3DDEVICE9 p0, UINT *p1, UINT *p2, DWORD p3, D3DFORMAT *p4, D3DPOOL p5)
{
    (void)p0; (void)p1; (void)p2; (void)p3; (void)p4; (void)p5;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXCheckVolumeTextureRequirements(LPDIRECT3DDEVICE9 p0, UINT *p1, UINT *p2, UINT *p3, UINT *p4, DWORD p5, D3DFORMAT *p6, D3DPOOL p7)
{
    (void)p0; (void)p1; (void)p2; (void)p3; (void)p4; (void)p5; (void)p6; (void)p7;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXCreateTexture(LPDIRECT3DDEVICE9 p0, UINT p1, UINT p2, UINT p3, DWORD p4, D3DFORMAT p5, D3DPOOL p6, LPDIRECT3DTEXTURE9 *p7)
{
    (void)p0; (void)p1; (void)p2; (void)p3; (void)p4; (void)p5; (void)p6;
    if (p7) *p7 = 0;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXCreateCubeTexture(LPDIRECT3DDEVICE9 p0, UINT p1, UINT p2, DWORD p3, D3DFORMAT p4, D3DPOOL p5, LPDIRECT3DCUBETEXTURE9 *p6)
{
    (void)p0; (void)p1; (void)p2; (void)p3; (void)p4; (void)p5;
    if (p6) *p6 = 0;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXCreateVolumeTexture(LPDIRECT3DDEVICE9 p0, UINT p1, UINT p2, UINT p3, UINT p4, DWORD p5, D3DFORMAT p6, D3DPOOL p7,
    LPDIRECT3DVOLUMETEXTURE9 *p8)
{
    (void)p0; (void)p1; (void)p2; (void)p3; (void)p4; (void)p5; (void)p6; (void)p7;
    if (p8) *p8 = 0;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXCreateVolumeTextureFromFileInMemory(LPDIRECT3DDEVICE9 p0, LPCVOID p1, UINT p2, LPDIRECT3DVOLUMETEXTURE9 *p3)
{
    (void)p0; (void)p1; (void)p2;
    if (p3) *p3 = 0;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXCreateVolumeTextureFromFileInMemoryEx(LPDIRECT3DDEVICE9 p0, LPCVOID p1, UINT p2, UINT p3, UINT p4,
    UINT p5, UINT p6, DWORD p7, D3DFORMAT p8, D3DPOOL p9, DWORD p10, DWORD p11, D3DCOLOR p12, D3DXIMAGE_INFO *p13,
    PALETTEENTRY *p14, LPDIRECT3DVOLUMETEXTURE9 *p15)
{
    if (p15) *p15 = 0;
    if (p13) memset(p13, 0, sizeof *p13);
    (void)p0; (void)p1; (void)p2; (void)p3; (void)p4; (void)p5; (void)p6; (void)p7; (void)p8; (void)p9; (void)p10; (void)p11; (void)p12; (void)p14;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXFilterVolumeTexture(LPDIRECT3DVOLUMETEXTURE9 p0, const PALETTEENTRY *p1, UINT p2, DWORD p3)
{
    (void)p0; (void)p1; (void)p2; (void)p3;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXLoadVolumeFromMemory(LPDIRECT3DVOLUME9 p0, const PALETTEENTRY *p1, const D3DBOX *p2,
    LPCVOID p3, D3DFORMAT p4, UINT p5, UINT p6, const PALETTEENTRY *p7, const D3DBOX *p8, DWORD p9, D3DCOLOR p10)
{
    (void)p0; (void)p1; (void)p2; (void)p3; (void)p4; (void)p5; (void)p6; (void)p7; (void)p8; (void)p9; (void)p10;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXLoadVolumeFromFileInMemory(LPDIRECT3DVOLUME9 p0, const PALETTEENTRY *p1, const D3DBOX *p2,
    LPCVOID p3, UINT p4, const D3DBOX *p5, DWORD p6, D3DCOLOR p7, D3DXIMAGE_INFO *p8)
{
    if (p8) memset(p8, 0, sizeof *p8);
    (void)p0; (void)p1; (void)p2; (void)p3; (void)p4; (void)p5; (void)p6; (void)p7;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXLoadVolumeFromVolume(LPDIRECT3DVOLUME9 p0, const PALETTEENTRY *p1, const D3DBOX *p2,
    LPDIRECT3DVOLUME9 p3, const PALETTEENTRY *p4, const D3DBOX *p5, DWORD p6, D3DCOLOR p7)
{
    (void)p0; (void)p1; (void)p2; (void)p3; (void)p4; (void)p5; (void)p6; (void)p7;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXComputeNormalMap(LPDIRECT3DTEXTURE9 p0, LPDIRECT3DTEXTURE9 p1, const PALETTEENTRY *p2,
    DWORD p3, DWORD p4, FLOAT p5)
{
    (void)p0; (void)p1; (void)p2; (void)p3; (void)p4; (void)p5;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXSaveSurfaceToFileA(LPCSTR p0, D3DXIMAGE_FILEFORMAT p1, LPDIRECT3DSURFACE9 p2,
    const PALETTEENTRY *p3, const RECT *p4)
{
    (void)p0; (void)p1; (void)p2; (void)p3; (void)p4;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXSaveSurfaceToFileW(LPCWSTR p0, D3DXIMAGE_FILEFORMAT p1, LPDIRECT3DSURFACE9 p2,
    const PALETTEENTRY *p3, const RECT *p4)
{
    (void)p0; (void)p1; (void)p2; (void)p3; (void)p4;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXSaveSurfaceToFileInMemory(ID3DXBuffer **p0, D3DXIMAGE_FILEFORMAT p1, LPDIRECT3DSURFACE9 p2,
    const PALETTEENTRY *p3, const RECT *p4)
{
    if (p0) *p0 = 0;
    (void)p1; (void)p2; (void)p3; (void)p4;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXSaveTextureToFileA(LPCSTR p0, D3DXIMAGE_FILEFORMAT p1, LPDIRECT3DBASETEXTURE9 p2,
    const PALETTEENTRY *p3)
{
    (void)p0; (void)p1; (void)p2; (void)p3;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXSaveTextureToFileW(LPCWSTR p0, D3DXIMAGE_FILEFORMAT p1, LPDIRECT3DBASETEXTURE9 p2,
    const PALETTEENTRY *p3)
{
    (void)p0; (void)p1; (void)p2; (void)p3;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXSaveTextureToFileInMemory(ID3DXBuffer **p0, D3DXIMAGE_FILEFORMAT p1, LPDIRECT3DBASETEXTURE9 p2,
    const PALETTEENTRY *p3)
{
    if (p0) *p0 = 0;
    (void)p1; (void)p2; (void)p3;
    return (HRESULT)0x80004001u;
}

WEAK HRESULT WINAPI D3DXLoadVolumeFromFileA(LPDIRECT3DVOLUME9 p0, const PALETTEENTRY *p1, const D3DBOX *p2,
    LPCSTR p3, const D3DBOX *p4, DWORD p5, D3DCOLOR p6, D3DXIMAGE_INFO *p7)
{
    if (p7) memset(p7, 0, sizeof *p7);
    (void)p0; (void)p1; (void)p2; (void)p3; (void)p4; (void)p5; (void)p6;
    return (HRESULT)0x80004001u;
}
WEAK HRESULT WINAPI D3DXLoadVolumeFromFileW(LPDIRECT3DVOLUME9 p0, const PALETTEENTRY *p1, const D3DBOX *p2,
    LPCWSTR p3, const D3DBOX *p4, DWORD p5, D3DCOLOR p6, D3DXIMAGE_INFO *p7)
{
    if (p7) memset(p7, 0, sizeof *p7);
    (void)p0; (void)p1; (void)p2; (void)p3; (void)p4; (void)p5; (void)p6;
    return (HRESULT)0x80004001u;
}

#pragma clang diagnostic pop
