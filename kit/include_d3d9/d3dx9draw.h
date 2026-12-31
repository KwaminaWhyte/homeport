/* D3DX 9 sprites, text and lines. Written for the kit from Microsoft's public D3DX reference; d3dx9core.h brings it. */
#ifndef KIT_D3DX9DRAW_H
#define KIT_D3DX9DRAW_H

#include "d3dx9core.h"

typedef struct D3DXVECTOR2 D3DXVECTOR2;
typedef struct D3DXVECTOR3 D3DXVECTOR3;
typedef struct D3DXMATRIX D3DXMATRIX;

#define D3DXSPRITE_DONOTSAVESTATE (1 << 0)
#define D3DXSPRITE_DONOTMODIFY_RENDERSTATE (1 << 1)
#define D3DXSPRITE_OBJECTSPACE (1 << 2)
#define D3DXSPRITE_BILLBOARD (1 << 3)
#define D3DXSPRITE_ALPHABLEND (1 << 4)
#define D3DXSPRITE_SORT_TEXTURE (1 << 5)
#define D3DXSPRITE_SORT_DEPTH_FRONTTOBACK (1 << 6)
#define D3DXSPRITE_SORT_DEPTH_BACKTOFRONT (1 << 7)
#define D3DXSPRITE_DO_NOT_ADDREF_TEXTURE (1 << 8)

#ifdef __cplusplus
#define KIT_D3DX_IUNKNOWN /* these come from IUnknown */
#else
#define KIT_D3DX_IUNKNOWN \
    STDMETHOD(QueryInterface)(THIS_ REFIID iid, void **out) PURE; \
    STDMETHOD_(ULONG, AddRef)(THIS) PURE; \
    STDMETHOD_(ULONG, Release)(THIS) PURE;
#endif

#undef INTERFACE
#define INTERFACE ID3DXSprite
DECLARE_INTERFACE_(ID3DXSprite, IUnknown) {
    KIT_D3DX_IUNKNOWN
    STDMETHOD(GetDevice)(THIS_ LPDIRECT3DDEVICE9 *device) PURE;
    STDMETHOD(GetTransform)(THIS_ D3DXMATRIX *transform) PURE;
    STDMETHOD(SetTransform)(THIS_ const D3DXMATRIX *transform) PURE;
    STDMETHOD(SetWorldViewRH)(THIS_ const D3DXMATRIX *world, const D3DXMATRIX *view) PURE;
    STDMETHOD(SetWorldViewLH)(THIS_ const D3DXMATRIX *world, const D3DXMATRIX *view) PURE;
    STDMETHOD(Begin)(THIS_ DWORD flags) PURE;
    STDMETHOD(Draw)(THIS_ LPDIRECT3DTEXTURE9 texture, const RECT *source, const D3DXVECTOR3 *center, const D3DXVECTOR3 *position, D3DCOLOR color) PURE;
    STDMETHOD(Flush)(THIS) PURE;
    STDMETHOD(End)(THIS) PURE;
    STDMETHOD(OnLostDevice)(THIS) PURE;
    STDMETHOD(OnResetDevice)(THIS) PURE;
};
#undef INTERFACE
typedef ID3DXSprite *LPD3DXSPRITE;

#define INTERFACE ID3DXFont
DECLARE_INTERFACE_(ID3DXFont, IUnknown) {
    KIT_D3DX_IUNKNOWN
    STDMETHOD(GetDevice)(THIS_ LPDIRECT3DDEVICE9 *device) PURE;
    STDMETHOD(GetDescA)(THIS_ D3DXFONT_DESCA *desc) PURE;
    STDMETHOD(GetDescW)(THIS_ D3DXFONT_DESCW *desc) PURE;
    STDMETHOD_(BOOL, GetTextMetricsA)(THIS_ TEXTMETRICA *metrics) PURE;
    STDMETHOD_(BOOL, GetTextMetricsW)(THIS_ TEXTMETRICW *metrics) PURE;
    STDMETHOD_(HDC, GetDC)(THIS) PURE;
    STDMETHOD(GetGlyphData)(THIS_ UINT glyph, LPDIRECT3DTEXTURE9 *texture, RECT *black_box, POINT *cell) PURE;
    STDMETHOD(PreloadCharacters)(THIS_ UINT first, UINT last) PURE;
    STDMETHOD(PreloadGlyphs)(THIS_ UINT first, UINT last) PURE;
    STDMETHOD(PreloadTextA)(THIS_ LPCSTR text, INT count) PURE;
    STDMETHOD(PreloadTextW)(THIS_ LPCWSTR text, INT count) PURE;
    STDMETHOD_(INT, DrawTextA)(THIS_ LPD3DXSPRITE sprite, LPCSTR text, INT count, RECT *rect, DWORD format, D3DCOLOR color) PURE;
    STDMETHOD_(INT, DrawTextW)(THIS_ LPD3DXSPRITE sprite, LPCWSTR text, INT count, RECT *rect, DWORD format, D3DCOLOR color) PURE;
    STDMETHOD(OnLostDevice)(THIS) PURE;
    STDMETHOD(OnResetDevice)(THIS) PURE;
};
#undef INTERFACE
typedef ID3DXFont *LPD3DXFONT;

#define INTERFACE ID3DXLine
DECLARE_INTERFACE_(ID3DXLine, IUnknown) {
    KIT_D3DX_IUNKNOWN
    STDMETHOD(GetDevice)(THIS_ LPDIRECT3DDEVICE9 *device) PURE;
    STDMETHOD(Begin)(THIS) PURE;
    STDMETHOD(Draw)(THIS_ const D3DXVECTOR2 *points, DWORD count, D3DCOLOR color) PURE;
    STDMETHOD(DrawTransform)(THIS_ const D3DXVECTOR3 *points, DWORD count, const D3DXMATRIX *transform, D3DCOLOR color) PURE;
    STDMETHOD(SetPattern)(THIS_ DWORD pattern) PURE;
    STDMETHOD_(DWORD, GetPattern)(THIS) PURE;
    STDMETHOD(SetPatternScale)(THIS_ FLOAT scale) PURE;
    STDMETHOD_(FLOAT, GetPatternScale)(THIS) PURE;
    STDMETHOD(SetWidth)(THIS_ FLOAT width) PURE;
    STDMETHOD_(FLOAT, GetWidth)(THIS) PURE;
    STDMETHOD(SetAntialias)(THIS_ BOOL antialias) PURE;
    STDMETHOD_(BOOL, GetAntialias)(THIS) PURE;
    STDMETHOD(SetGLLines)(THIS_ BOOL gl_lines) PURE;
    STDMETHOD_(BOOL, GetGLLines)(THIS) PURE;
    STDMETHOD(End)(THIS) PURE;
    STDMETHOD(OnLostDevice)(THIS) PURE;
    STDMETHOD(OnResetDevice)(THIS) PURE;
};
#undef INTERFACE
typedef ID3DXLine *LPD3DXLINE;

typedef struct _D3DXRTS_DESC {
    UINT Width, Height;
    D3DFORMAT Format;
    BOOL DepthStencil;
    D3DFORMAT DepthStencilFormat;
} D3DXRTS_DESC, *LPD3DXRTS_DESC;
#define INTERFACE ID3DXRenderToSurface
DECLARE_INTERFACE_(ID3DXRenderToSurface, IUnknown) {
    KIT_D3DX_IUNKNOWN
    STDMETHOD(GetDevice)(THIS_ LPDIRECT3DDEVICE9 *device) PURE;
    STDMETHOD(GetDesc)(THIS_ D3DXRTS_DESC *desc) PURE;
    STDMETHOD(BeginScene)(THIS_ LPDIRECT3DSURFACE9 surface, const D3DVIEWPORT9 *viewport) PURE;
    STDMETHOD(EndScene)(THIS_ DWORD mip_filter) PURE;
    STDMETHOD(OnLostDevice)(THIS) PURE;
    STDMETHOD(OnResetDevice)(THIS) PURE;
};
#undef INTERFACE
typedef ID3DXRenderToSurface *LPD3DXRENDERTOSURFACE;

typedef struct _D3DXRTE_DESC {
    UINT Size, MipLevels;
    D3DFORMAT Format;
    BOOL DepthStencil;
    D3DFORMAT DepthStencilFormat;
} D3DXRTE_DESC, *LPD3DXRTE_DESC;
#define INTERFACE ID3DXRenderToEnvMap
DECLARE_INTERFACE_(ID3DXRenderToEnvMap, IUnknown) {
    KIT_D3DX_IUNKNOWN
    STDMETHOD(GetDevice)(THIS_ LPDIRECT3DDEVICE9 *device) PURE;
    STDMETHOD(GetDesc)(THIS_ D3DXRTE_DESC *desc) PURE;
    STDMETHOD(BeginCube)(THIS_ LPDIRECT3DCUBETEXTURE9 cube) PURE;
    STDMETHOD(BeginSphere)(THIS_ LPDIRECT3DTEXTURE9 texture) PURE;
    STDMETHOD(BeginHemisphere)(THIS_ LPDIRECT3DTEXTURE9 front, LPDIRECT3DTEXTURE9 back) PURE;
    STDMETHOD(BeginParabolic)(THIS_ LPDIRECT3DTEXTURE9 front, LPDIRECT3DTEXTURE9 back) PURE;
    STDMETHOD(Face)(THIS_ D3DCUBEMAP_FACES face, DWORD mip_filter) PURE;
    STDMETHOD(End)(THIS_ DWORD mip_filter) PURE;
    STDMETHOD(OnLostDevice)(THIS) PURE;
    STDMETHOD(OnResetDevice)(THIS) PURE;
};
#undef INTERFACE
typedef ID3DXRenderToEnvMap *LPD3DXRENDERTOENVMAP;

#ifdef __cplusplus
extern "C" {
#endif
extern const GUID IID_ID3DXSprite, IID_ID3DXFont, IID_ID3DXLine, IID_ID3DXRenderToSurface, IID_ID3DXRenderToEnvMap;
HRESULT WINAPI D3DXCreateSprite(LPDIRECT3DDEVICE9 device, LPD3DXSPRITE *sprite);
HRESULT WINAPI D3DXCreateLine(LPDIRECT3DDEVICE9 device, LPD3DXLINE *line);
HRESULT WINAPI D3DXCreateRenderToSurface(LPDIRECT3DDEVICE9 device, UINT width, UINT height, D3DFORMAT format, BOOL depth_stencil, D3DFORMAT depth_format,
                                         LPD3DXRENDERTOSURFACE *out);
HRESULT WINAPI D3DXCreateRenderToEnvMap(LPDIRECT3DDEVICE9 device, UINT size, UINT levels, D3DFORMAT format, BOOL depth_stencil, D3DFORMAT depth_format,
                                        LPD3DXRENDERTOENVMAP *out);
HRESULT WINAPI D3DXCreateFontA(LPDIRECT3DDEVICE9 device, INT height, UINT width, UINT weight, UINT mip_levels, BOOL italic, DWORD char_set, DWORD output_precision,
                               DWORD quality, DWORD pitch_and_family, LPCSTR face, LPD3DXFONT *font);
HRESULT WINAPI D3DXCreateFontW(LPDIRECT3DDEVICE9 device, INT height, UINT width, UINT weight, UINT mip_levels, BOOL italic, DWORD char_set, DWORD output_precision,
                               DWORD quality, DWORD pitch_and_family, LPCWSTR face, LPD3DXFONT *font);
HRESULT WINAPI D3DXCreateFontIndirectA(LPDIRECT3DDEVICE9 device, const D3DXFONT_DESCA *desc, LPD3DXFONT *font);
HRESULT WINAPI D3DXCreateFontIndirectW(LPDIRECT3DDEVICE9 device, const D3DXFONT_DESCW *desc, LPD3DXFONT *font);
#ifdef __cplusplus
}
#endif

#ifdef UNICODE
#define D3DXCreateFont D3DXCreateFontW
#define D3DXCreateFontIndirect D3DXCreateFontIndirectW
#else
#define D3DXCreateFont D3DXCreateFontA
#define D3DXCreateFontIndirect D3DXCreateFontIndirectA
#endif

#endif
