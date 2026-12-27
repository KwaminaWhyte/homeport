/* D3DX 9 core types. Written for the kit from Microsoft's public D3DX reference. */
#ifndef KIT_D3DX9CORE_H
#define KIT_D3DX9CORE_H

#include "d3d9.h"

#define D3DX_VERSION 0x0902
#define D3DX_SDK_VERSION 43
#define D3DX_DEFAULT ((UINT)-1)
#define D3DX_DEFAULT_NONPOW2 ((UINT)-2)
#define D3DX_DEFAULT_FLOAT 3.402823466e+38f
#define D3DX_FROM_FILE ((UINT)-3)
#define D3DFMT_FROM_FILE ((D3DFORMAT)-3)

/* The high code bit pattern documented for D3DX results. */
#define _FACDD 0x876
#define MAKE_DDHRESULT(code) MAKE_HRESULT(1, _FACDD, code)
#define D3DXERR_CANNOTMODIFYINDEXBUFFER MAKE_DDHRESULT(2900)
#define D3DXERR_INVALIDMESH MAKE_DDHRESULT(2901)
#define D3DXERR_CANNOTATTRSORT MAKE_DDHRESULT(2902)
#define D3DXERR_SKINNINGNOTSUPPORTED MAKE_DDHRESULT(2903)
#define D3DXERR_TOOMANYINFLUENCES MAKE_DDHRESULT(2904)
#define D3DXERR_INVALIDDATA MAKE_DDHRESULT(2905)
#define D3DXERR_LOADEDMESHASNODATA MAKE_DDHRESULT(2906)
#define D3DXERR_DUPLICATENAMEDFRAGMENT MAKE_DDHRESULT(2907)
#define D3DXERR_CANNOTREMOVELASTITEM MAKE_DDHRESULT(2908)

/* Only the description: the kit has no ID3DXFont yet. */
typedef struct _D3DXFONT_DESCA {
    INT Height;
    UINT Width, Weight, MipLevels;
    BOOL Italic;
    BYTE CharSet, OutputPrecision, Quality, PitchAndFamily;
    CHAR FaceName[32];
} D3DXFONT_DESCA, *LPD3DXFONT_DESCA;
typedef struct _D3DXFONT_DESCW {
    INT Height;
    UINT Width, Weight, MipLevels;
    BOOL Italic;
    BYTE CharSet, OutputPrecision, Quality, PitchAndFamily;
    WCHAR FaceName[32];
} D3DXFONT_DESCW, *LPD3DXFONT_DESCW;
#ifdef UNICODE
typedef D3DXFONT_DESCW D3DXFONT_DESC, *LPD3DXFONT_DESC;
#else
typedef D3DXFONT_DESCA D3DXFONT_DESC, *LPD3DXFONT_DESC;
#endif

#ifdef __cplusplus
extern "C" {
#endif
BOOL WINAPI D3DXCheckVersion(UINT d3dsdk, UINT d3dxsdk);
#ifdef __cplusplus
}
#endif

#endif
