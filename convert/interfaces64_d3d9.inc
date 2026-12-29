// Written by interfaces64.py.
namespace {
template <> const Interface64 *interface64<IDirect3D9>();
template <> const Interface64 *interface64<IDirect3D9Ex>();
template <> const Interface64 *interface64<IDirect3DDevice9>();
template <> const Interface64 *interface64<IDirect3DDevice9Ex>();
template <> const Interface64 *interface64<IDirect3DStateBlock9>();
template <> const Interface64 *interface64<IDirect3DSwapChain9>();
template <> const Interface64 *interface64<IDirect3DSwapChain9Ex>();
template <> const Interface64 *interface64<IDirect3DResource9>();
template <> const Interface64 *interface64<IDirect3DVertexDeclaration9>();
template <> const Interface64 *interface64<IDirect3DVertexShader9>();
template <> const Interface64 *interface64<IDirect3DPixelShader9>();
template <> const Interface64 *interface64<IDirect3DBaseTexture9>();
template <> const Interface64 *interface64<IDirect3DTexture9>();
template <> const Interface64 *interface64<IDirect3DVolumeTexture9>();
template <> const Interface64 *interface64<IDirect3DCubeTexture9>();
template <> const Interface64 *interface64<IDirect3DVertexBuffer9>();
template <> const Interface64 *interface64<IDirect3DIndexBuffer9>();
template <> const Interface64 *interface64<IDirect3DSurface9>();
template <> const Interface64 *interface64<IDirect3DVolume9>();
template <> const Interface64 *interface64<IDirect3DQuery9>();
template <> const Interface64 *interface64<ID3DXBuffer>();
const GUID id64_IDirect3D9 = {0x81bdcbca, 0x64d4, 0x426d, {0xae, 0x8d, 0xad, 0x01, 0x47, 0xf4, 0x27, 0x5c}};
INTERFACE64(IDirect3D9, &id64_IDirect3D9,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirect3D9, RegisterSoftwareDevice),
    METHOD64(IDirect3D9, GetAdapterCount), METHOD64(IDirect3D9, GetAdapterIdentifier), METHOD64(IDirect3D9, GetAdapterModeCount),
    METHOD64(IDirect3D9, EnumAdapterModes), METHOD64(IDirect3D9, GetAdapterDisplayMode), METHOD64(IDirect3D9, CheckDeviceType),
    METHOD64(IDirect3D9, CheckDeviceFormat), METHOD64(IDirect3D9, CheckDeviceMultiSampleType), METHOD64(IDirect3D9, CheckDepthStencilMatch),
    METHOD64(IDirect3D9, CheckDeviceFormatConversion), METHOD64(IDirect3D9, GetDeviceCaps), METHOD64(IDirect3D9, GetAdapterMonitor),
    METHOD64(IDirect3D9, CreateDevice))
const GUID id64_IDirect3D9Ex = {0x02177241, 0x69fc, 0x400c, {0x8f, 0xf1, 0x93, 0xa4, 0x4d, 0xf6, 0x86, 0x1d}};
INTERFACE64(IDirect3D9Ex, &id64_IDirect3D9Ex,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirect3D9, RegisterSoftwareDevice),
    METHOD64(IDirect3D9, GetAdapterCount), METHOD64(IDirect3D9, GetAdapterIdentifier), METHOD64(IDirect3D9, GetAdapterModeCount),
    METHOD64(IDirect3D9, EnumAdapterModes), METHOD64(IDirect3D9, GetAdapterDisplayMode), METHOD64(IDirect3D9, CheckDeviceType),
    METHOD64(IDirect3D9, CheckDeviceFormat), METHOD64(IDirect3D9, CheckDeviceMultiSampleType), METHOD64(IDirect3D9, CheckDepthStencilMatch),
    METHOD64(IDirect3D9, CheckDeviceFormatConversion), METHOD64(IDirect3D9, GetDeviceCaps), METHOD64(IDirect3D9, GetAdapterMonitor),
    METHOD64(IDirect3D9, CreateDevice), METHOD64(IDirect3D9Ex, GetAdapterModeCountEx), METHOD64(IDirect3D9Ex, EnumAdapterModesEx),
    METHOD64(IDirect3D9Ex, GetAdapterDisplayModeEx), METHOD64(IDirect3D9Ex, CreateDeviceEx), METHOD64(IDirect3D9Ex, GetAdapterLUID))
const GUID id64_IDirect3DDevice9 = {0xd0223b96, 0xbf7a, 0x43fd, {0x92, 0xbd, 0xa4, 0x3b, 0x0d, 0x82, 0xb9, 0xeb}};
INTERFACE64(IDirect3DDevice9, &id64_IDirect3DDevice9,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirect3DDevice9, TestCooperativeLevel),
    METHOD64(IDirect3DDevice9, GetAvailableTextureMem), METHOD64(IDirect3DDevice9, EvictManagedResources), METHOD64(IDirect3DDevice9, GetDirect3D),
    METHOD64(IDirect3DDevice9, GetDeviceCaps), METHOD64(IDirect3DDevice9, GetDisplayMode), METHOD64(IDirect3DDevice9, GetCreationParameters),
    METHOD64(IDirect3DDevice9, SetCursorProperties), METHOD64(IDirect3DDevice9, SetCursorPosition), METHOD64(IDirect3DDevice9, ShowCursor),
    METHOD64(IDirect3DDevice9, CreateAdditionalSwapChain), METHOD64(IDirect3DDevice9, GetSwapChain), METHOD64(IDirect3DDevice9, GetNumberOfSwapChains),
    METHOD64(IDirect3DDevice9, Reset), METHOD64(IDirect3DDevice9, Present), METHOD64(IDirect3DDevice9, GetBackBuffer),
    METHOD64(IDirect3DDevice9, GetRasterStatus), METHOD64(IDirect3DDevice9, SetDialogBoxMode), METHOD64(IDirect3DDevice9, SetGammaRamp),
    METHOD64(IDirect3DDevice9, GetGammaRamp), METHOD64(IDirect3DDevice9, CreateTexture), METHOD64(IDirect3DDevice9, CreateVolumeTexture),
    METHOD64(IDirect3DDevice9, CreateCubeTexture), METHOD64(IDirect3DDevice9, CreateVertexBuffer), METHOD64(IDirect3DDevice9, CreateIndexBuffer),
    METHOD64(IDirect3DDevice9, CreateRenderTarget), METHOD64(IDirect3DDevice9, CreateDepthStencilSurface), METHOD64(IDirect3DDevice9, UpdateSurface),
    METHOD64(IDirect3DDevice9, UpdateTexture), METHOD64(IDirect3DDevice9, GetRenderTargetData), METHOD64(IDirect3DDevice9, GetFrontBufferData),
    METHOD64(IDirect3DDevice9, StretchRect), METHOD64(IDirect3DDevice9, ColorFill), METHOD64(IDirect3DDevice9, CreateOffscreenPlainSurface),
    METHOD64(IDirect3DDevice9, SetRenderTarget), METHOD64(IDirect3DDevice9, GetRenderTarget), METHOD64(IDirect3DDevice9, SetDepthStencilSurface),
    METHOD64(IDirect3DDevice9, GetDepthStencilSurface), METHOD64(IDirect3DDevice9, BeginScene), METHOD64(IDirect3DDevice9, EndScene),
    METHOD64(IDirect3DDevice9, Clear), METHOD64(IDirect3DDevice9, SetTransform), METHOD64(IDirect3DDevice9, GetTransform),
    METHOD64(IDirect3DDevice9, MultiplyTransform), METHOD64(IDirect3DDevice9, SetViewport), METHOD64(IDirect3DDevice9, GetViewport),
    METHOD64(IDirect3DDevice9, SetMaterial), METHOD64(IDirect3DDevice9, GetMaterial), METHOD64(IDirect3DDevice9, SetLight),
    METHOD64(IDirect3DDevice9, GetLight), METHOD64(IDirect3DDevice9, LightEnable), METHOD64(IDirect3DDevice9, GetLightEnable),
    METHOD64(IDirect3DDevice9, SetClipPlane), METHOD64(IDirect3DDevice9, GetClipPlane), METHOD64(IDirect3DDevice9, SetRenderState),
    METHOD64(IDirect3DDevice9, GetRenderState), METHOD64(IDirect3DDevice9, CreateStateBlock), METHOD64(IDirect3DDevice9, BeginStateBlock),
    METHOD64(IDirect3DDevice9, EndStateBlock), METHOD64(IDirect3DDevice9, SetClipStatus), METHOD64(IDirect3DDevice9, GetClipStatus),
    METHOD64(IDirect3DDevice9, GetTexture), METHOD64(IDirect3DDevice9, SetTexture), METHOD64(IDirect3DDevice9, GetTextureStageState),
    METHOD64(IDirect3DDevice9, SetTextureStageState), METHOD64(IDirect3DDevice9, GetSamplerState), METHOD64(IDirect3DDevice9, SetSamplerState),
    METHOD64(IDirect3DDevice9, ValidateDevice), METHOD64(IDirect3DDevice9, SetPaletteEntries), METHOD64(IDirect3DDevice9, GetPaletteEntries),
    METHOD64(IDirect3DDevice9, SetCurrentTexturePalette), METHOD64(IDirect3DDevice9, GetCurrentTexturePalette), METHOD64(IDirect3DDevice9, SetScissorRect),
    METHOD64(IDirect3DDevice9, GetScissorRect), METHOD64(IDirect3DDevice9, SetSoftwareVertexProcessing),
    METHOD64(IDirect3DDevice9, GetSoftwareVertexProcessing), METHOD64(IDirect3DDevice9, SetNPatchMode), METHOD64(IDirect3DDevice9, GetNPatchMode),
    METHOD64(IDirect3DDevice9, DrawPrimitive), METHOD64(IDirect3DDevice9, DrawIndexedPrimitive), METHOD64(IDirect3DDevice9, DrawPrimitiveUP),
    METHOD64(IDirect3DDevice9, DrawIndexedPrimitiveUP), METHOD64(IDirect3DDevice9, ProcessVertices), METHOD64(IDirect3DDevice9, CreateVertexDeclaration),
    METHOD64(IDirect3DDevice9, SetVertexDeclaration), METHOD64(IDirect3DDevice9, GetVertexDeclaration), METHOD64(IDirect3DDevice9, SetFVF),
    METHOD64(IDirect3DDevice9, GetFVF), METHOD64(IDirect3DDevice9, CreateVertexShader), METHOD64(IDirect3DDevice9, SetVertexShader),
    METHOD64(IDirect3DDevice9, GetVertexShader), METHOD64(IDirect3DDevice9, SetVertexShaderConstantF), METHOD64(IDirect3DDevice9, GetVertexShaderConstantF),
    METHOD64(IDirect3DDevice9, SetVertexShaderConstantI), METHOD64(IDirect3DDevice9, GetVertexShaderConstantI),
    METHOD64(IDirect3DDevice9, SetVertexShaderConstantB), METHOD64(IDirect3DDevice9, GetVertexShaderConstantB), METHOD64(IDirect3DDevice9, SetStreamSource),
    METHOD64(IDirect3DDevice9, GetStreamSource), METHOD64(IDirect3DDevice9, SetStreamSourceFreq), METHOD64(IDirect3DDevice9, GetStreamSourceFreq),
    METHOD64(IDirect3DDevice9, SetIndices), METHOD64(IDirect3DDevice9, GetIndices), METHOD64(IDirect3DDevice9, CreatePixelShader),
    METHOD64(IDirect3DDevice9, SetPixelShader), METHOD64(IDirect3DDevice9, GetPixelShader), METHOD64(IDirect3DDevice9, SetPixelShaderConstantF),
    METHOD64(IDirect3DDevice9, GetPixelShaderConstantF), METHOD64(IDirect3DDevice9, SetPixelShaderConstantI),
    METHOD64(IDirect3DDevice9, GetPixelShaderConstantI), METHOD64(IDirect3DDevice9, SetPixelShaderConstantB),
    METHOD64(IDirect3DDevice9, GetPixelShaderConstantB), METHOD64(IDirect3DDevice9, DrawRectPatch), METHOD64(IDirect3DDevice9, DrawTriPatch),
    METHOD64(IDirect3DDevice9, DeletePatch), METHOD64(IDirect3DDevice9, CreateQuery))
const GUID id64_IDirect3DDevice9Ex = {0xb18b10ce, 0x2649, 0x405a, {0x87, 0x0f, 0x95, 0xf7, 0x77, 0xd4, 0x31, 0x3a}};
INTERFACE64(IDirect3DDevice9Ex, &id64_IDirect3DDevice9Ex,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirect3DDevice9, TestCooperativeLevel),
    METHOD64(IDirect3DDevice9, GetAvailableTextureMem), METHOD64(IDirect3DDevice9, EvictManagedResources), METHOD64(IDirect3DDevice9, GetDirect3D),
    METHOD64(IDirect3DDevice9, GetDeviceCaps), METHOD64(IDirect3DDevice9, GetDisplayMode), METHOD64(IDirect3DDevice9, GetCreationParameters),
    METHOD64(IDirect3DDevice9, SetCursorProperties), METHOD64(IDirect3DDevice9, SetCursorPosition), METHOD64(IDirect3DDevice9, ShowCursor),
    METHOD64(IDirect3DDevice9, CreateAdditionalSwapChain), METHOD64(IDirect3DDevice9, GetSwapChain), METHOD64(IDirect3DDevice9, GetNumberOfSwapChains),
    METHOD64(IDirect3DDevice9, Reset), METHOD64(IDirect3DDevice9, Present), METHOD64(IDirect3DDevice9, GetBackBuffer),
    METHOD64(IDirect3DDevice9, GetRasterStatus), METHOD64(IDirect3DDevice9, SetDialogBoxMode), METHOD64(IDirect3DDevice9, SetGammaRamp),
    METHOD64(IDirect3DDevice9, GetGammaRamp), METHOD64(IDirect3DDevice9, CreateTexture), METHOD64(IDirect3DDevice9, CreateVolumeTexture),
    METHOD64(IDirect3DDevice9, CreateCubeTexture), METHOD64(IDirect3DDevice9, CreateVertexBuffer), METHOD64(IDirect3DDevice9, CreateIndexBuffer),
    METHOD64(IDirect3DDevice9, CreateRenderTarget), METHOD64(IDirect3DDevice9, CreateDepthStencilSurface), METHOD64(IDirect3DDevice9, UpdateSurface),
    METHOD64(IDirect3DDevice9, UpdateTexture), METHOD64(IDirect3DDevice9, GetRenderTargetData), METHOD64(IDirect3DDevice9, GetFrontBufferData),
    METHOD64(IDirect3DDevice9, StretchRect), METHOD64(IDirect3DDevice9, ColorFill), METHOD64(IDirect3DDevice9, CreateOffscreenPlainSurface),
    METHOD64(IDirect3DDevice9, SetRenderTarget), METHOD64(IDirect3DDevice9, GetRenderTarget), METHOD64(IDirect3DDevice9, SetDepthStencilSurface),
    METHOD64(IDirect3DDevice9, GetDepthStencilSurface), METHOD64(IDirect3DDevice9, BeginScene), METHOD64(IDirect3DDevice9, EndScene),
    METHOD64(IDirect3DDevice9, Clear), METHOD64(IDirect3DDevice9, SetTransform), METHOD64(IDirect3DDevice9, GetTransform),
    METHOD64(IDirect3DDevice9, MultiplyTransform), METHOD64(IDirect3DDevice9, SetViewport), METHOD64(IDirect3DDevice9, GetViewport),
    METHOD64(IDirect3DDevice9, SetMaterial), METHOD64(IDirect3DDevice9, GetMaterial), METHOD64(IDirect3DDevice9, SetLight),
    METHOD64(IDirect3DDevice9, GetLight), METHOD64(IDirect3DDevice9, LightEnable), METHOD64(IDirect3DDevice9, GetLightEnable),
    METHOD64(IDirect3DDevice9, SetClipPlane), METHOD64(IDirect3DDevice9, GetClipPlane), METHOD64(IDirect3DDevice9, SetRenderState),
    METHOD64(IDirect3DDevice9, GetRenderState), METHOD64(IDirect3DDevice9, CreateStateBlock), METHOD64(IDirect3DDevice9, BeginStateBlock),
    METHOD64(IDirect3DDevice9, EndStateBlock), METHOD64(IDirect3DDevice9, SetClipStatus), METHOD64(IDirect3DDevice9, GetClipStatus),
    METHOD64(IDirect3DDevice9, GetTexture), METHOD64(IDirect3DDevice9, SetTexture), METHOD64(IDirect3DDevice9, GetTextureStageState),
    METHOD64(IDirect3DDevice9, SetTextureStageState), METHOD64(IDirect3DDevice9, GetSamplerState), METHOD64(IDirect3DDevice9, SetSamplerState),
    METHOD64(IDirect3DDevice9, ValidateDevice), METHOD64(IDirect3DDevice9, SetPaletteEntries), METHOD64(IDirect3DDevice9, GetPaletteEntries),
    METHOD64(IDirect3DDevice9, SetCurrentTexturePalette), METHOD64(IDirect3DDevice9, GetCurrentTexturePalette), METHOD64(IDirect3DDevice9, SetScissorRect),
    METHOD64(IDirect3DDevice9, GetScissorRect), METHOD64(IDirect3DDevice9, SetSoftwareVertexProcessing),
    METHOD64(IDirect3DDevice9, GetSoftwareVertexProcessing), METHOD64(IDirect3DDevice9, SetNPatchMode), METHOD64(IDirect3DDevice9, GetNPatchMode),
    METHOD64(IDirect3DDevice9, DrawPrimitive), METHOD64(IDirect3DDevice9, DrawIndexedPrimitive), METHOD64(IDirect3DDevice9, DrawPrimitiveUP),
    METHOD64(IDirect3DDevice9, DrawIndexedPrimitiveUP), METHOD64(IDirect3DDevice9, ProcessVertices), METHOD64(IDirect3DDevice9, CreateVertexDeclaration),
    METHOD64(IDirect3DDevice9, SetVertexDeclaration), METHOD64(IDirect3DDevice9, GetVertexDeclaration), METHOD64(IDirect3DDevice9, SetFVF),
    METHOD64(IDirect3DDevice9, GetFVF), METHOD64(IDirect3DDevice9, CreateVertexShader), METHOD64(IDirect3DDevice9, SetVertexShader),
    METHOD64(IDirect3DDevice9, GetVertexShader), METHOD64(IDirect3DDevice9, SetVertexShaderConstantF), METHOD64(IDirect3DDevice9, GetVertexShaderConstantF),
    METHOD64(IDirect3DDevice9, SetVertexShaderConstantI), METHOD64(IDirect3DDevice9, GetVertexShaderConstantI),
    METHOD64(IDirect3DDevice9, SetVertexShaderConstantB), METHOD64(IDirect3DDevice9, GetVertexShaderConstantB), METHOD64(IDirect3DDevice9, SetStreamSource),
    METHOD64(IDirect3DDevice9, GetStreamSource), METHOD64(IDirect3DDevice9, SetStreamSourceFreq), METHOD64(IDirect3DDevice9, GetStreamSourceFreq),
    METHOD64(IDirect3DDevice9, SetIndices), METHOD64(IDirect3DDevice9, GetIndices), METHOD64(IDirect3DDevice9, CreatePixelShader),
    METHOD64(IDirect3DDevice9, SetPixelShader), METHOD64(IDirect3DDevice9, GetPixelShader), METHOD64(IDirect3DDevice9, SetPixelShaderConstantF),
    METHOD64(IDirect3DDevice9, GetPixelShaderConstantF), METHOD64(IDirect3DDevice9, SetPixelShaderConstantI),
    METHOD64(IDirect3DDevice9, GetPixelShaderConstantI), METHOD64(IDirect3DDevice9, SetPixelShaderConstantB),
    METHOD64(IDirect3DDevice9, GetPixelShaderConstantB), METHOD64(IDirect3DDevice9, DrawRectPatch), METHOD64(IDirect3DDevice9, DrawTriPatch),
    METHOD64(IDirect3DDevice9, DeletePatch), METHOD64(IDirect3DDevice9, CreateQuery), METHOD64(IDirect3DDevice9Ex, SetConvolutionMonoKernel),
    METHOD64(IDirect3DDevice9Ex, ComposeRects), METHOD64(IDirect3DDevice9Ex, PresentEx), METHOD64(IDirect3DDevice9Ex, GetGPUThreadPriority),
    METHOD64(IDirect3DDevice9Ex, SetGPUThreadPriority), METHOD64(IDirect3DDevice9Ex, WaitForVBlank), METHOD64(IDirect3DDevice9Ex, CheckResourceResidency),
    METHOD64(IDirect3DDevice9Ex, SetMaximumFrameLatency), METHOD64(IDirect3DDevice9Ex, GetMaximumFrameLatency), METHOD64(IDirect3DDevice9Ex, CheckDeviceState),
    METHOD64(IDirect3DDevice9Ex, CreateRenderTargetEx), METHOD64(IDirect3DDevice9Ex, CreateOffscreenPlainSurfaceEx),
    METHOD64(IDirect3DDevice9Ex, CreateDepthStencilSurfaceEx), METHOD64(IDirect3DDevice9Ex, ResetEx), METHOD64(IDirect3DDevice9Ex, GetDisplayModeEx))
const GUID id64_IDirect3DStateBlock9 = {0xb07c4fe5, 0x310d, 0x4ba8, {0xa2, 0x3c, 0x4f, 0x0f, 0x20, 0x6f, 0x21, 0x8b}};
INTERFACE64(IDirect3DStateBlock9, &id64_IDirect3DStateBlock9,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirect3DStateBlock9, GetDevice),
    METHOD64(IDirect3DStateBlock9, Capture), METHOD64(IDirect3DStateBlock9, Apply))
const GUID id64_IDirect3DSwapChain9 = {0x794950f2, 0xadfc, 0x458a, {0x90, 0x5e, 0x10, 0xa1, 0x0b, 0x0b, 0x50, 0x3b}};
INTERFACE64(IDirect3DSwapChain9, &id64_IDirect3DSwapChain9,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirect3DSwapChain9, Present),
    METHOD64(IDirect3DSwapChain9, GetFrontBufferData), METHOD64(IDirect3DSwapChain9, GetBackBuffer), METHOD64(IDirect3DSwapChain9, GetRasterStatus),
    METHOD64(IDirect3DSwapChain9, GetDisplayMode), METHOD64(IDirect3DSwapChain9, GetDevice), METHOD64(IDirect3DSwapChain9, GetPresentParameters))
const GUID id64_IDirect3DSwapChain9Ex = {0x91886caf, 0x1c3d, 0x4d2e, {0xa0, 0xab, 0x3e, 0x4c, 0x7d, 0x8d, 0x33, 0x03}};
INTERFACE64(IDirect3DSwapChain9Ex, &id64_IDirect3DSwapChain9Ex,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirect3DSwapChain9, Present),
    METHOD64(IDirect3DSwapChain9, GetFrontBufferData), METHOD64(IDirect3DSwapChain9, GetBackBuffer), METHOD64(IDirect3DSwapChain9, GetRasterStatus),
    METHOD64(IDirect3DSwapChain9, GetDisplayMode), METHOD64(IDirect3DSwapChain9, GetDevice), METHOD64(IDirect3DSwapChain9, GetPresentParameters),
    METHOD64(IDirect3DSwapChain9Ex, GetLastPresentCount), METHOD64(IDirect3DSwapChain9Ex, GetPresentStats), METHOD64(IDirect3DSwapChain9Ex, GetDisplayModeEx))
const GUID id64_IDirect3DResource9 = {0x05eec05d, 0x8f7d, 0x4362, {0xb9, 0x99, 0xd1, 0xba, 0xf3, 0x57, 0xc7, 0x04}};
INTERFACE64(IDirect3DResource9, &id64_IDirect3DResource9,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirect3DResource9, GetDevice),
    METHOD64(IDirect3DResource9, SetPrivateData), METHOD64(IDirect3DResource9, GetPrivateData), METHOD64(IDirect3DResource9, FreePrivateData),
    METHOD64(IDirect3DResource9, SetPriority), METHOD64(IDirect3DResource9, GetPriority), METHOD64(IDirect3DResource9, PreLoad),
    METHOD64(IDirect3DResource9, GetType))
const GUID id64_IDirect3DVertexDeclaration9 = {0xdd13c59c, 0x36fa, 0x4098, {0xa8, 0xfb, 0xc7, 0xed, 0x39, 0xdc, 0x85, 0x46}};
INTERFACE64(IDirect3DVertexDeclaration9, &id64_IDirect3DVertexDeclaration9,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirect3DVertexDeclaration9, GetDevice),
    METHOD64(IDirect3DVertexDeclaration9, GetDeclaration))
const GUID id64_IDirect3DVertexShader9 = {0xefc5557e, 0x6265, 0x4613, {0x8a, 0x94, 0x43, 0x85, 0x78, 0x89, 0xeb, 0x36}};
INTERFACE64(IDirect3DVertexShader9, &id64_IDirect3DVertexShader9,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirect3DVertexShader9, GetDevice),
    METHOD64(IDirect3DVertexShader9, GetFunction))
const GUID id64_IDirect3DPixelShader9 = {0x6d3bdbdc, 0x5b02, 0x4415, {0xb8, 0x52, 0xce, 0x5e, 0x8b, 0xcc, 0xb2, 0x89}};
INTERFACE64(IDirect3DPixelShader9, &id64_IDirect3DPixelShader9,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirect3DPixelShader9, GetDevice),
    METHOD64(IDirect3DPixelShader9, GetFunction))
const GUID id64_IDirect3DBaseTexture9 = {0x580ca87e, 0x1d3c, 0x4d54, {0x99, 0x1d, 0xb7, 0xd3, 0xe3, 0xc2, 0x98, 0xce}};
INTERFACE64(IDirect3DBaseTexture9, &id64_IDirect3DBaseTexture9,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirect3DResource9, GetDevice),
    METHOD64(IDirect3DResource9, SetPrivateData), METHOD64(IDirect3DResource9, GetPrivateData), METHOD64(IDirect3DResource9, FreePrivateData),
    METHOD64(IDirect3DResource9, SetPriority), METHOD64(IDirect3DResource9, GetPriority), METHOD64(IDirect3DResource9, PreLoad),
    METHOD64(IDirect3DResource9, GetType), METHOD64(IDirect3DBaseTexture9, SetLOD), METHOD64(IDirect3DBaseTexture9, GetLOD),
    METHOD64(IDirect3DBaseTexture9, GetLevelCount), METHOD64(IDirect3DBaseTexture9, SetAutoGenFilterType),
    METHOD64(IDirect3DBaseTexture9, GetAutoGenFilterType), METHOD64(IDirect3DBaseTexture9, GenerateMipSubLevels))
const GUID id64_IDirect3DTexture9 = {0x85c31227, 0x3de5, 0x4f00, {0x9b, 0x3a, 0xf1, 0x1a, 0xc3, 0x8c, 0x18, 0xb5}};
INTERFACE64(IDirect3DTexture9, &id64_IDirect3DTexture9,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirect3DResource9, GetDevice),
    METHOD64(IDirect3DResource9, SetPrivateData), METHOD64(IDirect3DResource9, GetPrivateData), METHOD64(IDirect3DResource9, FreePrivateData),
    METHOD64(IDirect3DResource9, SetPriority), METHOD64(IDirect3DResource9, GetPriority), METHOD64(IDirect3DResource9, PreLoad),
    METHOD64(IDirect3DResource9, GetType), METHOD64(IDirect3DBaseTexture9, SetLOD), METHOD64(IDirect3DBaseTexture9, GetLOD),
    METHOD64(IDirect3DBaseTexture9, GetLevelCount), METHOD64(IDirect3DBaseTexture9, SetAutoGenFilterType),
    METHOD64(IDirect3DBaseTexture9, GetAutoGenFilterType), METHOD64(IDirect3DBaseTexture9, GenerateMipSubLevels), METHOD64(IDirect3DTexture9, GetLevelDesc),
    METHOD64(IDirect3DTexture9, GetSurfaceLevel), METHOD64(IDirect3DTexture9, LockRect), METHOD64(IDirect3DTexture9, UnlockRect),
    METHOD64(IDirect3DTexture9, AddDirtyRect))
const GUID id64_IDirect3DVolumeTexture9 = {0x2518526c, 0xe789, 0x4111, {0xa7, 0xb9, 0x47, 0xef, 0x32, 0x8d, 0x13, 0xe6}};
INTERFACE64(IDirect3DVolumeTexture9, &id64_IDirect3DVolumeTexture9,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirect3DResource9, GetDevice),
    METHOD64(IDirect3DResource9, SetPrivateData), METHOD64(IDirect3DResource9, GetPrivateData), METHOD64(IDirect3DResource9, FreePrivateData),
    METHOD64(IDirect3DResource9, SetPriority), METHOD64(IDirect3DResource9, GetPriority), METHOD64(IDirect3DResource9, PreLoad),
    METHOD64(IDirect3DResource9, GetType), METHOD64(IDirect3DBaseTexture9, SetLOD), METHOD64(IDirect3DBaseTexture9, GetLOD),
    METHOD64(IDirect3DBaseTexture9, GetLevelCount), METHOD64(IDirect3DBaseTexture9, SetAutoGenFilterType),
    METHOD64(IDirect3DBaseTexture9, GetAutoGenFilterType), METHOD64(IDirect3DBaseTexture9, GenerateMipSubLevels),
    METHOD64(IDirect3DVolumeTexture9, GetLevelDesc), METHOD64(IDirect3DVolumeTexture9, GetVolumeLevel), METHOD64(IDirect3DVolumeTexture9, LockBox),
    METHOD64(IDirect3DVolumeTexture9, UnlockBox), METHOD64(IDirect3DVolumeTexture9, AddDirtyBox))
const GUID id64_IDirect3DCubeTexture9 = {0xfff32f81, 0xd953, 0x473a, {0x92, 0x23, 0x93, 0xd6, 0x52, 0xab, 0xa9, 0x3f}};
INTERFACE64(IDirect3DCubeTexture9, &id64_IDirect3DCubeTexture9,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirect3DResource9, GetDevice),
    METHOD64(IDirect3DResource9, SetPrivateData), METHOD64(IDirect3DResource9, GetPrivateData), METHOD64(IDirect3DResource9, FreePrivateData),
    METHOD64(IDirect3DResource9, SetPriority), METHOD64(IDirect3DResource9, GetPriority), METHOD64(IDirect3DResource9, PreLoad),
    METHOD64(IDirect3DResource9, GetType), METHOD64(IDirect3DBaseTexture9, SetLOD), METHOD64(IDirect3DBaseTexture9, GetLOD),
    METHOD64(IDirect3DBaseTexture9, GetLevelCount), METHOD64(IDirect3DBaseTexture9, SetAutoGenFilterType),
    METHOD64(IDirect3DBaseTexture9, GetAutoGenFilterType), METHOD64(IDirect3DBaseTexture9, GenerateMipSubLevels), METHOD64(IDirect3DCubeTexture9, GetLevelDesc),
    METHOD64(IDirect3DCubeTexture9, GetCubeMapSurface), METHOD64(IDirect3DCubeTexture9, LockRect), METHOD64(IDirect3DCubeTexture9, UnlockRect),
    METHOD64(IDirect3DCubeTexture9, AddDirtyRect))
const GUID id64_IDirect3DVertexBuffer9 = {0xb64bb1b5, 0xfd70, 0x4df6, {0xbf, 0x91, 0x19, 0xd0, 0xa1, 0x24, 0x55, 0xe3}};
INTERFACE64(IDirect3DVertexBuffer9, &id64_IDirect3DVertexBuffer9,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirect3DResource9, GetDevice),
    METHOD64(IDirect3DResource9, SetPrivateData), METHOD64(IDirect3DResource9, GetPrivateData), METHOD64(IDirect3DResource9, FreePrivateData),
    METHOD64(IDirect3DResource9, SetPriority), METHOD64(IDirect3DResource9, GetPriority), METHOD64(IDirect3DResource9, PreLoad),
    METHOD64(IDirect3DResource9, GetType), METHOD64(IDirect3DVertexBuffer9, Lock), METHOD64(IDirect3DVertexBuffer9, Unlock),
    METHOD64(IDirect3DVertexBuffer9, GetDesc))
const GUID id64_IDirect3DIndexBuffer9 = {0x7c9dd65e, 0xd3f7, 0x4529, {0xac, 0xee, 0x78, 0x58, 0x30, 0xac, 0xde, 0x35}};
INTERFACE64(IDirect3DIndexBuffer9, &id64_IDirect3DIndexBuffer9,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirect3DResource9, GetDevice),
    METHOD64(IDirect3DResource9, SetPrivateData), METHOD64(IDirect3DResource9, GetPrivateData), METHOD64(IDirect3DResource9, FreePrivateData),
    METHOD64(IDirect3DResource9, SetPriority), METHOD64(IDirect3DResource9, GetPriority), METHOD64(IDirect3DResource9, PreLoad),
    METHOD64(IDirect3DResource9, GetType), METHOD64(IDirect3DIndexBuffer9, Lock), METHOD64(IDirect3DIndexBuffer9, Unlock),
    METHOD64(IDirect3DIndexBuffer9, GetDesc))
const GUID id64_IDirect3DSurface9 = {0x0cfbaf3a, 0x9ff6, 0x429a, {0x99, 0xb3, 0xa2, 0x79, 0x6a, 0xf8, 0xb8, 0x9b}};
INTERFACE64(IDirect3DSurface9, &id64_IDirect3DSurface9,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirect3DResource9, GetDevice),
    METHOD64(IDirect3DResource9, SetPrivateData), METHOD64(IDirect3DResource9, GetPrivateData), METHOD64(IDirect3DResource9, FreePrivateData),
    METHOD64(IDirect3DResource9, SetPriority), METHOD64(IDirect3DResource9, GetPriority), METHOD64(IDirect3DResource9, PreLoad),
    METHOD64(IDirect3DResource9, GetType), METHOD64(IDirect3DSurface9, GetContainer), METHOD64(IDirect3DSurface9, GetDesc),
    METHOD64(IDirect3DSurface9, LockRect), METHOD64(IDirect3DSurface9, UnlockRect), METHOD64(IDirect3DSurface9, GetDC), METHOD64(IDirect3DSurface9, ReleaseDC))
const GUID id64_IDirect3DVolume9 = {0x24f416e6, 0x1f67, 0x4aa7, {0xb8, 0x8e, 0xd3, 0x3f, 0x6f, 0x31, 0x28, 0xa1}};
INTERFACE64(IDirect3DVolume9, &id64_IDirect3DVolume9,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirect3DVolume9, GetDevice),
    METHOD64(IDirect3DVolume9, SetPrivateData), METHOD64(IDirect3DVolume9, GetPrivateData), METHOD64(IDirect3DVolume9, FreePrivateData),
    METHOD64(IDirect3DVolume9, GetContainer), METHOD64(IDirect3DVolume9, GetDesc), METHOD64(IDirect3DVolume9, LockBox), METHOD64(IDirect3DVolume9, UnlockBox))
const GUID id64_IDirect3DQuery9 = {0xd9771460, 0xa695, 0x4f26, {0xbb, 0xd3, 0x27, 0xb8, 0x40, 0xb5, 0x41, 0xcc}};
INTERFACE64(IDirect3DQuery9, &id64_IDirect3DQuery9,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDirect3DQuery9, GetDevice),
    METHOD64(IDirect3DQuery9, GetType), METHOD64(IDirect3DQuery9, GetDataSize), METHOD64(IDirect3DQuery9, Issue), METHOD64(IDirect3DQuery9, GetData))
const GUID id64_ID3DXBuffer = {0x8ba5fb08, 0x5195, 0x40e2, {0xac, 0x58, 0x0d, 0x98, 0x9c, 0x3a, 0x01, 0x02}};
INTERFACE64(ID3DXBuffer, &id64_ID3DXBuffer,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3DXBuffer, GetBufferPointer),
    METHOD64(ID3DXBuffer, GetBufferSize))
void know_interfaces64_d3d9()
{
    static const Interface64 *const all[] = {
        interface64<IDirect3D9>(),
        interface64<IDirect3D9Ex>(),
        interface64<IDirect3DDevice9>(),
        interface64<IDirect3DDevice9Ex>(),
        interface64<IDirect3DStateBlock9>(),
        interface64<IDirect3DSwapChain9>(),
        interface64<IDirect3DSwapChain9Ex>(),
        interface64<IDirect3DResource9>(),
        interface64<IDirect3DVertexDeclaration9>(),
        interface64<IDirect3DVertexShader9>(),
        interface64<IDirect3DPixelShader9>(),
        interface64<IDirect3DBaseTexture9>(),
        interface64<IDirect3DTexture9>(),
        interface64<IDirect3DVolumeTexture9>(),
        interface64<IDirect3DCubeTexture9>(),
        interface64<IDirect3DVertexBuffer9>(),
        interface64<IDirect3DIndexBuffer9>(),
        interface64<IDirect3DSurface9>(),
        interface64<IDirect3DVolume9>(),
        interface64<IDirect3DQuery9>(),
        interface64<ID3DXBuffer>(),
    };
    com_interfaces64(all, static_cast<int>(sizeof all / sizeof *all));
}
}
