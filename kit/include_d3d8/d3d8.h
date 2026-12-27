/* Direct3D 8. Written for the kit from Microsoft's public DirectX 8.1 reference. The interfaces are declared with
 * unknwn.h's macros, so one declaration serves C, C++ and DXVK, in the documented (vtable) order. */
#ifndef KIT_D3D8_H
#define KIT_D3D8_H

#include <windows.h>
#include <unknwn.h>

#include "d3d8types.h"
#include "d3d8caps.h"

#define D3D_SDK_VERSION 220 /* DirectX 8.1; 8.0 was 120, and Direct3DCreate8 takes both */
#define DIRECT3D8_VERSION 0x0800

#define D3DCREATE_FPU_PRESERVE 0x00000002L
#define D3DCREATE_MULTITHREADED 0x00000004L
#define D3DCREATE_PUREDEVICE 0x00000010L
#define D3DCREATE_SOFTWARE_VERTEXPROCESSING 0x00000020L
#define D3DCREATE_HARDWARE_VERTEXPROCESSING 0x00000040L
#define D3DCREATE_MIXED_VERTEXPROCESSING 0x00000080L
#define D3DCREATE_DISABLE_DRIVER_MANAGEMENT 0x00000100L

#define D3DADAPTER_DEFAULT 0
#define D3DENUM_NO_WHQL_LEVEL 0x00000002L
#define D3DSGR_NO_CALIBRATION 0x00000000L
#define D3DSGR_CALIBRATE 0x00000001L
#define D3DCURSOR_IMMEDIATE_UPDATE 0x00000001L
#define D3DSPD_IUNKNOWN 0x00000001L
#define D3DPV_DONOTCOPYDATA (1 << 0)
#define D3DCURRENT_DISPLAY_MODE 0x00EFFFFFL

/* Results */

#define _FACD3D 0x876
#define MAKE_D3DHRESULT(code) MAKE_HRESULT(1, _FACD3D, code)
#define MAKE_D3DSTATUS(code) MAKE_HRESULT(0, _FACD3D, code)
#define D3D_OK S_OK
#define D3DERR_WRONGTEXTUREFORMAT MAKE_D3DHRESULT(2072)
#define D3DERR_UNSUPPORTEDCOLOROPERATION MAKE_D3DHRESULT(2073)
#define D3DERR_UNSUPPORTEDCOLORARG MAKE_D3DHRESULT(2074)
#define D3DERR_UNSUPPORTEDALPHAOPERATION MAKE_D3DHRESULT(2075)
#define D3DERR_UNSUPPORTEDALPHAARG MAKE_D3DHRESULT(2076)
#define D3DERR_TOOMANYOPERATIONS MAKE_D3DHRESULT(2077)
#define D3DERR_CONFLICTINGTEXTUREFILTER MAKE_D3DHRESULT(2078)
#define D3DERR_UNSUPPORTEDFACTORVALUE MAKE_D3DHRESULT(2079)
#define D3DERR_CONFLICTINGRENDERSTATE MAKE_D3DHRESULT(2081)
#define D3DERR_UNSUPPORTEDTEXTUREFILTER MAKE_D3DHRESULT(2082)
#define D3DERR_CONFLICTINGTEXTUREPALETTE MAKE_D3DHRESULT(2086)
#define D3DERR_DRIVERINTERNALERROR MAKE_D3DHRESULT(2087)
#define D3DERR_NOTFOUND MAKE_D3DHRESULT(2150)
#define D3DERR_MOREDATA MAKE_D3DHRESULT(2151)
#define D3DERR_DEVICELOST MAKE_D3DHRESULT(2152)
#define D3DERR_DEVICENOTRESET MAKE_D3DHRESULT(2153)
#define D3DERR_NOTAVAILABLE MAKE_D3DHRESULT(2154)
#define D3DERR_OUTOFVIDEOMEMORY MAKE_D3DHRESULT(380)
#define D3DERR_INVALIDDEVICE MAKE_D3DHRESULT(2155)
#define D3DERR_INVALIDCALL MAKE_D3DHRESULT(2156)
#define D3DERR_DRIVERINVALIDCALL MAKE_D3DHRESULT(2157)
#define D3DERR_WASSTILLDRAWING MAKE_D3DHRESULT(540)

/* Interfaces */

typedef struct IDirect3D8 IDirect3D8, *LPDIRECT3D8, *PDIRECT3D8;
typedef struct IDirect3DDevice8 IDirect3DDevice8, *LPDIRECT3DDEVICE8, *PDIRECT3DDEVICE8;
typedef struct IDirect3DSwapChain8 IDirect3DSwapChain8, *LPDIRECT3DSWAPCHAIN8, *PDIRECT3DSWAPCHAIN8;
typedef struct IDirect3DResource8 IDirect3DResource8, *LPDIRECT3DRESOURCE8, *PDIRECT3DRESOURCE8;
typedef struct IDirect3DBaseTexture8 IDirect3DBaseTexture8, *LPDIRECT3DBASETEXTURE8, *PDIRECT3DBASETEXTURE8;
typedef struct IDirect3DTexture8 IDirect3DTexture8, *LPDIRECT3DTEXTURE8, *PDIRECT3DTEXTURE8;
typedef struct IDirect3DVolumeTexture8 IDirect3DVolumeTexture8, *LPDIRECT3DVOLUMETEXTURE8, *PDIRECT3DVOLUMETEXTURE8;
typedef struct IDirect3DCubeTexture8 IDirect3DCubeTexture8, *LPDIRECT3DCUBETEXTURE8, *PDIRECT3DCUBETEXTURE8;
typedef struct IDirect3DVertexBuffer8 IDirect3DVertexBuffer8, *LPDIRECT3DVERTEXBUFFER8, *PDIRECT3DVERTEXBUFFER8;
typedef struct IDirect3DIndexBuffer8 IDirect3DIndexBuffer8, *LPDIRECT3DINDEXBUFFER8, *PDIRECT3DINDEXBUFFER8;
typedef struct IDirect3DSurface8 IDirect3DSurface8, *LPDIRECT3DSURFACE8, *PDIRECT3DSURFACE8;
typedef struct IDirect3DVolume8 IDirect3DVolume8, *LPDIRECT3DVOLUME8, *PDIRECT3DVOLUME8;

#undef INTERFACE
#define INTERFACE IDirect3D8
DECLARE_INTERFACE_(IDirect3D8, IUnknown) {
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(RegisterSoftwareDevice)(THIS_ void *initialize) PURE;
    STDMETHOD_(UINT, GetAdapterCount)(THIS) PURE;
    STDMETHOD(GetAdapterIdentifier)(THIS_ UINT adapter, DWORD flags, D3DADAPTER_IDENTIFIER8 *identifier) PURE;
    STDMETHOD_(UINT, GetAdapterModeCount)(THIS_ UINT adapter) PURE;
    STDMETHOD(EnumAdapterModes)(THIS_ UINT adapter, UINT index, D3DDISPLAYMODE *mode) PURE;
    STDMETHOD(GetAdapterDisplayMode)(THIS_ UINT adapter, D3DDISPLAYMODE *mode) PURE;
    STDMETHOD(CheckDeviceType)(THIS_ UINT adapter, D3DDEVTYPE type, D3DFORMAT display, D3DFORMAT back_buffer, BOOL
        windowed) PURE;
    STDMETHOD(CheckDeviceFormat)(THIS_ UINT adapter, D3DDEVTYPE type, D3DFORMAT display, DWORD usage,
        D3DRESOURCETYPE resource, D3DFORMAT check) PURE;
    STDMETHOD(CheckDeviceMultiSampleType)(THIS_ UINT adapter, D3DDEVTYPE type, D3DFORMAT surface, BOOL windowed,
        D3DMULTISAMPLE_TYPE samples) PURE;
    STDMETHOD(CheckDepthStencilMatch)(THIS_ UINT adapter, D3DDEVTYPE type, D3DFORMAT display, D3DFORMAT target,
        D3DFORMAT depth) PURE;
    STDMETHOD(GetDeviceCaps)(THIS_ UINT adapter, D3DDEVTYPE type, D3DCAPS8 *caps) PURE;
    STDMETHOD_(HMONITOR, GetAdapterMonitor)(THIS_ UINT adapter) PURE;
    STDMETHOD(CreateDevice)(THIS_ UINT adapter, D3DDEVTYPE type, HWND focus, DWORD behavior, D3DPRESENT_PARAMETERS
        *parameters, IDirect3DDevice8 **device) PURE;
};

#undef INTERFACE
#define INTERFACE IDirect3DDevice8
DECLARE_INTERFACE_(IDirect3DDevice8, IUnknown) {
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(TestCooperativeLevel)(THIS) PURE;
    STDMETHOD_(UINT, GetAvailableTextureMem)(THIS) PURE;
    STDMETHOD(ResourceManagerDiscardBytes)(THIS_ DWORD bytes) PURE;
    STDMETHOD(GetDirect3D)(THIS_ IDirect3D8 **d3d) PURE;
    STDMETHOD(GetDeviceCaps)(THIS_ D3DCAPS8 *caps) PURE;
    STDMETHOD(GetDisplayMode)(THIS_ D3DDISPLAYMODE *mode) PURE;
    STDMETHOD(GetCreationParameters)(THIS_ D3DDEVICE_CREATION_PARAMETERS *parameters) PURE;
    STDMETHOD(SetCursorProperties)(THIS_ UINT hot_x, UINT hot_y, IDirect3DSurface8 *picture) PURE;
    STDMETHOD_(void, SetCursorPosition)(THIS_ UINT x, UINT y, DWORD flags) PURE;
    STDMETHOD_(BOOL, ShowCursor)(THIS_ BOOL show) PURE;
    STDMETHOD(CreateAdditionalSwapChain)(THIS_ D3DPRESENT_PARAMETERS *parameters, IDirect3DSwapChain8 **chain) PURE;
    STDMETHOD(Reset)(THIS_ D3DPRESENT_PARAMETERS *parameters) PURE;
    STDMETHOD(Present)(THIS_ const RECT *source, const RECT *target, HWND window, const RGNDATA *dirty) PURE;
    STDMETHOD(GetBackBuffer)(THIS_ UINT index, D3DBACKBUFFER_TYPE type, IDirect3DSurface8 **surface) PURE;
    STDMETHOD(GetRasterStatus)(THIS_ D3DRASTER_STATUS *status) PURE;
    STDMETHOD_(void, SetGammaRamp)(THIS_ DWORD flags, const D3DGAMMARAMP *ramp) PURE;
    STDMETHOD_(void, GetGammaRamp)(THIS_ D3DGAMMARAMP *ramp) PURE;
    STDMETHOD(CreateTexture)(THIS_ UINT width, UINT height, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL
        pool, IDirect3DTexture8 **texture) PURE;
    STDMETHOD(CreateVolumeTexture)(THIS_ UINT width, UINT height, UINT depth, UINT levels, DWORD usage, D3DFORMAT
        format, D3DPOOL pool, IDirect3DVolumeTexture8 **texture) PURE;
    STDMETHOD(CreateCubeTexture)(THIS_ UINT edge, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool,
        IDirect3DCubeTexture8 **texture) PURE;
    STDMETHOD(CreateVertexBuffer)(THIS_ UINT size, DWORD usage, DWORD fvf, D3DPOOL pool, IDirect3DVertexBuffer8
        **buffer) PURE;
    STDMETHOD(CreateIndexBuffer)(THIS_ UINT size, DWORD usage, D3DFORMAT format, D3DPOOL pool,
        IDirect3DIndexBuffer8 **buffer) PURE;
    STDMETHOD(CreateRenderTarget)(THIS_ UINT width, UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE samples,
        BOOL lockable, IDirect3DSurface8 **surface) PURE;
    STDMETHOD(CreateDepthStencilSurface)(THIS_ UINT width, UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE
        samples, IDirect3DSurface8 **surface) PURE;
    STDMETHOD(CreateImageSurface)(THIS_ UINT width, UINT height, D3DFORMAT format, IDirect3DSurface8 **surface) PURE;
    STDMETHOD(CopyRects)(THIS_ IDirect3DSurface8 *source, const RECT *rects, UINT count, IDirect3DSurface8
        *target, const POINT *points) PURE;
    STDMETHOD(UpdateTexture)(THIS_ IDirect3DBaseTexture8 *source, IDirect3DBaseTexture8 *target) PURE;
    STDMETHOD(GetFrontBuffer)(THIS_ IDirect3DSurface8 *target) PURE;
    STDMETHOD(SetRenderTarget)(THIS_ IDirect3DSurface8 *target, IDirect3DSurface8 *depth) PURE;
    STDMETHOD(GetRenderTarget)(THIS_ IDirect3DSurface8 **target) PURE;
    STDMETHOD(GetDepthStencilSurface)(THIS_ IDirect3DSurface8 **depth) PURE;
    STDMETHOD(BeginScene)(THIS) PURE;
    STDMETHOD(EndScene)(THIS) PURE;
    STDMETHOD(Clear)(THIS_ DWORD count, const D3DRECT *rects, DWORD flags, D3DCOLOR color, float z, DWORD stencil)
        PURE;
    STDMETHOD(SetTransform)(THIS_ D3DTRANSFORMSTATETYPE state, const D3DMATRIX *matrix) PURE;
    STDMETHOD(GetTransform)(THIS_ D3DTRANSFORMSTATETYPE state, D3DMATRIX *matrix) PURE;
    STDMETHOD(MultiplyTransform)(THIS_ D3DTRANSFORMSTATETYPE state, const D3DMATRIX *matrix) PURE;
    STDMETHOD(SetViewport)(THIS_ const D3DVIEWPORT8 *viewport) PURE;
    STDMETHOD(GetViewport)(THIS_ D3DVIEWPORT8 *viewport) PURE;
    STDMETHOD(SetMaterial)(THIS_ const D3DMATERIAL8 *material) PURE;
    STDMETHOD(GetMaterial)(THIS_ D3DMATERIAL8 *material) PURE;
    STDMETHOD(SetLight)(THIS_ DWORD index, const D3DLIGHT8 *light) PURE;
    STDMETHOD(GetLight)(THIS_ DWORD index, D3DLIGHT8 *light) PURE;
    STDMETHOD(LightEnable)(THIS_ DWORD index, BOOL enable) PURE;
    STDMETHOD(GetLightEnable)(THIS_ DWORD index, BOOL *enable) PURE;
    STDMETHOD(SetClipPlane)(THIS_ DWORD index, const float *plane) PURE;
    STDMETHOD(GetClipPlane)(THIS_ DWORD index, float *plane) PURE;
    STDMETHOD(SetRenderState)(THIS_ D3DRENDERSTATETYPE state, DWORD value) PURE;
    STDMETHOD(GetRenderState)(THIS_ D3DRENDERSTATETYPE state, DWORD *value) PURE;
    STDMETHOD(BeginStateBlock)(THIS) PURE;
    STDMETHOD(EndStateBlock)(THIS_ DWORD *token) PURE;
    STDMETHOD(ApplyStateBlock)(THIS_ DWORD token) PURE;
    STDMETHOD(CaptureStateBlock)(THIS_ DWORD token) PURE;
    STDMETHOD(DeleteStateBlock)(THIS_ DWORD token) PURE;
    STDMETHOD(CreateStateBlock)(THIS_ D3DSTATEBLOCKTYPE type, DWORD *token) PURE;
    STDMETHOD(SetClipStatus)(THIS_ const D3DCLIPSTATUS8 *status) PURE;
    STDMETHOD(GetClipStatus)(THIS_ D3DCLIPSTATUS8 *status) PURE;
    STDMETHOD(GetTexture)(THIS_ DWORD stage, IDirect3DBaseTexture8 **texture) PURE;
    STDMETHOD(SetTexture)(THIS_ DWORD stage, IDirect3DBaseTexture8 *texture) PURE;
    STDMETHOD(GetTextureStageState)(THIS_ DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD *value) PURE;
    STDMETHOD(SetTextureStageState)(THIS_ DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD value) PURE;
    STDMETHOD(ValidateDevice)(THIS_ DWORD *passes) PURE;
    STDMETHOD(GetInfo)(THIS_ DWORD id, void *info, DWORD size) PURE;
    STDMETHOD(SetPaletteEntries)(THIS_ UINT palette, const PALETTEENTRY *entries) PURE;
    STDMETHOD(GetPaletteEntries)(THIS_ UINT palette, PALETTEENTRY *entries) PURE;
    STDMETHOD(SetCurrentTexturePalette)(THIS_ UINT palette) PURE;
    STDMETHOD(GetCurrentTexturePalette)(THIS_ UINT *palette) PURE;
    STDMETHOD(DrawPrimitive)(THIS_ D3DPRIMITIVETYPE type, UINT start, UINT count) PURE;
    STDMETHOD(DrawIndexedPrimitive)(THIS_ D3DPRIMITIVETYPE type, UINT min_index, UINT vertices, UINT start, UINT
        count) PURE;
    STDMETHOD(DrawPrimitiveUP)(THIS_ D3DPRIMITIVETYPE type, UINT count, const void *data, UINT stride) PURE;
    STDMETHOD(DrawIndexedPrimitiveUP)(THIS_ D3DPRIMITIVETYPE type, UINT min_index, UINT vertices, UINT count,
        const void *indices, D3DFORMAT format, const void *data, UINT stride) PURE;
    STDMETHOD(ProcessVertices)(THIS_ UINT source, UINT target, UINT count, IDirect3DVertexBuffer8 *buffer, DWORD
        flags) PURE;
    STDMETHOD(CreateVertexShader)(THIS_ const DWORD *declaration, const DWORD *function, DWORD *shader, DWORD
        usage) PURE;
    STDMETHOD(SetVertexShader)(THIS_ DWORD shader) PURE;
    STDMETHOD(GetVertexShader)(THIS_ DWORD *shader) PURE;
    STDMETHOD(DeleteVertexShader)(THIS_ DWORD shader) PURE;
    STDMETHOD(SetVertexShaderConstant)(THIS_ DWORD first, const void *data, DWORD count) PURE;
    STDMETHOD(GetVertexShaderConstant)(THIS_ DWORD first, void *data, DWORD count) PURE;
    STDMETHOD(GetVertexShaderDeclaration)(THIS_ DWORD shader, void *data, DWORD *size) PURE;
    STDMETHOD(GetVertexShaderFunction)(THIS_ DWORD shader, void *data, DWORD *size) PURE;
    STDMETHOD(SetStreamSource)(THIS_ UINT stream, IDirect3DVertexBuffer8 *buffer, UINT stride) PURE;
    STDMETHOD(GetStreamSource)(THIS_ UINT stream, IDirect3DVertexBuffer8 **buffer, UINT *stride) PURE;
    STDMETHOD(SetIndices)(THIS_ IDirect3DIndexBuffer8 *buffer, UINT base_vertex) PURE;
    STDMETHOD(GetIndices)(THIS_ IDirect3DIndexBuffer8 **buffer, UINT *base_vertex) PURE;
    STDMETHOD(CreatePixelShader)(THIS_ const DWORD *function, DWORD *shader) PURE;
    STDMETHOD(SetPixelShader)(THIS_ DWORD shader) PURE;
    STDMETHOD(GetPixelShader)(THIS_ DWORD *shader) PURE;
    STDMETHOD(DeletePixelShader)(THIS_ DWORD shader) PURE;
    STDMETHOD(SetPixelShaderConstant)(THIS_ DWORD first, const void *data, DWORD count) PURE;
    STDMETHOD(GetPixelShaderConstant)(THIS_ DWORD first, void *data, DWORD count) PURE;
    STDMETHOD(GetPixelShaderFunction)(THIS_ DWORD shader, void *data, DWORD *size) PURE;
    STDMETHOD(DrawRectPatch)(THIS_ UINT handle, const float *segments, const D3DRECTPATCH_INFO *info) PURE;
    STDMETHOD(DrawTriPatch)(THIS_ UINT handle, const float *segments, const D3DTRIPATCH_INFO *info) PURE;
    STDMETHOD(DeletePatch)(THIS_ UINT handle) PURE;
};

#undef INTERFACE
#define INTERFACE IDirect3DSwapChain8
DECLARE_INTERFACE_(IDirect3DSwapChain8, IUnknown) {
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(Present)(THIS_ const RECT *source, const RECT *target, HWND window, const RGNDATA *dirty) PURE;
    STDMETHOD(GetBackBuffer)(THIS_ UINT index, D3DBACKBUFFER_TYPE type, IDirect3DSurface8 **surface) PURE;
};

#undef INTERFACE
#define INTERFACE IDirect3DResource8
DECLARE_INTERFACE_(IDirect3DResource8, IUnknown) {
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetDevice)(THIS_ IDirect3DDevice8 **device) PURE;
    STDMETHOD(SetPrivateData)(THIS_ REFGUID guid, const void *data, DWORD size, DWORD flags) PURE;
    STDMETHOD(GetPrivateData)(THIS_ REFGUID guid, void *data, DWORD *size) PURE;
    STDMETHOD(FreePrivateData)(THIS_ REFGUID guid) PURE;
    STDMETHOD_(DWORD, SetPriority)(THIS_ DWORD priority) PURE;
    STDMETHOD_(DWORD, GetPriority)(THIS) PURE;
    STDMETHOD_(void, PreLoad)(THIS) PURE;
    STDMETHOD_(D3DRESOURCETYPE, GetType)(THIS) PURE;
};

#undef INTERFACE
#define INTERFACE IDirect3DBaseTexture8
DECLARE_INTERFACE_(IDirect3DBaseTexture8, IDirect3DResource8) {
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetDevice)(THIS_ IDirect3DDevice8 **device) PURE;
    STDMETHOD(SetPrivateData)(THIS_ REFGUID guid, const void *data, DWORD size, DWORD flags) PURE;
    STDMETHOD(GetPrivateData)(THIS_ REFGUID guid, void *data, DWORD *size) PURE;
    STDMETHOD(FreePrivateData)(THIS_ REFGUID guid) PURE;
    STDMETHOD_(DWORD, SetPriority)(THIS_ DWORD priority) PURE;
    STDMETHOD_(DWORD, GetPriority)(THIS) PURE;
    STDMETHOD_(void, PreLoad)(THIS) PURE;
    STDMETHOD_(D3DRESOURCETYPE, GetType)(THIS) PURE;
    STDMETHOD_(DWORD, SetLOD)(THIS_ DWORD level) PURE;
    STDMETHOD_(DWORD, GetLOD)(THIS) PURE;
    STDMETHOD_(DWORD, GetLevelCount)(THIS) PURE;
};

#undef INTERFACE
#define INTERFACE IDirect3DTexture8
DECLARE_INTERFACE_(IDirect3DTexture8, IDirect3DBaseTexture8) {
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetDevice)(THIS_ IDirect3DDevice8 **device) PURE;
    STDMETHOD(SetPrivateData)(THIS_ REFGUID guid, const void *data, DWORD size, DWORD flags) PURE;
    STDMETHOD(GetPrivateData)(THIS_ REFGUID guid, void *data, DWORD *size) PURE;
    STDMETHOD(FreePrivateData)(THIS_ REFGUID guid) PURE;
    STDMETHOD_(DWORD, SetPriority)(THIS_ DWORD priority) PURE;
    STDMETHOD_(DWORD, GetPriority)(THIS) PURE;
    STDMETHOD_(void, PreLoad)(THIS) PURE;
    STDMETHOD_(D3DRESOURCETYPE, GetType)(THIS) PURE;
    STDMETHOD_(DWORD, SetLOD)(THIS_ DWORD level) PURE;
    STDMETHOD_(DWORD, GetLOD)(THIS) PURE;
    STDMETHOD_(DWORD, GetLevelCount)(THIS) PURE;
    STDMETHOD(GetLevelDesc)(THIS_ UINT level, D3DSURFACE_DESC *desc) PURE;
    STDMETHOD(GetSurfaceLevel)(THIS_ UINT level, IDirect3DSurface8 **surface) PURE;
    STDMETHOD(LockRect)(THIS_ UINT level, D3DLOCKED_RECT *locked, const RECT *rect, DWORD flags) PURE;
    STDMETHOD(UnlockRect)(THIS_ UINT level) PURE;
    STDMETHOD(AddDirtyRect)(THIS_ const RECT *rect) PURE;
};

#undef INTERFACE
#define INTERFACE IDirect3DVolumeTexture8
DECLARE_INTERFACE_(IDirect3DVolumeTexture8, IDirect3DBaseTexture8) {
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetDevice)(THIS_ IDirect3DDevice8 **device) PURE;
    STDMETHOD(SetPrivateData)(THIS_ REFGUID guid, const void *data, DWORD size, DWORD flags) PURE;
    STDMETHOD(GetPrivateData)(THIS_ REFGUID guid, void *data, DWORD *size) PURE;
    STDMETHOD(FreePrivateData)(THIS_ REFGUID guid) PURE;
    STDMETHOD_(DWORD, SetPriority)(THIS_ DWORD priority) PURE;
    STDMETHOD_(DWORD, GetPriority)(THIS) PURE;
    STDMETHOD_(void, PreLoad)(THIS) PURE;
    STDMETHOD_(D3DRESOURCETYPE, GetType)(THIS) PURE;
    STDMETHOD_(DWORD, SetLOD)(THIS_ DWORD level) PURE;
    STDMETHOD_(DWORD, GetLOD)(THIS) PURE;
    STDMETHOD_(DWORD, GetLevelCount)(THIS) PURE;
    STDMETHOD(GetLevelDesc)(THIS_ UINT level, D3DVOLUME_DESC *desc) PURE;
    STDMETHOD(GetVolumeLevel)(THIS_ UINT level, IDirect3DVolume8 **volume) PURE;
    STDMETHOD(LockBox)(THIS_ UINT level, D3DLOCKED_BOX *locked, const D3DBOX *box, DWORD flags) PURE;
    STDMETHOD(UnlockBox)(THIS_ UINT level) PURE;
    STDMETHOD(AddDirtyBox)(THIS_ const D3DBOX *box) PURE;
};

#undef INTERFACE
#define INTERFACE IDirect3DCubeTexture8
DECLARE_INTERFACE_(IDirect3DCubeTexture8, IDirect3DBaseTexture8) {
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetDevice)(THIS_ IDirect3DDevice8 **device) PURE;
    STDMETHOD(SetPrivateData)(THIS_ REFGUID guid, const void *data, DWORD size, DWORD flags) PURE;
    STDMETHOD(GetPrivateData)(THIS_ REFGUID guid, void *data, DWORD *size) PURE;
    STDMETHOD(FreePrivateData)(THIS_ REFGUID guid) PURE;
    STDMETHOD_(DWORD, SetPriority)(THIS_ DWORD priority) PURE;
    STDMETHOD_(DWORD, GetPriority)(THIS) PURE;
    STDMETHOD_(void, PreLoad)(THIS) PURE;
    STDMETHOD_(D3DRESOURCETYPE, GetType)(THIS) PURE;
    STDMETHOD_(DWORD, SetLOD)(THIS_ DWORD level) PURE;
    STDMETHOD_(DWORD, GetLOD)(THIS) PURE;
    STDMETHOD_(DWORD, GetLevelCount)(THIS) PURE;
    STDMETHOD(GetLevelDesc)(THIS_ UINT level, D3DSURFACE_DESC *desc) PURE;
    STDMETHOD(GetCubeMapSurface)(THIS_ D3DCUBEMAP_FACES face, UINT level, IDirect3DSurface8 **surface) PURE;
    STDMETHOD(LockRect)(THIS_ D3DCUBEMAP_FACES face, UINT level, D3DLOCKED_RECT *locked, const RECT *rect, DWORD
        flags) PURE;
    STDMETHOD(UnlockRect)(THIS_ D3DCUBEMAP_FACES face, UINT level) PURE;
    STDMETHOD(AddDirtyRect)(THIS_ D3DCUBEMAP_FACES face, const RECT *rect) PURE;
};

#undef INTERFACE
#define INTERFACE IDirect3DVertexBuffer8
DECLARE_INTERFACE_(IDirect3DVertexBuffer8, IDirect3DResource8) {
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetDevice)(THIS_ IDirect3DDevice8 **device) PURE;
    STDMETHOD(SetPrivateData)(THIS_ REFGUID guid, const void *data, DWORD size, DWORD flags) PURE;
    STDMETHOD(GetPrivateData)(THIS_ REFGUID guid, void *data, DWORD *size) PURE;
    STDMETHOD(FreePrivateData)(THIS_ REFGUID guid) PURE;
    STDMETHOD_(DWORD, SetPriority)(THIS_ DWORD priority) PURE;
    STDMETHOD_(DWORD, GetPriority)(THIS) PURE;
    STDMETHOD_(void, PreLoad)(THIS) PURE;
    STDMETHOD_(D3DRESOURCETYPE, GetType)(THIS) PURE;
    STDMETHOD(Lock)(THIS_ UINT offset, UINT size, BYTE **data, DWORD flags) PURE;
    STDMETHOD(Unlock)(THIS) PURE;
    STDMETHOD(GetDesc)(THIS_ D3DVERTEXBUFFER_DESC *desc) PURE;
};

#undef INTERFACE
#define INTERFACE IDirect3DIndexBuffer8
DECLARE_INTERFACE_(IDirect3DIndexBuffer8, IDirect3DResource8) {
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetDevice)(THIS_ IDirect3DDevice8 **device) PURE;
    STDMETHOD(SetPrivateData)(THIS_ REFGUID guid, const void *data, DWORD size, DWORD flags) PURE;
    STDMETHOD(GetPrivateData)(THIS_ REFGUID guid, void *data, DWORD *size) PURE;
    STDMETHOD(FreePrivateData)(THIS_ REFGUID guid) PURE;
    STDMETHOD_(DWORD, SetPriority)(THIS_ DWORD priority) PURE;
    STDMETHOD_(DWORD, GetPriority)(THIS) PURE;
    STDMETHOD_(void, PreLoad)(THIS) PURE;
    STDMETHOD_(D3DRESOURCETYPE, GetType)(THIS) PURE;
    STDMETHOD(Lock)(THIS_ UINT offset, UINT size, BYTE **data, DWORD flags) PURE;
    STDMETHOD(Unlock)(THIS) PURE;
    STDMETHOD(GetDesc)(THIS_ D3DINDEXBUFFER_DESC *desc) PURE;
};

#undef INTERFACE
#define INTERFACE IDirect3DSurface8
DECLARE_INTERFACE_(IDirect3DSurface8, IUnknown) {
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetDevice)(THIS_ IDirect3DDevice8 **device) PURE;
    STDMETHOD(SetPrivateData)(THIS_ REFGUID guid, const void *data, DWORD size, DWORD flags) PURE;
    STDMETHOD(GetPrivateData)(THIS_ REFGUID guid, void *data, DWORD *size) PURE;
    STDMETHOD(FreePrivateData)(THIS_ REFGUID guid) PURE;
    STDMETHOD(GetContainer)(THIS_ REFIID riid, void **container) PURE;
    STDMETHOD(GetDesc)(THIS_ D3DSURFACE_DESC *desc) PURE;
    STDMETHOD(LockRect)(THIS_ D3DLOCKED_RECT *locked, const RECT *rect, DWORD flags) PURE;
    STDMETHOD(UnlockRect)(THIS) PURE;
};

#undef INTERFACE
#define INTERFACE IDirect3DVolume8
DECLARE_INTERFACE_(IDirect3DVolume8, IUnknown) {
    STDMETHOD(QueryInterface)(THIS_ REFIID riid, void **object) PURE;
    STDMETHOD_(ULONG, AddRef)(THIS) PURE;
    STDMETHOD_(ULONG, Release)(THIS) PURE;
    STDMETHOD(GetDevice)(THIS_ IDirect3DDevice8 **device) PURE;
    STDMETHOD(SetPrivateData)(THIS_ REFGUID guid, const void *data, DWORD size, DWORD flags) PURE;
    STDMETHOD(GetPrivateData)(THIS_ REFGUID guid, void *data, DWORD *size) PURE;
    STDMETHOD(FreePrivateData)(THIS_ REFGUID guid) PURE;
    STDMETHOD(GetContainer)(THIS_ REFIID riid, void **container) PURE;
    STDMETHOD(GetDesc)(THIS_ D3DVOLUME_DESC *desc) PURE;
    STDMETHOD(LockBox)(THIS_ D3DLOCKED_BOX *locked, const D3DBOX *box, DWORD flags) PURE;
    STDMETHOD(UnlockBox)(THIS) PURE;
};

#undef INTERFACE

#ifndef __cplusplus
#include "d3d8_cmacros.h"
#endif

/* DXVK gives the interfaces their identifiers itself, for __uuidof. */
#ifdef __cplusplus
extern "C" {
#endif

#ifndef __CRT_UUID_DECL
extern const GUID IID_IDirect3D8;
extern const GUID IID_IDirect3DDevice8;
extern const GUID IID_IDirect3DSwapChain8;
extern const GUID IID_IDirect3DResource8;
extern const GUID IID_IDirect3DBaseTexture8;
extern const GUID IID_IDirect3DTexture8;
extern const GUID IID_IDirect3DVolumeTexture8;
extern const GUID IID_IDirect3DCubeTexture8;
extern const GUID IID_IDirect3DVertexBuffer8;
extern const GUID IID_IDirect3DIndexBuffer8;
extern const GUID IID_IDirect3DSurface8;
extern const GUID IID_IDirect3DVolume8;
#endif

IDirect3D8 *WINAPI Direct3DCreate8(UINT sdk_version);

/* d3d8.dll exports these without documenting them: S_OK when the shader's version is one that Direct3D 8, and the
 * device when caps are given, can run. The message is the caller's to give to HeapFree. */
HRESULT WINAPI ValidatePixelShader(const DWORD *shader, const D3DCAPS8 *caps, BOOL want_message, char **message);
HRESULT WINAPI ValidateVertexShader(const DWORD *shader, const DWORD *declaration, const D3DCAPS8 *caps, BOOL want_message,
    char **message);
void WINAPI DebugSetMute(void);

#ifdef __cplusplus
}
#endif

#endif
