/* The Direct3D 9 interfaces for C: methods in the documented (vtable) order. Written for the kit from Microsoft's
 * public Direct3D 9 reference. Included by d3d9.h. */
#ifndef KIT_D3D9_C_H
#define KIT_D3D9_C_H

typedef struct IDirect3D9 IDirect3D9;
typedef struct IDirect3D9Ex IDirect3D9Ex;
typedef struct IDirect3DDevice9 IDirect3DDevice9;
typedef struct IDirect3DDevice9Ex IDirect3DDevice9Ex;
typedef struct IDirect3DStateBlock9 IDirect3DStateBlock9;
typedef struct IDirect3DSwapChain9 IDirect3DSwapChain9;
typedef struct IDirect3DSwapChain9Ex IDirect3DSwapChain9Ex;
typedef struct IDirect3DResource9 IDirect3DResource9;
typedef struct IDirect3DVertexDeclaration9 IDirect3DVertexDeclaration9;
typedef struct IDirect3DVertexShader9 IDirect3DVertexShader9;
typedef struct IDirect3DPixelShader9 IDirect3DPixelShader9;
typedef struct IDirect3DBaseTexture9 IDirect3DBaseTexture9;
typedef struct IDirect3DTexture9 IDirect3DTexture9;
typedef struct IDirect3DVolumeTexture9 IDirect3DVolumeTexture9;
typedef struct IDirect3DCubeTexture9 IDirect3DCubeTexture9;
typedef struct IDirect3DVertexBuffer9 IDirect3DVertexBuffer9;
typedef struct IDirect3DIndexBuffer9 IDirect3DIndexBuffer9;
typedef struct IDirect3DSurface9 IDirect3DSurface9;
typedef struct IDirect3DVolume9 IDirect3DVolume9;
typedef struct IDirect3DQuery9 IDirect3DQuery9;

typedef struct IDirect3D9Vtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDirect3D9 *This, REFIID riid, void **object);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDirect3D9 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDirect3D9 *This);
    HRESULT (STDMETHODCALLTYPE *RegisterSoftwareDevice)(IDirect3D9 *This, void *initialize);
    UINT (STDMETHODCALLTYPE *GetAdapterCount)(IDirect3D9 *This);
    HRESULT (STDMETHODCALLTYPE *GetAdapterIdentifier)(IDirect3D9 *This, UINT adapter, DWORD flags,
        D3DADAPTER_IDENTIFIER9 *identifier);
    UINT (STDMETHODCALLTYPE *GetAdapterModeCount)(IDirect3D9 *This, UINT adapter, D3DFORMAT format);
    HRESULT (STDMETHODCALLTYPE *EnumAdapterModes)(IDirect3D9 *This, UINT adapter, D3DFORMAT format, UINT index,
        D3DDISPLAYMODE *mode);
    HRESULT (STDMETHODCALLTYPE *GetAdapterDisplayMode)(IDirect3D9 *This, UINT adapter, D3DDISPLAYMODE *mode);
    HRESULT (STDMETHODCALLTYPE *CheckDeviceType)(IDirect3D9 *This, UINT adapter, D3DDEVTYPE type, D3DFORMAT display,
        D3DFORMAT back_buffer, BOOL windowed);
    HRESULT (STDMETHODCALLTYPE *CheckDeviceFormat)(IDirect3D9 *This, UINT adapter, D3DDEVTYPE type, D3DFORMAT display,
        DWORD usage, D3DRESOURCETYPE resource, D3DFORMAT check);
    HRESULT (STDMETHODCALLTYPE *CheckDeviceMultiSampleType)(IDirect3D9 *This, UINT adapter, D3DDEVTYPE type, D3DFORMAT
        surface, BOOL windowed, D3DMULTISAMPLE_TYPE samples, DWORD *quality_levels);
    HRESULT (STDMETHODCALLTYPE *CheckDepthStencilMatch)(IDirect3D9 *This, UINT adapter, D3DDEVTYPE type, D3DFORMAT
        display, D3DFORMAT target, D3DFORMAT depth);
    HRESULT (STDMETHODCALLTYPE *CheckDeviceFormatConversion)(IDirect3D9 *This, UINT adapter, D3DDEVTYPE type,
        D3DFORMAT source, D3DFORMAT target);
    HRESULT (STDMETHODCALLTYPE *GetDeviceCaps)(IDirect3D9 *This, UINT adapter, D3DDEVTYPE type, D3DCAPS9 *caps);
    HMONITOR (STDMETHODCALLTYPE *GetAdapterMonitor)(IDirect3D9 *This, UINT adapter);
    HRESULT (STDMETHODCALLTYPE *CreateDevice)(IDirect3D9 *This, UINT adapter, D3DDEVTYPE type, HWND focus, DWORD
        behavior, D3DPRESENT_PARAMETERS *parameters, IDirect3DDevice9 **device);
} IDirect3D9Vtbl;
struct IDirect3D9 {
    const IDirect3D9Vtbl *lpVtbl;
};

typedef struct IDirect3D9ExVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDirect3D9Ex *This, REFIID riid, void **object);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDirect3D9Ex *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDirect3D9Ex *This);
    HRESULT (STDMETHODCALLTYPE *RegisterSoftwareDevice)(IDirect3D9Ex *This, void *initialize);
    UINT (STDMETHODCALLTYPE *GetAdapterCount)(IDirect3D9Ex *This);
    HRESULT (STDMETHODCALLTYPE *GetAdapterIdentifier)(IDirect3D9Ex *This, UINT adapter, DWORD flags,
        D3DADAPTER_IDENTIFIER9 *identifier);
    UINT (STDMETHODCALLTYPE *GetAdapterModeCount)(IDirect3D9Ex *This, UINT adapter, D3DFORMAT format);
    HRESULT (STDMETHODCALLTYPE *EnumAdapterModes)(IDirect3D9Ex *This, UINT adapter, D3DFORMAT format, UINT index,
        D3DDISPLAYMODE *mode);
    HRESULT (STDMETHODCALLTYPE *GetAdapterDisplayMode)(IDirect3D9Ex *This, UINT adapter, D3DDISPLAYMODE *mode);
    HRESULT (STDMETHODCALLTYPE *CheckDeviceType)(IDirect3D9Ex *This, UINT adapter, D3DDEVTYPE type, D3DFORMAT display,
        D3DFORMAT back_buffer, BOOL windowed);
    HRESULT (STDMETHODCALLTYPE *CheckDeviceFormat)(IDirect3D9Ex *This, UINT adapter, D3DDEVTYPE type, D3DFORMAT
        display, DWORD usage, D3DRESOURCETYPE resource, D3DFORMAT check);
    HRESULT (STDMETHODCALLTYPE *CheckDeviceMultiSampleType)(IDirect3D9Ex *This, UINT adapter, D3DDEVTYPE type,
        D3DFORMAT surface, BOOL windowed, D3DMULTISAMPLE_TYPE samples, DWORD *quality_levels);
    HRESULT (STDMETHODCALLTYPE *CheckDepthStencilMatch)(IDirect3D9Ex *This, UINT adapter, D3DDEVTYPE type, D3DFORMAT
        display, D3DFORMAT target, D3DFORMAT depth);
    HRESULT (STDMETHODCALLTYPE *CheckDeviceFormatConversion)(IDirect3D9Ex *This, UINT adapter, D3DDEVTYPE type,
        D3DFORMAT source, D3DFORMAT target);
    HRESULT (STDMETHODCALLTYPE *GetDeviceCaps)(IDirect3D9Ex *This, UINT adapter, D3DDEVTYPE type, D3DCAPS9 *caps);
    HMONITOR (STDMETHODCALLTYPE *GetAdapterMonitor)(IDirect3D9Ex *This, UINT adapter);
    HRESULT (STDMETHODCALLTYPE *CreateDevice)(IDirect3D9Ex *This, UINT adapter, D3DDEVTYPE type, HWND focus, DWORD
        behavior, D3DPRESENT_PARAMETERS *parameters, IDirect3DDevice9 **device);
    UINT (STDMETHODCALLTYPE *GetAdapterModeCountEx)(IDirect3D9Ex *This, UINT adapter, const D3DDISPLAYMODEFILTER
        *filter);
    HRESULT (STDMETHODCALLTYPE *EnumAdapterModesEx)(IDirect3D9Ex *This, UINT adapter, const D3DDISPLAYMODEFILTER
        *filter, UINT index, D3DDISPLAYMODEEX *mode);
    HRESULT (STDMETHODCALLTYPE *GetAdapterDisplayModeEx)(IDirect3D9Ex *This, UINT adapter, D3DDISPLAYMODEEX *mode,
        D3DDISPLAYROTATION *rotation);
    HRESULT (STDMETHODCALLTYPE *CreateDeviceEx)(IDirect3D9Ex *This, UINT adapter, D3DDEVTYPE type, HWND focus, DWORD
        behavior, D3DPRESENT_PARAMETERS *parameters, D3DDISPLAYMODEEX *mode, IDirect3DDevice9Ex **device);
    HRESULT (STDMETHODCALLTYPE *GetAdapterLUID)(IDirect3D9Ex *This, UINT adapter, LUID *luid);
} IDirect3D9ExVtbl;
struct IDirect3D9Ex {
    const IDirect3D9ExVtbl *lpVtbl;
};

typedef struct IDirect3DDevice9Vtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDirect3DDevice9 *This, REFIID riid, void **object);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDirect3DDevice9 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDirect3DDevice9 *This);
    HRESULT (STDMETHODCALLTYPE *TestCooperativeLevel)(IDirect3DDevice9 *This);
    UINT (STDMETHODCALLTYPE *GetAvailableTextureMem)(IDirect3DDevice9 *This);
    HRESULT (STDMETHODCALLTYPE *EvictManagedResources)(IDirect3DDevice9 *This);
    HRESULT (STDMETHODCALLTYPE *GetDirect3D)(IDirect3DDevice9 *This, IDirect3D9 **d3d);
    HRESULT (STDMETHODCALLTYPE *GetDeviceCaps)(IDirect3DDevice9 *This, D3DCAPS9 *caps);
    HRESULT (STDMETHODCALLTYPE *GetDisplayMode)(IDirect3DDevice9 *This, UINT swap_chain, D3DDISPLAYMODE *mode);
    HRESULT (STDMETHODCALLTYPE *GetCreationParameters)(IDirect3DDevice9 *This, D3DDEVICE_CREATION_PARAMETERS
        *parameters);
    HRESULT (STDMETHODCALLTYPE *SetCursorProperties)(IDirect3DDevice9 *This, UINT x, UINT y, IDirect3DSurface9
        *bitmap);
    void (STDMETHODCALLTYPE *SetCursorPosition)(IDirect3DDevice9 *This, int x, int y, DWORD flags);
    BOOL (STDMETHODCALLTYPE *ShowCursor)(IDirect3DDevice9 *This, BOOL show);
    HRESULT (STDMETHODCALLTYPE *CreateAdditionalSwapChain)(IDirect3DDevice9 *This, D3DPRESENT_PARAMETERS *parameters,
        IDirect3DSwapChain9 **swap_chain);
    HRESULT (STDMETHODCALLTYPE *GetSwapChain)(IDirect3DDevice9 *This, UINT index, IDirect3DSwapChain9 **swap_chain);
    UINT (STDMETHODCALLTYPE *GetNumberOfSwapChains)(IDirect3DDevice9 *This);
    HRESULT (STDMETHODCALLTYPE *Reset)(IDirect3DDevice9 *This, D3DPRESENT_PARAMETERS *parameters);
    HRESULT (STDMETHODCALLTYPE *Present)(IDirect3DDevice9 *This, const RECT *source, const RECT *target, HWND window,
        const RGNDATA *dirty);
    HRESULT (STDMETHODCALLTYPE *GetBackBuffer)(IDirect3DDevice9 *This, UINT swap_chain, UINT index, D3DBACKBUFFER_TYPE
        type, IDirect3DSurface9 **surface);
    HRESULT (STDMETHODCALLTYPE *GetRasterStatus)(IDirect3DDevice9 *This, UINT swap_chain, D3DRASTER_STATUS *status);
    HRESULT (STDMETHODCALLTYPE *SetDialogBoxMode)(IDirect3DDevice9 *This, BOOL enable);
    void (STDMETHODCALLTYPE *SetGammaRamp)(IDirect3DDevice9 *This, UINT swap_chain, DWORD flags, const D3DGAMMARAMP
        *ramp);
    void (STDMETHODCALLTYPE *GetGammaRamp)(IDirect3DDevice9 *This, UINT swap_chain, D3DGAMMARAMP *ramp);
    HRESULT (STDMETHODCALLTYPE *CreateTexture)(IDirect3DDevice9 *This, UINT width, UINT height, UINT levels, DWORD
        usage, D3DFORMAT format, D3DPOOL pool, IDirect3DTexture9 **texture, HANDLE *shared);
    HRESULT (STDMETHODCALLTYPE *CreateVolumeTexture)(IDirect3DDevice9 *This, UINT width, UINT height, UINT depth, UINT
        levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DVolumeTexture9 **texture, HANDLE *shared);
    HRESULT (STDMETHODCALLTYPE *CreateCubeTexture)(IDirect3DDevice9 *This, UINT edge, UINT levels, DWORD usage,
        D3DFORMAT format, D3DPOOL pool, IDirect3DCubeTexture9 **texture, HANDLE *shared);
    HRESULT (STDMETHODCALLTYPE *CreateVertexBuffer)(IDirect3DDevice9 *This, UINT length, DWORD usage, DWORD fvf,
        D3DPOOL pool, IDirect3DVertexBuffer9 **buffer, HANDLE *shared);
    HRESULT (STDMETHODCALLTYPE *CreateIndexBuffer)(IDirect3DDevice9 *This, UINT length, DWORD usage, D3DFORMAT format,
        D3DPOOL pool, IDirect3DIndexBuffer9 **buffer, HANDLE *shared);
    HRESULT (STDMETHODCALLTYPE *CreateRenderTarget)(IDirect3DDevice9 *This, UINT width, UINT height, D3DFORMAT format,
        D3DMULTISAMPLE_TYPE samples, DWORD quality, BOOL lockable, IDirect3DSurface9 **surface, HANDLE *shared);
    HRESULT (STDMETHODCALLTYPE *CreateDepthStencilSurface)(IDirect3DDevice9 *This, UINT width, UINT height, D3DFORMAT
        format, D3DMULTISAMPLE_TYPE samples, DWORD quality, BOOL discard, IDirect3DSurface9 **surface, HANDLE
        *shared);
    HRESULT (STDMETHODCALLTYPE *UpdateSurface)(IDirect3DDevice9 *This, IDirect3DSurface9 *source, const RECT *rect,
        IDirect3DSurface9 *target, const POINT *point);
    HRESULT (STDMETHODCALLTYPE *UpdateTexture)(IDirect3DDevice9 *This, IDirect3DBaseTexture9 *source,
        IDirect3DBaseTexture9 *target);
    HRESULT (STDMETHODCALLTYPE *GetRenderTargetData)(IDirect3DDevice9 *This, IDirect3DSurface9 *target,
        IDirect3DSurface9 *memory);
    HRESULT (STDMETHODCALLTYPE *GetFrontBufferData)(IDirect3DDevice9 *This, UINT swap_chain, IDirect3DSurface9
        *memory);
    HRESULT (STDMETHODCALLTYPE *StretchRect)(IDirect3DDevice9 *This, IDirect3DSurface9 *source, const RECT
        *source_rect, IDirect3DSurface9 *target, const RECT *target_rect, D3DTEXTUREFILTERTYPE filter);
    HRESULT (STDMETHODCALLTYPE *ColorFill)(IDirect3DDevice9 *This, IDirect3DSurface9 *surface, const RECT *rect,
        D3DCOLOR color);
    HRESULT (STDMETHODCALLTYPE *CreateOffscreenPlainSurface)(IDirect3DDevice9 *This, UINT width, UINT height,
        D3DFORMAT format, D3DPOOL pool, IDirect3DSurface9 **surface, HANDLE *shared);
    HRESULT (STDMETHODCALLTYPE *SetRenderTarget)(IDirect3DDevice9 *This, DWORD index, IDirect3DSurface9 *surface);
    HRESULT (STDMETHODCALLTYPE *GetRenderTarget)(IDirect3DDevice9 *This, DWORD index, IDirect3DSurface9 **surface);
    HRESULT (STDMETHODCALLTYPE *SetDepthStencilSurface)(IDirect3DDevice9 *This, IDirect3DSurface9 *surface);
    HRESULT (STDMETHODCALLTYPE *GetDepthStencilSurface)(IDirect3DDevice9 *This, IDirect3DSurface9 **surface);
    HRESULT (STDMETHODCALLTYPE *BeginScene)(IDirect3DDevice9 *This);
    HRESULT (STDMETHODCALLTYPE *EndScene)(IDirect3DDevice9 *This);
    HRESULT (STDMETHODCALLTYPE *Clear)(IDirect3DDevice9 *This, DWORD count, const D3DRECT *rects, DWORD flags,
        D3DCOLOR color, float z, DWORD stencil);
    HRESULT (STDMETHODCALLTYPE *SetTransform)(IDirect3DDevice9 *This, D3DTRANSFORMSTATETYPE state, const D3DMATRIX
        *matrix);
    HRESULT (STDMETHODCALLTYPE *GetTransform)(IDirect3DDevice9 *This, D3DTRANSFORMSTATETYPE state, D3DMATRIX *matrix);
    HRESULT (STDMETHODCALLTYPE *MultiplyTransform)(IDirect3DDevice9 *This, D3DTRANSFORMSTATETYPE state, const
        D3DMATRIX *matrix);
    HRESULT (STDMETHODCALLTYPE *SetViewport)(IDirect3DDevice9 *This, const D3DVIEWPORT9 *viewport);
    HRESULT (STDMETHODCALLTYPE *GetViewport)(IDirect3DDevice9 *This, D3DVIEWPORT9 *viewport);
    HRESULT (STDMETHODCALLTYPE *SetMaterial)(IDirect3DDevice9 *This, const D3DMATERIAL9 *material);
    HRESULT (STDMETHODCALLTYPE *GetMaterial)(IDirect3DDevice9 *This, D3DMATERIAL9 *material);
    HRESULT (STDMETHODCALLTYPE *SetLight)(IDirect3DDevice9 *This, DWORD index, const D3DLIGHT9 *light);
    HRESULT (STDMETHODCALLTYPE *GetLight)(IDirect3DDevice9 *This, DWORD index, D3DLIGHT9 *light);
    HRESULT (STDMETHODCALLTYPE *LightEnable)(IDirect3DDevice9 *This, DWORD index, BOOL enable);
    HRESULT (STDMETHODCALLTYPE *GetLightEnable)(IDirect3DDevice9 *This, DWORD index, BOOL *enable);
    HRESULT (STDMETHODCALLTYPE *SetClipPlane)(IDirect3DDevice9 *This, DWORD index, const float *plane);
    HRESULT (STDMETHODCALLTYPE *GetClipPlane)(IDirect3DDevice9 *This, DWORD index, float *plane);
    HRESULT (STDMETHODCALLTYPE *SetRenderState)(IDirect3DDevice9 *This, D3DRENDERSTATETYPE state, DWORD value);
    HRESULT (STDMETHODCALLTYPE *GetRenderState)(IDirect3DDevice9 *This, D3DRENDERSTATETYPE state, DWORD *value);
    HRESULT (STDMETHODCALLTYPE *CreateStateBlock)(IDirect3DDevice9 *This, D3DSTATEBLOCKTYPE type, IDirect3DStateBlock9
        **block);
    HRESULT (STDMETHODCALLTYPE *BeginStateBlock)(IDirect3DDevice9 *This);
    HRESULT (STDMETHODCALLTYPE *EndStateBlock)(IDirect3DDevice9 *This, IDirect3DStateBlock9 **block);
    HRESULT (STDMETHODCALLTYPE *SetClipStatus)(IDirect3DDevice9 *This, const D3DCLIPSTATUS9 *status);
    HRESULT (STDMETHODCALLTYPE *GetClipStatus)(IDirect3DDevice9 *This, D3DCLIPSTATUS9 *status);
    HRESULT (STDMETHODCALLTYPE *GetTexture)(IDirect3DDevice9 *This, DWORD stage, IDirect3DBaseTexture9 **texture);
    HRESULT (STDMETHODCALLTYPE *SetTexture)(IDirect3DDevice9 *This, DWORD stage, IDirect3DBaseTexture9 *texture);
    HRESULT (STDMETHODCALLTYPE *GetTextureStageState)(IDirect3DDevice9 *This, DWORD stage, D3DTEXTURESTAGESTATETYPE
        type, DWORD *value);
    HRESULT (STDMETHODCALLTYPE *SetTextureStageState)(IDirect3DDevice9 *This, DWORD stage, D3DTEXTURESTAGESTATETYPE
        type, DWORD value);
    HRESULT (STDMETHODCALLTYPE *GetSamplerState)(IDirect3DDevice9 *This, DWORD sampler, D3DSAMPLERSTATETYPE type,
        DWORD *value);
    HRESULT (STDMETHODCALLTYPE *SetSamplerState)(IDirect3DDevice9 *This, DWORD sampler, D3DSAMPLERSTATETYPE type,
        DWORD value);
    HRESULT (STDMETHODCALLTYPE *ValidateDevice)(IDirect3DDevice9 *This, DWORD *passes);
    HRESULT (STDMETHODCALLTYPE *SetPaletteEntries)(IDirect3DDevice9 *This, UINT palette, const PALETTEENTRY *entries);
    HRESULT (STDMETHODCALLTYPE *GetPaletteEntries)(IDirect3DDevice9 *This, UINT palette, PALETTEENTRY *entries);
    HRESULT (STDMETHODCALLTYPE *SetCurrentTexturePalette)(IDirect3DDevice9 *This, UINT palette);
    HRESULT (STDMETHODCALLTYPE *GetCurrentTexturePalette)(IDirect3DDevice9 *This, UINT *palette);
    HRESULT (STDMETHODCALLTYPE *SetScissorRect)(IDirect3DDevice9 *This, const RECT *rect);
    HRESULT (STDMETHODCALLTYPE *GetScissorRect)(IDirect3DDevice9 *This, RECT *rect);
    HRESULT (STDMETHODCALLTYPE *SetSoftwareVertexProcessing)(IDirect3DDevice9 *This, BOOL software);
    BOOL (STDMETHODCALLTYPE *GetSoftwareVertexProcessing)(IDirect3DDevice9 *This);
    HRESULT (STDMETHODCALLTYPE *SetNPatchMode)(IDirect3DDevice9 *This, float segments);
    float (STDMETHODCALLTYPE *GetNPatchMode)(IDirect3DDevice9 *This);
    HRESULT (STDMETHODCALLTYPE *DrawPrimitive)(IDirect3DDevice9 *This, D3DPRIMITIVETYPE type, UINT start, UINT count);
    HRESULT (STDMETHODCALLTYPE *DrawIndexedPrimitive)(IDirect3DDevice9 *This, D3DPRIMITIVETYPE type, INT base_vertex,
        UINT min_vertex, UINT vertices, UINT start_index, UINT count);
    HRESULT (STDMETHODCALLTYPE *DrawPrimitiveUP)(IDirect3DDevice9 *This, D3DPRIMITIVETYPE type, UINT count, const void
        *vertices, UINT stride);
    HRESULT (STDMETHODCALLTYPE *DrawIndexedPrimitiveUP)(IDirect3DDevice9 *This, D3DPRIMITIVETYPE type, UINT
        min_vertex, UINT vertices, UINT count, const void *indices, D3DFORMAT index_format, const void *data, UINT
        stride);
    HRESULT (STDMETHODCALLTYPE *ProcessVertices)(IDirect3DDevice9 *This, UINT source, UINT target, UINT count,
        IDirect3DVertexBuffer9 *buffer, IDirect3DVertexDeclaration9 *declaration, DWORD flags);
    HRESULT (STDMETHODCALLTYPE *CreateVertexDeclaration)(IDirect3DDevice9 *This, const D3DVERTEXELEMENT9 *elements,
        IDirect3DVertexDeclaration9 **declaration);
    HRESULT (STDMETHODCALLTYPE *SetVertexDeclaration)(IDirect3DDevice9 *This, IDirect3DVertexDeclaration9
        *declaration);
    HRESULT (STDMETHODCALLTYPE *GetVertexDeclaration)(IDirect3DDevice9 *This, IDirect3DVertexDeclaration9
        **declaration);
    HRESULT (STDMETHODCALLTYPE *SetFVF)(IDirect3DDevice9 *This, DWORD fvf);
    HRESULT (STDMETHODCALLTYPE *GetFVF)(IDirect3DDevice9 *This, DWORD *fvf);
    HRESULT (STDMETHODCALLTYPE *CreateVertexShader)(IDirect3DDevice9 *This, const DWORD *code, IDirect3DVertexShader9
        **shader);
    HRESULT (STDMETHODCALLTYPE *SetVertexShader)(IDirect3DDevice9 *This, IDirect3DVertexShader9 *shader);
    HRESULT (STDMETHODCALLTYPE *GetVertexShader)(IDirect3DDevice9 *This, IDirect3DVertexShader9 **shader);
    HRESULT (STDMETHODCALLTYPE *SetVertexShaderConstantF)(IDirect3DDevice9 *This, UINT start, const float *data, UINT
        count);
    HRESULT (STDMETHODCALLTYPE *GetVertexShaderConstantF)(IDirect3DDevice9 *This, UINT start, float *data, UINT
        count);
    HRESULT (STDMETHODCALLTYPE *SetVertexShaderConstantI)(IDirect3DDevice9 *This, UINT start, const int *data, UINT
        count);
    HRESULT (STDMETHODCALLTYPE *GetVertexShaderConstantI)(IDirect3DDevice9 *This, UINT start, int *data, UINT count);
    HRESULT (STDMETHODCALLTYPE *SetVertexShaderConstantB)(IDirect3DDevice9 *This, UINT start, const BOOL *data, UINT
        count);
    HRESULT (STDMETHODCALLTYPE *GetVertexShaderConstantB)(IDirect3DDevice9 *This, UINT start, BOOL *data, UINT count);
    HRESULT (STDMETHODCALLTYPE *SetStreamSource)(IDirect3DDevice9 *This, UINT stream, IDirect3DVertexBuffer9 *buffer,
        UINT offset, UINT stride);
    HRESULT (STDMETHODCALLTYPE *GetStreamSource)(IDirect3DDevice9 *This, UINT stream, IDirect3DVertexBuffer9 **buffer,
        UINT *offset, UINT *stride);
    HRESULT (STDMETHODCALLTYPE *SetStreamSourceFreq)(IDirect3DDevice9 *This, UINT stream, UINT divider);
    HRESULT (STDMETHODCALLTYPE *GetStreamSourceFreq)(IDirect3DDevice9 *This, UINT stream, UINT *divider);
    HRESULT (STDMETHODCALLTYPE *SetIndices)(IDirect3DDevice9 *This, IDirect3DIndexBuffer9 *buffer);
    HRESULT (STDMETHODCALLTYPE *GetIndices)(IDirect3DDevice9 *This, IDirect3DIndexBuffer9 **buffer);
    HRESULT (STDMETHODCALLTYPE *CreatePixelShader)(IDirect3DDevice9 *This, const DWORD *code, IDirect3DPixelShader9
        **shader);
    HRESULT (STDMETHODCALLTYPE *SetPixelShader)(IDirect3DDevice9 *This, IDirect3DPixelShader9 *shader);
    HRESULT (STDMETHODCALLTYPE *GetPixelShader)(IDirect3DDevice9 *This, IDirect3DPixelShader9 **shader);
    HRESULT (STDMETHODCALLTYPE *SetPixelShaderConstantF)(IDirect3DDevice9 *This, UINT start, const float *data, UINT
        count);
    HRESULT (STDMETHODCALLTYPE *GetPixelShaderConstantF)(IDirect3DDevice9 *This, UINT start, float *data, UINT count);
    HRESULT (STDMETHODCALLTYPE *SetPixelShaderConstantI)(IDirect3DDevice9 *This, UINT start, const int *data, UINT
        count);
    HRESULT (STDMETHODCALLTYPE *GetPixelShaderConstantI)(IDirect3DDevice9 *This, UINT start, int *data, UINT count);
    HRESULT (STDMETHODCALLTYPE *SetPixelShaderConstantB)(IDirect3DDevice9 *This, UINT start, const BOOL *data, UINT
        count);
    HRESULT (STDMETHODCALLTYPE *GetPixelShaderConstantB)(IDirect3DDevice9 *This, UINT start, BOOL *data, UINT count);
    HRESULT (STDMETHODCALLTYPE *DrawRectPatch)(IDirect3DDevice9 *This, UINT handle, const float *segments, const
        D3DRECTPATCH_INFO *info);
    HRESULT (STDMETHODCALLTYPE *DrawTriPatch)(IDirect3DDevice9 *This, UINT handle, const float *segments, const
        D3DTRIPATCH_INFO *info);
    HRESULT (STDMETHODCALLTYPE *DeletePatch)(IDirect3DDevice9 *This, UINT handle);
    HRESULT (STDMETHODCALLTYPE *CreateQuery)(IDirect3DDevice9 *This, D3DQUERYTYPE type, IDirect3DQuery9 **query);
} IDirect3DDevice9Vtbl;
struct IDirect3DDevice9 {
    const IDirect3DDevice9Vtbl *lpVtbl;
};

typedef struct IDirect3DDevice9ExVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDirect3DDevice9Ex *This, REFIID riid, void **object);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDirect3DDevice9Ex *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDirect3DDevice9Ex *This);
    HRESULT (STDMETHODCALLTYPE *TestCooperativeLevel)(IDirect3DDevice9Ex *This);
    UINT (STDMETHODCALLTYPE *GetAvailableTextureMem)(IDirect3DDevice9Ex *This);
    HRESULT (STDMETHODCALLTYPE *EvictManagedResources)(IDirect3DDevice9Ex *This);
    HRESULT (STDMETHODCALLTYPE *GetDirect3D)(IDirect3DDevice9Ex *This, IDirect3D9 **d3d);
    HRESULT (STDMETHODCALLTYPE *GetDeviceCaps)(IDirect3DDevice9Ex *This, D3DCAPS9 *caps);
    HRESULT (STDMETHODCALLTYPE *GetDisplayMode)(IDirect3DDevice9Ex *This, UINT swap_chain, D3DDISPLAYMODE *mode);
    HRESULT (STDMETHODCALLTYPE *GetCreationParameters)(IDirect3DDevice9Ex *This, D3DDEVICE_CREATION_PARAMETERS
        *parameters);
    HRESULT (STDMETHODCALLTYPE *SetCursorProperties)(IDirect3DDevice9Ex *This, UINT x, UINT y, IDirect3DSurface9
        *bitmap);
    void (STDMETHODCALLTYPE *SetCursorPosition)(IDirect3DDevice9Ex *This, int x, int y, DWORD flags);
    BOOL (STDMETHODCALLTYPE *ShowCursor)(IDirect3DDevice9Ex *This, BOOL show);
    HRESULT (STDMETHODCALLTYPE *CreateAdditionalSwapChain)(IDirect3DDevice9Ex *This, D3DPRESENT_PARAMETERS
        *parameters, IDirect3DSwapChain9 **swap_chain);
    HRESULT (STDMETHODCALLTYPE *GetSwapChain)(IDirect3DDevice9Ex *This, UINT index, IDirect3DSwapChain9 **swap_chain);
    UINT (STDMETHODCALLTYPE *GetNumberOfSwapChains)(IDirect3DDevice9Ex *This);
    HRESULT (STDMETHODCALLTYPE *Reset)(IDirect3DDevice9Ex *This, D3DPRESENT_PARAMETERS *parameters);
    HRESULT (STDMETHODCALLTYPE *Present)(IDirect3DDevice9Ex *This, const RECT *source, const RECT *target, HWND
        window, const RGNDATA *dirty);
    HRESULT (STDMETHODCALLTYPE *GetBackBuffer)(IDirect3DDevice9Ex *This, UINT swap_chain, UINT index,
        D3DBACKBUFFER_TYPE type, IDirect3DSurface9 **surface);
    HRESULT (STDMETHODCALLTYPE *GetRasterStatus)(IDirect3DDevice9Ex *This, UINT swap_chain, D3DRASTER_STATUS *status);
    HRESULT (STDMETHODCALLTYPE *SetDialogBoxMode)(IDirect3DDevice9Ex *This, BOOL enable);
    void (STDMETHODCALLTYPE *SetGammaRamp)(IDirect3DDevice9Ex *This, UINT swap_chain, DWORD flags, const D3DGAMMARAMP
        *ramp);
    void (STDMETHODCALLTYPE *GetGammaRamp)(IDirect3DDevice9Ex *This, UINT swap_chain, D3DGAMMARAMP *ramp);
    HRESULT (STDMETHODCALLTYPE *CreateTexture)(IDirect3DDevice9Ex *This, UINT width, UINT height, UINT levels, DWORD
        usage, D3DFORMAT format, D3DPOOL pool, IDirect3DTexture9 **texture, HANDLE *shared);
    HRESULT (STDMETHODCALLTYPE *CreateVolumeTexture)(IDirect3DDevice9Ex *This, UINT width, UINT height, UINT depth,
        UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DVolumeTexture9 **texture, HANDLE *shared);
    HRESULT (STDMETHODCALLTYPE *CreateCubeTexture)(IDirect3DDevice9Ex *This, UINT edge, UINT levels, DWORD usage,
        D3DFORMAT format, D3DPOOL pool, IDirect3DCubeTexture9 **texture, HANDLE *shared);
    HRESULT (STDMETHODCALLTYPE *CreateVertexBuffer)(IDirect3DDevice9Ex *This, UINT length, DWORD usage, DWORD fvf,
        D3DPOOL pool, IDirect3DVertexBuffer9 **buffer, HANDLE *shared);
    HRESULT (STDMETHODCALLTYPE *CreateIndexBuffer)(IDirect3DDevice9Ex *This, UINT length, DWORD usage, D3DFORMAT
        format, D3DPOOL pool, IDirect3DIndexBuffer9 **buffer, HANDLE *shared);
    HRESULT (STDMETHODCALLTYPE *CreateRenderTarget)(IDirect3DDevice9Ex *This, UINT width, UINT height, D3DFORMAT
        format, D3DMULTISAMPLE_TYPE samples, DWORD quality, BOOL lockable, IDirect3DSurface9 **surface, HANDLE
        *shared);
    HRESULT (STDMETHODCALLTYPE *CreateDepthStencilSurface)(IDirect3DDevice9Ex *This, UINT width, UINT height,
        D3DFORMAT format, D3DMULTISAMPLE_TYPE samples, DWORD quality, BOOL discard, IDirect3DSurface9 **surface,
        HANDLE *shared);
    HRESULT (STDMETHODCALLTYPE *UpdateSurface)(IDirect3DDevice9Ex *This, IDirect3DSurface9 *source, const RECT *rect,
        IDirect3DSurface9 *target, const POINT *point);
    HRESULT (STDMETHODCALLTYPE *UpdateTexture)(IDirect3DDevice9Ex *This, IDirect3DBaseTexture9 *source,
        IDirect3DBaseTexture9 *target);
    HRESULT (STDMETHODCALLTYPE *GetRenderTargetData)(IDirect3DDevice9Ex *This, IDirect3DSurface9 *target,
        IDirect3DSurface9 *memory);
    HRESULT (STDMETHODCALLTYPE *GetFrontBufferData)(IDirect3DDevice9Ex *This, UINT swap_chain, IDirect3DSurface9
        *memory);
    HRESULT (STDMETHODCALLTYPE *StretchRect)(IDirect3DDevice9Ex *This, IDirect3DSurface9 *source, const RECT
        *source_rect, IDirect3DSurface9 *target, const RECT *target_rect, D3DTEXTUREFILTERTYPE filter);
    HRESULT (STDMETHODCALLTYPE *ColorFill)(IDirect3DDevice9Ex *This, IDirect3DSurface9 *surface, const RECT *rect,
        D3DCOLOR color);
    HRESULT (STDMETHODCALLTYPE *CreateOffscreenPlainSurface)(IDirect3DDevice9Ex *This, UINT width, UINT height,
        D3DFORMAT format, D3DPOOL pool, IDirect3DSurface9 **surface, HANDLE *shared);
    HRESULT (STDMETHODCALLTYPE *SetRenderTarget)(IDirect3DDevice9Ex *This, DWORD index, IDirect3DSurface9 *surface);
    HRESULT (STDMETHODCALLTYPE *GetRenderTarget)(IDirect3DDevice9Ex *This, DWORD index, IDirect3DSurface9 **surface);
    HRESULT (STDMETHODCALLTYPE *SetDepthStencilSurface)(IDirect3DDevice9Ex *This, IDirect3DSurface9 *surface);
    HRESULT (STDMETHODCALLTYPE *GetDepthStencilSurface)(IDirect3DDevice9Ex *This, IDirect3DSurface9 **surface);
    HRESULT (STDMETHODCALLTYPE *BeginScene)(IDirect3DDevice9Ex *This);
    HRESULT (STDMETHODCALLTYPE *EndScene)(IDirect3DDevice9Ex *This);
    HRESULT (STDMETHODCALLTYPE *Clear)(IDirect3DDevice9Ex *This, DWORD count, const D3DRECT *rects, DWORD flags,
        D3DCOLOR color, float z, DWORD stencil);
    HRESULT (STDMETHODCALLTYPE *SetTransform)(IDirect3DDevice9Ex *This, D3DTRANSFORMSTATETYPE state, const D3DMATRIX
        *matrix);
    HRESULT (STDMETHODCALLTYPE *GetTransform)(IDirect3DDevice9Ex *This, D3DTRANSFORMSTATETYPE state, D3DMATRIX
        *matrix);
    HRESULT (STDMETHODCALLTYPE *MultiplyTransform)(IDirect3DDevice9Ex *This, D3DTRANSFORMSTATETYPE state, const
        D3DMATRIX *matrix);
    HRESULT (STDMETHODCALLTYPE *SetViewport)(IDirect3DDevice9Ex *This, const D3DVIEWPORT9 *viewport);
    HRESULT (STDMETHODCALLTYPE *GetViewport)(IDirect3DDevice9Ex *This, D3DVIEWPORT9 *viewport);
    HRESULT (STDMETHODCALLTYPE *SetMaterial)(IDirect3DDevice9Ex *This, const D3DMATERIAL9 *material);
    HRESULT (STDMETHODCALLTYPE *GetMaterial)(IDirect3DDevice9Ex *This, D3DMATERIAL9 *material);
    HRESULT (STDMETHODCALLTYPE *SetLight)(IDirect3DDevice9Ex *This, DWORD index, const D3DLIGHT9 *light);
    HRESULT (STDMETHODCALLTYPE *GetLight)(IDirect3DDevice9Ex *This, DWORD index, D3DLIGHT9 *light);
    HRESULT (STDMETHODCALLTYPE *LightEnable)(IDirect3DDevice9Ex *This, DWORD index, BOOL enable);
    HRESULT (STDMETHODCALLTYPE *GetLightEnable)(IDirect3DDevice9Ex *This, DWORD index, BOOL *enable);
    HRESULT (STDMETHODCALLTYPE *SetClipPlane)(IDirect3DDevice9Ex *This, DWORD index, const float *plane);
    HRESULT (STDMETHODCALLTYPE *GetClipPlane)(IDirect3DDevice9Ex *This, DWORD index, float *plane);
    HRESULT (STDMETHODCALLTYPE *SetRenderState)(IDirect3DDevice9Ex *This, D3DRENDERSTATETYPE state, DWORD value);
    HRESULT (STDMETHODCALLTYPE *GetRenderState)(IDirect3DDevice9Ex *This, D3DRENDERSTATETYPE state, DWORD *value);
    HRESULT (STDMETHODCALLTYPE *CreateStateBlock)(IDirect3DDevice9Ex *This, D3DSTATEBLOCKTYPE type,
        IDirect3DStateBlock9 **block);
    HRESULT (STDMETHODCALLTYPE *BeginStateBlock)(IDirect3DDevice9Ex *This);
    HRESULT (STDMETHODCALLTYPE *EndStateBlock)(IDirect3DDevice9Ex *This, IDirect3DStateBlock9 **block);
    HRESULT (STDMETHODCALLTYPE *SetClipStatus)(IDirect3DDevice9Ex *This, const D3DCLIPSTATUS9 *status);
    HRESULT (STDMETHODCALLTYPE *GetClipStatus)(IDirect3DDevice9Ex *This, D3DCLIPSTATUS9 *status);
    HRESULT (STDMETHODCALLTYPE *GetTexture)(IDirect3DDevice9Ex *This, DWORD stage, IDirect3DBaseTexture9 **texture);
    HRESULT (STDMETHODCALLTYPE *SetTexture)(IDirect3DDevice9Ex *This, DWORD stage, IDirect3DBaseTexture9 *texture);
    HRESULT (STDMETHODCALLTYPE *GetTextureStageState)(IDirect3DDevice9Ex *This, DWORD stage, D3DTEXTURESTAGESTATETYPE
        type, DWORD *value);
    HRESULT (STDMETHODCALLTYPE *SetTextureStageState)(IDirect3DDevice9Ex *This, DWORD stage, D3DTEXTURESTAGESTATETYPE
        type, DWORD value);
    HRESULT (STDMETHODCALLTYPE *GetSamplerState)(IDirect3DDevice9Ex *This, DWORD sampler, D3DSAMPLERSTATETYPE type,
        DWORD *value);
    HRESULT (STDMETHODCALLTYPE *SetSamplerState)(IDirect3DDevice9Ex *This, DWORD sampler, D3DSAMPLERSTATETYPE type,
        DWORD value);
    HRESULT (STDMETHODCALLTYPE *ValidateDevice)(IDirect3DDevice9Ex *This, DWORD *passes);
    HRESULT (STDMETHODCALLTYPE *SetPaletteEntries)(IDirect3DDevice9Ex *This, UINT palette, const PALETTEENTRY
        *entries);
    HRESULT (STDMETHODCALLTYPE *GetPaletteEntries)(IDirect3DDevice9Ex *This, UINT palette, PALETTEENTRY *entries);
    HRESULT (STDMETHODCALLTYPE *SetCurrentTexturePalette)(IDirect3DDevice9Ex *This, UINT palette);
    HRESULT (STDMETHODCALLTYPE *GetCurrentTexturePalette)(IDirect3DDevice9Ex *This, UINT *palette);
    HRESULT (STDMETHODCALLTYPE *SetScissorRect)(IDirect3DDevice9Ex *This, const RECT *rect);
    HRESULT (STDMETHODCALLTYPE *GetScissorRect)(IDirect3DDevice9Ex *This, RECT *rect);
    HRESULT (STDMETHODCALLTYPE *SetSoftwareVertexProcessing)(IDirect3DDevice9Ex *This, BOOL software);
    BOOL (STDMETHODCALLTYPE *GetSoftwareVertexProcessing)(IDirect3DDevice9Ex *This);
    HRESULT (STDMETHODCALLTYPE *SetNPatchMode)(IDirect3DDevice9Ex *This, float segments);
    float (STDMETHODCALLTYPE *GetNPatchMode)(IDirect3DDevice9Ex *This);
    HRESULT (STDMETHODCALLTYPE *DrawPrimitive)(IDirect3DDevice9Ex *This, D3DPRIMITIVETYPE type, UINT start, UINT
        count);
    HRESULT (STDMETHODCALLTYPE *DrawIndexedPrimitive)(IDirect3DDevice9Ex *This, D3DPRIMITIVETYPE type, INT
        base_vertex, UINT min_vertex, UINT vertices, UINT start_index, UINT count);
    HRESULT (STDMETHODCALLTYPE *DrawPrimitiveUP)(IDirect3DDevice9Ex *This, D3DPRIMITIVETYPE type, UINT count, const
        void *vertices, UINT stride);
    HRESULT (STDMETHODCALLTYPE *DrawIndexedPrimitiveUP)(IDirect3DDevice9Ex *This, D3DPRIMITIVETYPE type, UINT
        min_vertex, UINT vertices, UINT count, const void *indices, D3DFORMAT index_format, const void *data, UINT
        stride);
    HRESULT (STDMETHODCALLTYPE *ProcessVertices)(IDirect3DDevice9Ex *This, UINT source, UINT target, UINT count,
        IDirect3DVertexBuffer9 *buffer, IDirect3DVertexDeclaration9 *declaration, DWORD flags);
    HRESULT (STDMETHODCALLTYPE *CreateVertexDeclaration)(IDirect3DDevice9Ex *This, const D3DVERTEXELEMENT9 *elements,
        IDirect3DVertexDeclaration9 **declaration);
    HRESULT (STDMETHODCALLTYPE *SetVertexDeclaration)(IDirect3DDevice9Ex *This, IDirect3DVertexDeclaration9
        *declaration);
    HRESULT (STDMETHODCALLTYPE *GetVertexDeclaration)(IDirect3DDevice9Ex *This, IDirect3DVertexDeclaration9
        **declaration);
    HRESULT (STDMETHODCALLTYPE *SetFVF)(IDirect3DDevice9Ex *This, DWORD fvf);
    HRESULT (STDMETHODCALLTYPE *GetFVF)(IDirect3DDevice9Ex *This, DWORD *fvf);
    HRESULT (STDMETHODCALLTYPE *CreateVertexShader)(IDirect3DDevice9Ex *This, const DWORD *code,
        IDirect3DVertexShader9 **shader);
    HRESULT (STDMETHODCALLTYPE *SetVertexShader)(IDirect3DDevice9Ex *This, IDirect3DVertexShader9 *shader);
    HRESULT (STDMETHODCALLTYPE *GetVertexShader)(IDirect3DDevice9Ex *This, IDirect3DVertexShader9 **shader);
    HRESULT (STDMETHODCALLTYPE *SetVertexShaderConstantF)(IDirect3DDevice9Ex *This, UINT start, const float *data,
        UINT count);
    HRESULT (STDMETHODCALLTYPE *GetVertexShaderConstantF)(IDirect3DDevice9Ex *This, UINT start, float *data, UINT
        count);
    HRESULT (STDMETHODCALLTYPE *SetVertexShaderConstantI)(IDirect3DDevice9Ex *This, UINT start, const int *data, UINT
        count);
    HRESULT (STDMETHODCALLTYPE *GetVertexShaderConstantI)(IDirect3DDevice9Ex *This, UINT start, int *data, UINT
        count);
    HRESULT (STDMETHODCALLTYPE *SetVertexShaderConstantB)(IDirect3DDevice9Ex *This, UINT start, const BOOL *data, UINT
        count);
    HRESULT (STDMETHODCALLTYPE *GetVertexShaderConstantB)(IDirect3DDevice9Ex *This, UINT start, BOOL *data, UINT
        count);
    HRESULT (STDMETHODCALLTYPE *SetStreamSource)(IDirect3DDevice9Ex *This, UINT stream, IDirect3DVertexBuffer9
        *buffer, UINT offset, UINT stride);
    HRESULT (STDMETHODCALLTYPE *GetStreamSource)(IDirect3DDevice9Ex *This, UINT stream, IDirect3DVertexBuffer9
        **buffer, UINT *offset, UINT *stride);
    HRESULT (STDMETHODCALLTYPE *SetStreamSourceFreq)(IDirect3DDevice9Ex *This, UINT stream, UINT divider);
    HRESULT (STDMETHODCALLTYPE *GetStreamSourceFreq)(IDirect3DDevice9Ex *This, UINT stream, UINT *divider);
    HRESULT (STDMETHODCALLTYPE *SetIndices)(IDirect3DDevice9Ex *This, IDirect3DIndexBuffer9 *buffer);
    HRESULT (STDMETHODCALLTYPE *GetIndices)(IDirect3DDevice9Ex *This, IDirect3DIndexBuffer9 **buffer);
    HRESULT (STDMETHODCALLTYPE *CreatePixelShader)(IDirect3DDevice9Ex *This, const DWORD *code, IDirect3DPixelShader9
        **shader);
    HRESULT (STDMETHODCALLTYPE *SetPixelShader)(IDirect3DDevice9Ex *This, IDirect3DPixelShader9 *shader);
    HRESULT (STDMETHODCALLTYPE *GetPixelShader)(IDirect3DDevice9Ex *This, IDirect3DPixelShader9 **shader);
    HRESULT (STDMETHODCALLTYPE *SetPixelShaderConstantF)(IDirect3DDevice9Ex *This, UINT start, const float *data, UINT
        count);
    HRESULT (STDMETHODCALLTYPE *GetPixelShaderConstantF)(IDirect3DDevice9Ex *This, UINT start, float *data, UINT
        count);
    HRESULT (STDMETHODCALLTYPE *SetPixelShaderConstantI)(IDirect3DDevice9Ex *This, UINT start, const int *data, UINT
        count);
    HRESULT (STDMETHODCALLTYPE *GetPixelShaderConstantI)(IDirect3DDevice9Ex *This, UINT start, int *data, UINT count);
    HRESULT (STDMETHODCALLTYPE *SetPixelShaderConstantB)(IDirect3DDevice9Ex *This, UINT start, const BOOL *data, UINT
        count);
    HRESULT (STDMETHODCALLTYPE *GetPixelShaderConstantB)(IDirect3DDevice9Ex *This, UINT start, BOOL *data, UINT
        count);
    HRESULT (STDMETHODCALLTYPE *DrawRectPatch)(IDirect3DDevice9Ex *This, UINT handle, const float *segments, const
        D3DRECTPATCH_INFO *info);
    HRESULT (STDMETHODCALLTYPE *DrawTriPatch)(IDirect3DDevice9Ex *This, UINT handle, const float *segments, const
        D3DTRIPATCH_INFO *info);
    HRESULT (STDMETHODCALLTYPE *DeletePatch)(IDirect3DDevice9Ex *This, UINT handle);
    HRESULT (STDMETHODCALLTYPE *CreateQuery)(IDirect3DDevice9Ex *This, D3DQUERYTYPE type, IDirect3DQuery9 **query);
    HRESULT (STDMETHODCALLTYPE *SetConvolutionMonoKernel)(IDirect3DDevice9Ex *This, UINT width, UINT height, float
        *rows, float *columns);
    HRESULT (STDMETHODCALLTYPE *ComposeRects)(IDirect3DDevice9Ex *This, IDirect3DSurface9 *source, IDirect3DSurface9
        *target, IDirect3DVertexBuffer9 *source_rects, UINT count, IDirect3DVertexBuffer9 *target_rects,
        D3DCOMPOSERECTSOP operation, int x, int y);
    HRESULT (STDMETHODCALLTYPE *PresentEx)(IDirect3DDevice9Ex *This, const RECT *source, const RECT *target, HWND
        window, const RGNDATA *dirty, DWORD flags);
    HRESULT (STDMETHODCALLTYPE *GetGPUThreadPriority)(IDirect3DDevice9Ex *This, INT *priority);
    HRESULT (STDMETHODCALLTYPE *SetGPUThreadPriority)(IDirect3DDevice9Ex *This, INT priority);
    HRESULT (STDMETHODCALLTYPE *WaitForVBlank)(IDirect3DDevice9Ex *This, UINT swap_chain);
    HRESULT (STDMETHODCALLTYPE *CheckResourceResidency)(IDirect3DDevice9Ex *This, IDirect3DResource9 **resources,
        UINT32 count);
    HRESULT (STDMETHODCALLTYPE *SetMaximumFrameLatency)(IDirect3DDevice9Ex *This, UINT frames);
    HRESULT (STDMETHODCALLTYPE *GetMaximumFrameLatency)(IDirect3DDevice9Ex *This, UINT *frames);
    HRESULT (STDMETHODCALLTYPE *CheckDeviceState)(IDirect3DDevice9Ex *This, HWND window);
    HRESULT (STDMETHODCALLTYPE *CreateRenderTargetEx)(IDirect3DDevice9Ex *This, UINT width, UINT height, D3DFORMAT
        format, D3DMULTISAMPLE_TYPE samples, DWORD quality, BOOL lockable, IDirect3DSurface9 **surface, HANDLE
        *shared, DWORD usage);
    HRESULT (STDMETHODCALLTYPE *CreateOffscreenPlainSurfaceEx)(IDirect3DDevice9Ex *This, UINT width, UINT height,
        D3DFORMAT format, D3DPOOL pool, IDirect3DSurface9 **surface, HANDLE *shared, DWORD usage);
    HRESULT (STDMETHODCALLTYPE *CreateDepthStencilSurfaceEx)(IDirect3DDevice9Ex *This, UINT width, UINT height,
        D3DFORMAT format, D3DMULTISAMPLE_TYPE samples, DWORD quality, BOOL discard, IDirect3DSurface9 **surface,
        HANDLE *shared, DWORD usage);
    HRESULT (STDMETHODCALLTYPE *ResetEx)(IDirect3DDevice9Ex *This, D3DPRESENT_PARAMETERS *parameters, D3DDISPLAYMODEEX
        *mode);
    HRESULT (STDMETHODCALLTYPE *GetDisplayModeEx)(IDirect3DDevice9Ex *This, UINT swap_chain, D3DDISPLAYMODEEX *mode,
        D3DDISPLAYROTATION *rotation);
} IDirect3DDevice9ExVtbl;
struct IDirect3DDevice9Ex {
    const IDirect3DDevice9ExVtbl *lpVtbl;
};

typedef struct IDirect3DStateBlock9Vtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDirect3DStateBlock9 *This, REFIID riid, void **object);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDirect3DStateBlock9 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDirect3DStateBlock9 *This);
    HRESULT (STDMETHODCALLTYPE *GetDevice)(IDirect3DStateBlock9 *This, IDirect3DDevice9 **device);
    HRESULT (STDMETHODCALLTYPE *Capture)(IDirect3DStateBlock9 *This);
    HRESULT (STDMETHODCALLTYPE *Apply)(IDirect3DStateBlock9 *This);
} IDirect3DStateBlock9Vtbl;
struct IDirect3DStateBlock9 {
    const IDirect3DStateBlock9Vtbl *lpVtbl;
};

typedef struct IDirect3DSwapChain9Vtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDirect3DSwapChain9 *This, REFIID riid, void **object);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDirect3DSwapChain9 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDirect3DSwapChain9 *This);
    HRESULT (STDMETHODCALLTYPE *Present)(IDirect3DSwapChain9 *This, const RECT *source, const RECT *target, HWND
        window, const RGNDATA *dirty, DWORD flags);
    HRESULT (STDMETHODCALLTYPE *GetFrontBufferData)(IDirect3DSwapChain9 *This, IDirect3DSurface9 *memory);
    HRESULT (STDMETHODCALLTYPE *GetBackBuffer)(IDirect3DSwapChain9 *This, UINT index, D3DBACKBUFFER_TYPE type,
        IDirect3DSurface9 **surface);
    HRESULT (STDMETHODCALLTYPE *GetRasterStatus)(IDirect3DSwapChain9 *This, D3DRASTER_STATUS *status);
    HRESULT (STDMETHODCALLTYPE *GetDisplayMode)(IDirect3DSwapChain9 *This, D3DDISPLAYMODE *mode);
    HRESULT (STDMETHODCALLTYPE *GetDevice)(IDirect3DSwapChain9 *This, IDirect3DDevice9 **device);
    HRESULT (STDMETHODCALLTYPE *GetPresentParameters)(IDirect3DSwapChain9 *This, D3DPRESENT_PARAMETERS *parameters);
} IDirect3DSwapChain9Vtbl;
struct IDirect3DSwapChain9 {
    const IDirect3DSwapChain9Vtbl *lpVtbl;
};

typedef struct IDirect3DSwapChain9ExVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDirect3DSwapChain9Ex *This, REFIID riid, void **object);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDirect3DSwapChain9Ex *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDirect3DSwapChain9Ex *This);
    HRESULT (STDMETHODCALLTYPE *Present)(IDirect3DSwapChain9Ex *This, const RECT *source, const RECT *target, HWND
        window, const RGNDATA *dirty, DWORD flags);
    HRESULT (STDMETHODCALLTYPE *GetFrontBufferData)(IDirect3DSwapChain9Ex *This, IDirect3DSurface9 *memory);
    HRESULT (STDMETHODCALLTYPE *GetBackBuffer)(IDirect3DSwapChain9Ex *This, UINT index, D3DBACKBUFFER_TYPE type,
        IDirect3DSurface9 **surface);
    HRESULT (STDMETHODCALLTYPE *GetRasterStatus)(IDirect3DSwapChain9Ex *This, D3DRASTER_STATUS *status);
    HRESULT (STDMETHODCALLTYPE *GetDisplayMode)(IDirect3DSwapChain9Ex *This, D3DDISPLAYMODE *mode);
    HRESULT (STDMETHODCALLTYPE *GetDevice)(IDirect3DSwapChain9Ex *This, IDirect3DDevice9 **device);
    HRESULT (STDMETHODCALLTYPE *GetPresentParameters)(IDirect3DSwapChain9Ex *This, D3DPRESENT_PARAMETERS *parameters);
    HRESULT (STDMETHODCALLTYPE *GetLastPresentCount)(IDirect3DSwapChain9Ex *This, UINT *count);
    HRESULT (STDMETHODCALLTYPE *GetPresentStats)(IDirect3DSwapChain9Ex *This, D3DPRESENTSTATS *stats);
    HRESULT (STDMETHODCALLTYPE *GetDisplayModeEx)(IDirect3DSwapChain9Ex *This, D3DDISPLAYMODEEX *mode,
        D3DDISPLAYROTATION *rotation);
} IDirect3DSwapChain9ExVtbl;
struct IDirect3DSwapChain9Ex {
    const IDirect3DSwapChain9ExVtbl *lpVtbl;
};

typedef struct IDirect3DResource9Vtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDirect3DResource9 *This, REFIID riid, void **object);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDirect3DResource9 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDirect3DResource9 *This);
    HRESULT (STDMETHODCALLTYPE *GetDevice)(IDirect3DResource9 *This, IDirect3DDevice9 **device);
    HRESULT (STDMETHODCALLTYPE *SetPrivateData)(IDirect3DResource9 *This, REFGUID guid, const void *data, DWORD size,
        DWORD flags);
    HRESULT (STDMETHODCALLTYPE *GetPrivateData)(IDirect3DResource9 *This, REFGUID guid, void *data, DWORD *size);
    HRESULT (STDMETHODCALLTYPE *FreePrivateData)(IDirect3DResource9 *This, REFGUID guid);
    DWORD (STDMETHODCALLTYPE *SetPriority)(IDirect3DResource9 *This, DWORD priority);
    DWORD (STDMETHODCALLTYPE *GetPriority)(IDirect3DResource9 *This);
    void (STDMETHODCALLTYPE *PreLoad)(IDirect3DResource9 *This);
    D3DRESOURCETYPE (STDMETHODCALLTYPE *GetType)(IDirect3DResource9 *This);
} IDirect3DResource9Vtbl;
struct IDirect3DResource9 {
    const IDirect3DResource9Vtbl *lpVtbl;
};

typedef struct IDirect3DVertexDeclaration9Vtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDirect3DVertexDeclaration9 *This, REFIID riid, void **object);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDirect3DVertexDeclaration9 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDirect3DVertexDeclaration9 *This);
    HRESULT (STDMETHODCALLTYPE *GetDevice)(IDirect3DVertexDeclaration9 *This, IDirect3DDevice9 **device);
    HRESULT (STDMETHODCALLTYPE *GetDeclaration)(IDirect3DVertexDeclaration9 *This, D3DVERTEXELEMENT9 *elements, UINT
        *count);
} IDirect3DVertexDeclaration9Vtbl;
struct IDirect3DVertexDeclaration9 {
    const IDirect3DVertexDeclaration9Vtbl *lpVtbl;
};

typedef struct IDirect3DVertexShader9Vtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDirect3DVertexShader9 *This, REFIID riid, void **object);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDirect3DVertexShader9 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDirect3DVertexShader9 *This);
    HRESULT (STDMETHODCALLTYPE *GetDevice)(IDirect3DVertexShader9 *This, IDirect3DDevice9 **device);
    HRESULT (STDMETHODCALLTYPE *GetFunction)(IDirect3DVertexShader9 *This, void *data, UINT *size);
} IDirect3DVertexShader9Vtbl;
struct IDirect3DVertexShader9 {
    const IDirect3DVertexShader9Vtbl *lpVtbl;
};

typedef struct IDirect3DPixelShader9Vtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDirect3DPixelShader9 *This, REFIID riid, void **object);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDirect3DPixelShader9 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDirect3DPixelShader9 *This);
    HRESULT (STDMETHODCALLTYPE *GetDevice)(IDirect3DPixelShader9 *This, IDirect3DDevice9 **device);
    HRESULT (STDMETHODCALLTYPE *GetFunction)(IDirect3DPixelShader9 *This, void *data, UINT *size);
} IDirect3DPixelShader9Vtbl;
struct IDirect3DPixelShader9 {
    const IDirect3DPixelShader9Vtbl *lpVtbl;
};

typedef struct IDirect3DBaseTexture9Vtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDirect3DBaseTexture9 *This, REFIID riid, void **object);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDirect3DBaseTexture9 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDirect3DBaseTexture9 *This);
    HRESULT (STDMETHODCALLTYPE *GetDevice)(IDirect3DBaseTexture9 *This, IDirect3DDevice9 **device);
    HRESULT (STDMETHODCALLTYPE *SetPrivateData)(IDirect3DBaseTexture9 *This, REFGUID guid, const void *data, DWORD
        size, DWORD flags);
    HRESULT (STDMETHODCALLTYPE *GetPrivateData)(IDirect3DBaseTexture9 *This, REFGUID guid, void *data, DWORD *size);
    HRESULT (STDMETHODCALLTYPE *FreePrivateData)(IDirect3DBaseTexture9 *This, REFGUID guid);
    DWORD (STDMETHODCALLTYPE *SetPriority)(IDirect3DBaseTexture9 *This, DWORD priority);
    DWORD (STDMETHODCALLTYPE *GetPriority)(IDirect3DBaseTexture9 *This);
    void (STDMETHODCALLTYPE *PreLoad)(IDirect3DBaseTexture9 *This);
    D3DRESOURCETYPE (STDMETHODCALLTYPE *GetType)(IDirect3DBaseTexture9 *This);
    DWORD (STDMETHODCALLTYPE *SetLOD)(IDirect3DBaseTexture9 *This, DWORD lod);
    DWORD (STDMETHODCALLTYPE *GetLOD)(IDirect3DBaseTexture9 *This);
    DWORD (STDMETHODCALLTYPE *GetLevelCount)(IDirect3DBaseTexture9 *This);
    HRESULT (STDMETHODCALLTYPE *SetAutoGenFilterType)(IDirect3DBaseTexture9 *This, D3DTEXTUREFILTERTYPE filter);
    D3DTEXTUREFILTERTYPE (STDMETHODCALLTYPE *GetAutoGenFilterType)(IDirect3DBaseTexture9 *This);
    void (STDMETHODCALLTYPE *GenerateMipSubLevels)(IDirect3DBaseTexture9 *This);
} IDirect3DBaseTexture9Vtbl;
struct IDirect3DBaseTexture9 {
    const IDirect3DBaseTexture9Vtbl *lpVtbl;
};

typedef struct IDirect3DTexture9Vtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDirect3DTexture9 *This, REFIID riid, void **object);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDirect3DTexture9 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDirect3DTexture9 *This);
    HRESULT (STDMETHODCALLTYPE *GetDevice)(IDirect3DTexture9 *This, IDirect3DDevice9 **device);
    HRESULT (STDMETHODCALLTYPE *SetPrivateData)(IDirect3DTexture9 *This, REFGUID guid, const void *data, DWORD size,
        DWORD flags);
    HRESULT (STDMETHODCALLTYPE *GetPrivateData)(IDirect3DTexture9 *This, REFGUID guid, void *data, DWORD *size);
    HRESULT (STDMETHODCALLTYPE *FreePrivateData)(IDirect3DTexture9 *This, REFGUID guid);
    DWORD (STDMETHODCALLTYPE *SetPriority)(IDirect3DTexture9 *This, DWORD priority);
    DWORD (STDMETHODCALLTYPE *GetPriority)(IDirect3DTexture9 *This);
    void (STDMETHODCALLTYPE *PreLoad)(IDirect3DTexture9 *This);
    D3DRESOURCETYPE (STDMETHODCALLTYPE *GetType)(IDirect3DTexture9 *This);
    DWORD (STDMETHODCALLTYPE *SetLOD)(IDirect3DTexture9 *This, DWORD lod);
    DWORD (STDMETHODCALLTYPE *GetLOD)(IDirect3DTexture9 *This);
    DWORD (STDMETHODCALLTYPE *GetLevelCount)(IDirect3DTexture9 *This);
    HRESULT (STDMETHODCALLTYPE *SetAutoGenFilterType)(IDirect3DTexture9 *This, D3DTEXTUREFILTERTYPE filter);
    D3DTEXTUREFILTERTYPE (STDMETHODCALLTYPE *GetAutoGenFilterType)(IDirect3DTexture9 *This);
    void (STDMETHODCALLTYPE *GenerateMipSubLevels)(IDirect3DTexture9 *This);
    HRESULT (STDMETHODCALLTYPE *GetLevelDesc)(IDirect3DTexture9 *This, UINT level, D3DSURFACE_DESC *desc);
    HRESULT (STDMETHODCALLTYPE *GetSurfaceLevel)(IDirect3DTexture9 *This, UINT level, IDirect3DSurface9 **surface);
    HRESULT (STDMETHODCALLTYPE *LockRect)(IDirect3DTexture9 *This, UINT level, D3DLOCKED_RECT *locked, const RECT
        *rect, DWORD flags);
    HRESULT (STDMETHODCALLTYPE *UnlockRect)(IDirect3DTexture9 *This, UINT level);
    HRESULT (STDMETHODCALLTYPE *AddDirtyRect)(IDirect3DTexture9 *This, const RECT *rect);
} IDirect3DTexture9Vtbl;
struct IDirect3DTexture9 {
    const IDirect3DTexture9Vtbl *lpVtbl;
};

typedef struct IDirect3DVolumeTexture9Vtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDirect3DVolumeTexture9 *This, REFIID riid, void **object);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDirect3DVolumeTexture9 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDirect3DVolumeTexture9 *This);
    HRESULT (STDMETHODCALLTYPE *GetDevice)(IDirect3DVolumeTexture9 *This, IDirect3DDevice9 **device);
    HRESULT (STDMETHODCALLTYPE *SetPrivateData)(IDirect3DVolumeTexture9 *This, REFGUID guid, const void *data, DWORD
        size, DWORD flags);
    HRESULT (STDMETHODCALLTYPE *GetPrivateData)(IDirect3DVolumeTexture9 *This, REFGUID guid, void *data, DWORD *size);
    HRESULT (STDMETHODCALLTYPE *FreePrivateData)(IDirect3DVolumeTexture9 *This, REFGUID guid);
    DWORD (STDMETHODCALLTYPE *SetPriority)(IDirect3DVolumeTexture9 *This, DWORD priority);
    DWORD (STDMETHODCALLTYPE *GetPriority)(IDirect3DVolumeTexture9 *This);
    void (STDMETHODCALLTYPE *PreLoad)(IDirect3DVolumeTexture9 *This);
    D3DRESOURCETYPE (STDMETHODCALLTYPE *GetType)(IDirect3DVolumeTexture9 *This);
    DWORD (STDMETHODCALLTYPE *SetLOD)(IDirect3DVolumeTexture9 *This, DWORD lod);
    DWORD (STDMETHODCALLTYPE *GetLOD)(IDirect3DVolumeTexture9 *This);
    DWORD (STDMETHODCALLTYPE *GetLevelCount)(IDirect3DVolumeTexture9 *This);
    HRESULT (STDMETHODCALLTYPE *SetAutoGenFilterType)(IDirect3DVolumeTexture9 *This, D3DTEXTUREFILTERTYPE filter);
    D3DTEXTUREFILTERTYPE (STDMETHODCALLTYPE *GetAutoGenFilterType)(IDirect3DVolumeTexture9 *This);
    void (STDMETHODCALLTYPE *GenerateMipSubLevels)(IDirect3DVolumeTexture9 *This);
    HRESULT (STDMETHODCALLTYPE *GetLevelDesc)(IDirect3DVolumeTexture9 *This, UINT level, D3DVOLUME_DESC *desc);
    HRESULT (STDMETHODCALLTYPE *GetVolumeLevel)(IDirect3DVolumeTexture9 *This, UINT level, IDirect3DVolume9 **volume);
    HRESULT (STDMETHODCALLTYPE *LockBox)(IDirect3DVolumeTexture9 *This, UINT level, D3DLOCKED_BOX *locked, const
        D3DBOX *box, DWORD flags);
    HRESULT (STDMETHODCALLTYPE *UnlockBox)(IDirect3DVolumeTexture9 *This, UINT level);
    HRESULT (STDMETHODCALLTYPE *AddDirtyBox)(IDirect3DVolumeTexture9 *This, const D3DBOX *box);
} IDirect3DVolumeTexture9Vtbl;
struct IDirect3DVolumeTexture9 {
    const IDirect3DVolumeTexture9Vtbl *lpVtbl;
};

typedef struct IDirect3DCubeTexture9Vtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDirect3DCubeTexture9 *This, REFIID riid, void **object);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDirect3DCubeTexture9 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDirect3DCubeTexture9 *This);
    HRESULT (STDMETHODCALLTYPE *GetDevice)(IDirect3DCubeTexture9 *This, IDirect3DDevice9 **device);
    HRESULT (STDMETHODCALLTYPE *SetPrivateData)(IDirect3DCubeTexture9 *This, REFGUID guid, const void *data, DWORD
        size, DWORD flags);
    HRESULT (STDMETHODCALLTYPE *GetPrivateData)(IDirect3DCubeTexture9 *This, REFGUID guid, void *data, DWORD *size);
    HRESULT (STDMETHODCALLTYPE *FreePrivateData)(IDirect3DCubeTexture9 *This, REFGUID guid);
    DWORD (STDMETHODCALLTYPE *SetPriority)(IDirect3DCubeTexture9 *This, DWORD priority);
    DWORD (STDMETHODCALLTYPE *GetPriority)(IDirect3DCubeTexture9 *This);
    void (STDMETHODCALLTYPE *PreLoad)(IDirect3DCubeTexture9 *This);
    D3DRESOURCETYPE (STDMETHODCALLTYPE *GetType)(IDirect3DCubeTexture9 *This);
    DWORD (STDMETHODCALLTYPE *SetLOD)(IDirect3DCubeTexture9 *This, DWORD lod);
    DWORD (STDMETHODCALLTYPE *GetLOD)(IDirect3DCubeTexture9 *This);
    DWORD (STDMETHODCALLTYPE *GetLevelCount)(IDirect3DCubeTexture9 *This);
    HRESULT (STDMETHODCALLTYPE *SetAutoGenFilterType)(IDirect3DCubeTexture9 *This, D3DTEXTUREFILTERTYPE filter);
    D3DTEXTUREFILTERTYPE (STDMETHODCALLTYPE *GetAutoGenFilterType)(IDirect3DCubeTexture9 *This);
    void (STDMETHODCALLTYPE *GenerateMipSubLevels)(IDirect3DCubeTexture9 *This);
    HRESULT (STDMETHODCALLTYPE *GetLevelDesc)(IDirect3DCubeTexture9 *This, UINT level, D3DSURFACE_DESC *desc);
    HRESULT (STDMETHODCALLTYPE *GetCubeMapSurface)(IDirect3DCubeTexture9 *This, D3DCUBEMAP_FACES face, UINT level,
        IDirect3DSurface9 **surface);
    HRESULT (STDMETHODCALLTYPE *LockRect)(IDirect3DCubeTexture9 *This, D3DCUBEMAP_FACES face, UINT level,
        D3DLOCKED_RECT *locked, const RECT *rect, DWORD flags);
    HRESULT (STDMETHODCALLTYPE *UnlockRect)(IDirect3DCubeTexture9 *This, D3DCUBEMAP_FACES face, UINT level);
    HRESULT (STDMETHODCALLTYPE *AddDirtyRect)(IDirect3DCubeTexture9 *This, D3DCUBEMAP_FACES face, const RECT *rect);
} IDirect3DCubeTexture9Vtbl;
struct IDirect3DCubeTexture9 {
    const IDirect3DCubeTexture9Vtbl *lpVtbl;
};

typedef struct IDirect3DVertexBuffer9Vtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDirect3DVertexBuffer9 *This, REFIID riid, void **object);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDirect3DVertexBuffer9 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDirect3DVertexBuffer9 *This);
    HRESULT (STDMETHODCALLTYPE *GetDevice)(IDirect3DVertexBuffer9 *This, IDirect3DDevice9 **device);
    HRESULT (STDMETHODCALLTYPE *SetPrivateData)(IDirect3DVertexBuffer9 *This, REFGUID guid, const void *data, DWORD
        size, DWORD flags);
    HRESULT (STDMETHODCALLTYPE *GetPrivateData)(IDirect3DVertexBuffer9 *This, REFGUID guid, void *data, DWORD *size);
    HRESULT (STDMETHODCALLTYPE *FreePrivateData)(IDirect3DVertexBuffer9 *This, REFGUID guid);
    DWORD (STDMETHODCALLTYPE *SetPriority)(IDirect3DVertexBuffer9 *This, DWORD priority);
    DWORD (STDMETHODCALLTYPE *GetPriority)(IDirect3DVertexBuffer9 *This);
    void (STDMETHODCALLTYPE *PreLoad)(IDirect3DVertexBuffer9 *This);
    D3DRESOURCETYPE (STDMETHODCALLTYPE *GetType)(IDirect3DVertexBuffer9 *This);
    HRESULT (STDMETHODCALLTYPE *Lock)(IDirect3DVertexBuffer9 *This, UINT offset, UINT size, void **data, DWORD flags);
    HRESULT (STDMETHODCALLTYPE *Unlock)(IDirect3DVertexBuffer9 *This);
    HRESULT (STDMETHODCALLTYPE *GetDesc)(IDirect3DVertexBuffer9 *This, D3DVERTEXBUFFER_DESC *desc);
} IDirect3DVertexBuffer9Vtbl;
struct IDirect3DVertexBuffer9 {
    const IDirect3DVertexBuffer9Vtbl *lpVtbl;
};

typedef struct IDirect3DIndexBuffer9Vtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDirect3DIndexBuffer9 *This, REFIID riid, void **object);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDirect3DIndexBuffer9 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDirect3DIndexBuffer9 *This);
    HRESULT (STDMETHODCALLTYPE *GetDevice)(IDirect3DIndexBuffer9 *This, IDirect3DDevice9 **device);
    HRESULT (STDMETHODCALLTYPE *SetPrivateData)(IDirect3DIndexBuffer9 *This, REFGUID guid, const void *data, DWORD
        size, DWORD flags);
    HRESULT (STDMETHODCALLTYPE *GetPrivateData)(IDirect3DIndexBuffer9 *This, REFGUID guid, void *data, DWORD *size);
    HRESULT (STDMETHODCALLTYPE *FreePrivateData)(IDirect3DIndexBuffer9 *This, REFGUID guid);
    DWORD (STDMETHODCALLTYPE *SetPriority)(IDirect3DIndexBuffer9 *This, DWORD priority);
    DWORD (STDMETHODCALLTYPE *GetPriority)(IDirect3DIndexBuffer9 *This);
    void (STDMETHODCALLTYPE *PreLoad)(IDirect3DIndexBuffer9 *This);
    D3DRESOURCETYPE (STDMETHODCALLTYPE *GetType)(IDirect3DIndexBuffer9 *This);
    HRESULT (STDMETHODCALLTYPE *Lock)(IDirect3DIndexBuffer9 *This, UINT offset, UINT size, void **data, DWORD flags);
    HRESULT (STDMETHODCALLTYPE *Unlock)(IDirect3DIndexBuffer9 *This);
    HRESULT (STDMETHODCALLTYPE *GetDesc)(IDirect3DIndexBuffer9 *This, D3DINDEXBUFFER_DESC *desc);
} IDirect3DIndexBuffer9Vtbl;
struct IDirect3DIndexBuffer9 {
    const IDirect3DIndexBuffer9Vtbl *lpVtbl;
};

typedef struct IDirect3DSurface9Vtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDirect3DSurface9 *This, REFIID riid, void **object);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDirect3DSurface9 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDirect3DSurface9 *This);
    HRESULT (STDMETHODCALLTYPE *GetDevice)(IDirect3DSurface9 *This, IDirect3DDevice9 **device);
    HRESULT (STDMETHODCALLTYPE *SetPrivateData)(IDirect3DSurface9 *This, REFGUID guid, const void *data, DWORD size,
        DWORD flags);
    HRESULT (STDMETHODCALLTYPE *GetPrivateData)(IDirect3DSurface9 *This, REFGUID guid, void *data, DWORD *size);
    HRESULT (STDMETHODCALLTYPE *FreePrivateData)(IDirect3DSurface9 *This, REFGUID guid);
    DWORD (STDMETHODCALLTYPE *SetPriority)(IDirect3DSurface9 *This, DWORD priority);
    DWORD (STDMETHODCALLTYPE *GetPriority)(IDirect3DSurface9 *This);
    void (STDMETHODCALLTYPE *PreLoad)(IDirect3DSurface9 *This);
    D3DRESOURCETYPE (STDMETHODCALLTYPE *GetType)(IDirect3DSurface9 *This);
    HRESULT (STDMETHODCALLTYPE *GetContainer)(IDirect3DSurface9 *This, REFIID riid, void **container);
    HRESULT (STDMETHODCALLTYPE *GetDesc)(IDirect3DSurface9 *This, D3DSURFACE_DESC *desc);
    HRESULT (STDMETHODCALLTYPE *LockRect)(IDirect3DSurface9 *This, D3DLOCKED_RECT *locked, const RECT *rect, DWORD
        flags);
    HRESULT (STDMETHODCALLTYPE *UnlockRect)(IDirect3DSurface9 *This);
    HRESULT (STDMETHODCALLTYPE *GetDC)(IDirect3DSurface9 *This, HDC *dc);
    HRESULT (STDMETHODCALLTYPE *ReleaseDC)(IDirect3DSurface9 *This, HDC dc);
} IDirect3DSurface9Vtbl;
struct IDirect3DSurface9 {
    const IDirect3DSurface9Vtbl *lpVtbl;
};

typedef struct IDirect3DVolume9Vtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDirect3DVolume9 *This, REFIID riid, void **object);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDirect3DVolume9 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDirect3DVolume9 *This);
    HRESULT (STDMETHODCALLTYPE *GetDevice)(IDirect3DVolume9 *This, IDirect3DDevice9 **device);
    HRESULT (STDMETHODCALLTYPE *SetPrivateData)(IDirect3DVolume9 *This, REFGUID guid, const void *data, DWORD size,
        DWORD flags);
    HRESULT (STDMETHODCALLTYPE *GetPrivateData)(IDirect3DVolume9 *This, REFGUID guid, void *data, DWORD *size);
    HRESULT (STDMETHODCALLTYPE *FreePrivateData)(IDirect3DVolume9 *This, REFGUID guid);
    HRESULT (STDMETHODCALLTYPE *GetContainer)(IDirect3DVolume9 *This, REFIID riid, void **container);
    HRESULT (STDMETHODCALLTYPE *GetDesc)(IDirect3DVolume9 *This, D3DVOLUME_DESC *desc);
    HRESULT (STDMETHODCALLTYPE *LockBox)(IDirect3DVolume9 *This, D3DLOCKED_BOX *locked, const D3DBOX *box, DWORD
        flags);
    HRESULT (STDMETHODCALLTYPE *UnlockBox)(IDirect3DVolume9 *This);
} IDirect3DVolume9Vtbl;
struct IDirect3DVolume9 {
    const IDirect3DVolume9Vtbl *lpVtbl;
};

typedef struct IDirect3DQuery9Vtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDirect3DQuery9 *This, REFIID riid, void **object);
    ULONG (STDMETHODCALLTYPE *AddRef)(IDirect3DQuery9 *This);
    ULONG (STDMETHODCALLTYPE *Release)(IDirect3DQuery9 *This);
    HRESULT (STDMETHODCALLTYPE *GetDevice)(IDirect3DQuery9 *This, IDirect3DDevice9 **device);
    D3DQUERYTYPE (STDMETHODCALLTYPE *GetType)(IDirect3DQuery9 *This);
    DWORD (STDMETHODCALLTYPE *GetDataSize)(IDirect3DQuery9 *This);
    HRESULT (STDMETHODCALLTYPE *Issue)(IDirect3DQuery9 *This, DWORD flags);
    HRESULT (STDMETHODCALLTYPE *GetData)(IDirect3DQuery9 *This, void *data, DWORD size, DWORD flags);
} IDirect3DQuery9Vtbl;
struct IDirect3DQuery9 {
    const IDirect3DQuery9Vtbl *lpVtbl;
};

#endif
