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
template <> const Interface64 *interface64<ID3DXSprite>();
template <> const Interface64 *interface64<ID3DXFont>();
template <> const Interface64 *interface64<ID3DXLine>();
template <> const Interface64 *interface64<ID3DXRenderToSurface>();
template <> const Interface64 *interface64<ID3DXRenderToEnvMap>();
template <> const Interface64 *interface64<ID3DXConstantTable>();
template <> const Interface64 *interface64<ID3DXEffectPool>();
template <> const Interface64 *interface64<ID3DXEffectStateManager>();
template <> const Interface64 *interface64<ID3DXBaseEffect>();
template <> const Interface64 *interface64<ID3DXEffect>();
template <> const Interface64 *interface64<ID3DXFile>();
template <> const Interface64 *interface64<ID3DXFileSaveObject>();
template <> const Interface64 *interface64<ID3DXFileSaveData>();
template <> const Interface64 *interface64<ID3DXFileEnumObject>();
template <> const Interface64 *interface64<ID3DXFileData>();
template <> const Interface64 *interface64<ID3DXBaseMesh>();
template <> const Interface64 *interface64<ID3DXMesh>();
template <> const Interface64 *interface64<ID3DXSkinInfo>();
template <> const Interface64 *interface64<ID3DXAnimationSet>();
template <> const Interface64 *interface64<ID3DXKeyframedAnimationSet>();
template <> const Interface64 *interface64<ID3DXCompressedAnimationSet>();
template <> const Interface64 *interface64<ID3DXAnimationController>();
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
    METHOD64(IDirect3DSurface9, LockRect), METHOD64(IDirect3DSurface9, UnlockRect), KIT64(IDirect3DSurface9, GetDC, kit_surface_get_dc),
    KIT64(IDirect3DSurface9, ReleaseDC, kit_surface_release_dc))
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
const GUID id64_ID3DXSprite = {0xba0b762d, 0x7d28, 0x43ec, {0xb9, 0xdc, 0x2f, 0x84, 0x44, 0x3b, 0x06, 0x14}};
INTERFACE64(ID3DXSprite, &id64_ID3DXSprite,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3DXSprite, GetDevice),
    METHOD64(ID3DXSprite, GetTransform), METHOD64(ID3DXSprite, SetTransform), METHOD64(ID3DXSprite, SetWorldViewRH), METHOD64(ID3DXSprite, SetWorldViewLH),
    METHOD64(ID3DXSprite, Begin), METHOD64(ID3DXSprite, Draw), METHOD64(ID3DXSprite, Flush), METHOD64(ID3DXSprite, End), METHOD64(ID3DXSprite, OnLostDevice),
    METHOD64(ID3DXSprite, OnResetDevice))
const GUID id64_ID3DXFont = {0xd79dbb70, 0x5f21, 0x4d36, {0xbb, 0xc2, 0xff, 0x52, 0x5c, 0x21, 0x3c, 0xdc}};
INTERFACE64(ID3DXFont, &id64_ID3DXFont,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3DXFont, GetDevice), METHOD64(ID3DXFont, GetDescA),
    METHOD64(ID3DXFont, GetDescW), METHOD64(ID3DXFont, GetTextMetricsA), METHOD64(ID3DXFont, GetTextMetricsW), METHOD64(ID3DXFont, GetDC),
    METHOD64(ID3DXFont, GetGlyphData), METHOD64(ID3DXFont, PreloadCharacters), METHOD64(ID3DXFont, PreloadGlyphs), METHOD64(ID3DXFont, PreloadTextA),
    METHOD64(ID3DXFont, PreloadTextW), METHOD64(ID3DXFont, DrawTextA), METHOD64(ID3DXFont, DrawTextW), METHOD64(ID3DXFont, OnLostDevice),
    METHOD64(ID3DXFont, OnResetDevice))
const GUID id64_ID3DXLine = {0xd379ba7f, 0x9042, 0x4ac4, {0x9f, 0x5e, 0x58, 0x19, 0x2a, 0x4c, 0x6b, 0xd8}};
INTERFACE64(ID3DXLine, &id64_ID3DXLine,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3DXLine, GetDevice), METHOD64(ID3DXLine, Begin),
    METHOD64(ID3DXLine, Draw), METHOD64(ID3DXLine, DrawTransform), METHOD64(ID3DXLine, SetPattern), METHOD64(ID3DXLine, GetPattern),
    METHOD64(ID3DXLine, SetPatternScale), METHOD64(ID3DXLine, GetPatternScale), METHOD64(ID3DXLine, SetWidth), METHOD64(ID3DXLine, GetWidth),
    METHOD64(ID3DXLine, SetAntialias), METHOD64(ID3DXLine, GetAntialias), METHOD64(ID3DXLine, SetGLLines), METHOD64(ID3DXLine, GetGLLines),
    METHOD64(ID3DXLine, End), METHOD64(ID3DXLine, OnLostDevice), METHOD64(ID3DXLine, OnResetDevice))
const GUID id64_ID3DXRenderToSurface = {0x6985f346, 0x2c3d, 0x43b3, {0xbe, 0x8b, 0xda, 0xae, 0x8a, 0x03, 0xd8, 0x94}};
INTERFACE64(ID3DXRenderToSurface, &id64_ID3DXRenderToSurface,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3DXRenderToSurface, GetDevice),
    METHOD64(ID3DXRenderToSurface, GetDesc), METHOD64(ID3DXRenderToSurface, BeginScene), METHOD64(ID3DXRenderToSurface, EndScene),
    METHOD64(ID3DXRenderToSurface, OnLostDevice), METHOD64(ID3DXRenderToSurface, OnResetDevice))
const GUID id64_ID3DXRenderToEnvMap = {0x313f1b4b, 0xc7b0, 0x4fa2, {0x9d, 0x9d, 0x8d, 0x38, 0x0b, 0x64, 0x38, 0x5e}};
INTERFACE64(ID3DXRenderToEnvMap, &id64_ID3DXRenderToEnvMap,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3DXRenderToEnvMap, GetDevice),
    METHOD64(ID3DXRenderToEnvMap, GetDesc), METHOD64(ID3DXRenderToEnvMap, BeginCube), METHOD64(ID3DXRenderToEnvMap, BeginSphere),
    METHOD64(ID3DXRenderToEnvMap, BeginHemisphere), METHOD64(ID3DXRenderToEnvMap, BeginParabolic), METHOD64(ID3DXRenderToEnvMap, Face),
    METHOD64(ID3DXRenderToEnvMap, End), METHOD64(ID3DXRenderToEnvMap, OnLostDevice), METHOD64(ID3DXRenderToEnvMap, OnResetDevice))
const GUID id64_ID3DXConstantTable = {0xab3c758f, 0x093e, 0x4356, {0xb7, 0x62, 0x4d, 0xb1, 0x8f, 0x1b, 0x3a, 0x01}};
INTERFACE64(ID3DXConstantTable, &id64_ID3DXConstantTable,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3DXBuffer, GetBufferPointer),
    METHOD64(ID3DXBuffer, GetBufferSize), METHOD64(ID3DXConstantTable, GetDesc), METHOD64(ID3DXConstantTable, GetConstantDesc),
    METHOD64(ID3DXConstantTable, GetSamplerIndex), METHOD64(ID3DXConstantTable, GetConstant), METHOD64(ID3DXConstantTable, GetConstantByName),
    METHOD64(ID3DXConstantTable, GetConstantElement), METHOD64(ID3DXConstantTable, SetDefaults), METHOD64(ID3DXConstantTable, SetValue),
    METHOD64(ID3DXConstantTable, SetBool), METHOD64(ID3DXConstantTable, SetBoolArray), METHOD64(ID3DXConstantTable, SetInt),
    METHOD64(ID3DXConstantTable, SetIntArray), METHOD64(ID3DXConstantTable, SetFloat), METHOD64(ID3DXConstantTable, SetFloatArray),
    METHOD64(ID3DXConstantTable, SetVector), METHOD64(ID3DXConstantTable, SetVectorArray), METHOD64(ID3DXConstantTable, SetMatrix),
    METHOD64(ID3DXConstantTable, SetMatrixArray), METHOD64(ID3DXConstantTable, SetMatrixPointerArray), METHOD64(ID3DXConstantTable, SetMatrixTranspose),
    METHOD64(ID3DXConstantTable, SetMatrixTransposeArray), METHOD64(ID3DXConstantTable, SetMatrixTransposePointerArray))
const GUID id64_ID3DXEffectPool = {0x9537ab04, 0x3250, 0x412e, {0x82, 0x13, 0xfc, 0xd2, 0xf8, 0x67, 0x79, 0x33}};
INTERFACE64(ID3DXEffectPool, &id64_ID3DXEffectPool,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release))
const GUID id64_ID3DXEffectStateManager = {0x79aab587, 0x6dbc, 0x4fa7, {0x82, 0xde, 0x37, 0xfa, 0x17, 0x81, 0xc5, 0xce}};
INTERFACE64(ID3DXEffectStateManager, &id64_ID3DXEffectStateManager,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3DXEffectStateManager, SetTransform),
    METHOD64(ID3DXEffectStateManager, SetMaterial), METHOD64(ID3DXEffectStateManager, SetLight), METHOD64(ID3DXEffectStateManager, LightEnable),
    METHOD64(ID3DXEffectStateManager, SetRenderState), METHOD64(ID3DXEffectStateManager, SetTexture), METHOD64(ID3DXEffectStateManager, SetTextureStageState),
    METHOD64(ID3DXEffectStateManager, SetSamplerState), METHOD64(ID3DXEffectStateManager, SetNPatchMode), METHOD64(ID3DXEffectStateManager, SetFVF),
    METHOD64(ID3DXEffectStateManager, SetVertexShader), METHOD64(ID3DXEffectStateManager, SetVertexShaderConstantF),
    METHOD64(ID3DXEffectStateManager, SetVertexShaderConstantI), METHOD64(ID3DXEffectStateManager, SetVertexShaderConstantB),
    METHOD64(ID3DXEffectStateManager, SetPixelShader), METHOD64(ID3DXEffectStateManager, SetPixelShaderConstantF),
    METHOD64(ID3DXEffectStateManager, SetPixelShaderConstantI), METHOD64(ID3DXEffectStateManager, SetPixelShaderConstantB))
const GUID id64_ID3DXBaseEffect = {0x017c18ac, 0x103f, 0x4417, {0x8c, 0x51, 0x6b, 0xf6, 0xef, 0x1e, 0x56, 0xbe}};
INTERFACE64(ID3DXBaseEffect, &id64_ID3DXBaseEffect,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3DXBaseEffect, GetDesc),
    METHOD64(ID3DXBaseEffect, GetParameterDesc), METHOD64(ID3DXBaseEffect, GetTechniqueDesc), METHOD64(ID3DXBaseEffect, GetPassDesc),
    METHOD64(ID3DXBaseEffect, GetFunctionDesc), METHOD64(ID3DXBaseEffect, GetParameter), METHOD64(ID3DXBaseEffect, GetParameterByName),
    METHOD64(ID3DXBaseEffect, GetParameterBySemantic), METHOD64(ID3DXBaseEffect, GetParameterElement), METHOD64(ID3DXBaseEffect, GetTechnique),
    METHOD64(ID3DXBaseEffect, GetTechniqueByName), METHOD64(ID3DXBaseEffect, GetPass), METHOD64(ID3DXBaseEffect, GetPassByName),
    METHOD64(ID3DXBaseEffect, GetFunction), METHOD64(ID3DXBaseEffect, GetFunctionByName), METHOD64(ID3DXBaseEffect, GetAnnotation),
    METHOD64(ID3DXBaseEffect, GetAnnotationByName), METHOD64(ID3DXBaseEffect, SetValue), METHOD64(ID3DXBaseEffect, GetValue),
    METHOD64(ID3DXBaseEffect, SetBool), METHOD64(ID3DXBaseEffect, GetBool), METHOD64(ID3DXBaseEffect, SetBoolArray), METHOD64(ID3DXBaseEffect, GetBoolArray),
    METHOD64(ID3DXBaseEffect, SetInt), METHOD64(ID3DXBaseEffect, GetInt), METHOD64(ID3DXBaseEffect, SetIntArray), METHOD64(ID3DXBaseEffect, GetIntArray),
    METHOD64(ID3DXBaseEffect, SetFloat), METHOD64(ID3DXBaseEffect, GetFloat), METHOD64(ID3DXBaseEffect, SetFloatArray),
    METHOD64(ID3DXBaseEffect, GetFloatArray), METHOD64(ID3DXBaseEffect, SetVector), METHOD64(ID3DXBaseEffect, GetVector),
    METHOD64(ID3DXBaseEffect, SetVectorArray), METHOD64(ID3DXBaseEffect, GetVectorArray), METHOD64(ID3DXBaseEffect, SetMatrix),
    METHOD64(ID3DXBaseEffect, GetMatrix), METHOD64(ID3DXBaseEffect, SetMatrixArray), METHOD64(ID3DXBaseEffect, GetMatrixArray),
    METHOD64(ID3DXBaseEffect, SetMatrixPointerArray), METHOD64(ID3DXBaseEffect, GetMatrixPointerArray), METHOD64(ID3DXBaseEffect, SetMatrixTranspose),
    METHOD64(ID3DXBaseEffect, GetMatrixTranspose), METHOD64(ID3DXBaseEffect, SetMatrixTransposeArray), METHOD64(ID3DXBaseEffect, GetMatrixTransposeArray),
    METHOD64(ID3DXBaseEffect, SetMatrixTransposePointerArray), METHOD64(ID3DXBaseEffect, GetMatrixTransposePointerArray), METHOD64(ID3DXBaseEffect, SetString),
    METHOD64(ID3DXBaseEffect, GetString), METHOD64(ID3DXBaseEffect, SetTexture), METHOD64(ID3DXBaseEffect, GetTexture),
    METHOD64(ID3DXBaseEffect, GetPixelShader), METHOD64(ID3DXBaseEffect, GetVertexShader), METHOD64(ID3DXBaseEffect, SetArrayRange))
const GUID id64_ID3DXEffect = {0xf6ceb4b3, 0x4e4c, 0x40dd, {0xb8, 0x83, 0x8d, 0x8d, 0xe5, 0xea, 0x0c, 0xd5}};
INTERFACE64(ID3DXEffect, &id64_ID3DXEffect,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3DXBaseEffect, GetDesc),
    METHOD64(ID3DXBaseEffect, GetParameterDesc), METHOD64(ID3DXBaseEffect, GetTechniqueDesc), METHOD64(ID3DXBaseEffect, GetPassDesc),
    METHOD64(ID3DXBaseEffect, GetFunctionDesc), METHOD64(ID3DXBaseEffect, GetParameter), METHOD64(ID3DXBaseEffect, GetParameterByName),
    METHOD64(ID3DXBaseEffect, GetParameterBySemantic), METHOD64(ID3DXBaseEffect, GetParameterElement), METHOD64(ID3DXBaseEffect, GetTechnique),
    METHOD64(ID3DXBaseEffect, GetTechniqueByName), METHOD64(ID3DXBaseEffect, GetPass), METHOD64(ID3DXBaseEffect, GetPassByName),
    METHOD64(ID3DXBaseEffect, GetFunction), METHOD64(ID3DXBaseEffect, GetFunctionByName), METHOD64(ID3DXBaseEffect, GetAnnotation),
    METHOD64(ID3DXBaseEffect, GetAnnotationByName), METHOD64(ID3DXBaseEffect, SetValue), METHOD64(ID3DXBaseEffect, GetValue),
    METHOD64(ID3DXBaseEffect, SetBool), METHOD64(ID3DXBaseEffect, GetBool), METHOD64(ID3DXBaseEffect, SetBoolArray), METHOD64(ID3DXBaseEffect, GetBoolArray),
    METHOD64(ID3DXBaseEffect, SetInt), METHOD64(ID3DXBaseEffect, GetInt), METHOD64(ID3DXBaseEffect, SetIntArray), METHOD64(ID3DXBaseEffect, GetIntArray),
    METHOD64(ID3DXBaseEffect, SetFloat), METHOD64(ID3DXBaseEffect, GetFloat), METHOD64(ID3DXBaseEffect, SetFloatArray),
    METHOD64(ID3DXBaseEffect, GetFloatArray), METHOD64(ID3DXBaseEffect, SetVector), METHOD64(ID3DXBaseEffect, GetVector),
    METHOD64(ID3DXBaseEffect, SetVectorArray), METHOD64(ID3DXBaseEffect, GetVectorArray), METHOD64(ID3DXBaseEffect, SetMatrix),
    METHOD64(ID3DXBaseEffect, GetMatrix), METHOD64(ID3DXBaseEffect, SetMatrixArray), METHOD64(ID3DXBaseEffect, GetMatrixArray),
    METHOD64(ID3DXBaseEffect, SetMatrixPointerArray), METHOD64(ID3DXBaseEffect, GetMatrixPointerArray), METHOD64(ID3DXBaseEffect, SetMatrixTranspose),
    METHOD64(ID3DXBaseEffect, GetMatrixTranspose), METHOD64(ID3DXBaseEffect, SetMatrixTransposeArray), METHOD64(ID3DXBaseEffect, GetMatrixTransposeArray),
    METHOD64(ID3DXBaseEffect, SetMatrixTransposePointerArray), METHOD64(ID3DXBaseEffect, GetMatrixTransposePointerArray), METHOD64(ID3DXBaseEffect, SetString),
    METHOD64(ID3DXBaseEffect, GetString), METHOD64(ID3DXBaseEffect, SetTexture), METHOD64(ID3DXBaseEffect, GetTexture),
    METHOD64(ID3DXBaseEffect, GetPixelShader), METHOD64(ID3DXBaseEffect, GetVertexShader), METHOD64(ID3DXBaseEffect, SetArrayRange),
    METHOD64(ID3DXEffect, GetPool), METHOD64(ID3DXEffect, SetTechnique), METHOD64(ID3DXEffect, GetCurrentTechnique), METHOD64(ID3DXEffect, ValidateTechnique),
    METHOD64(ID3DXEffect, FindNextValidTechnique), METHOD64(ID3DXEffect, IsParameterUsed), METHOD64(ID3DXEffect, Begin), METHOD64(ID3DXEffect, BeginPass),
    METHOD64(ID3DXEffect, CommitChanges), METHOD64(ID3DXEffect, EndPass), METHOD64(ID3DXEffect, End), METHOD64(ID3DXEffect, GetDevice),
    METHOD64(ID3DXEffect, OnLostDevice), METHOD64(ID3DXEffect, OnResetDevice), METHOD64(ID3DXEffect, SetStateManager), METHOD64(ID3DXEffect, GetStateManager),
    METHOD64(ID3DXEffect, BeginParameterBlock), METHOD64(ID3DXEffect, EndParameterBlock), METHOD64(ID3DXEffect, ApplyParameterBlock),
    METHOD64(ID3DXEffect, DeleteParameterBlock), METHOD64(ID3DXEffect, CloneEffect), METHOD64(ID3DXEffect, SetRawValue))
const GUID id64_ID3DXFile = {0xcef08cf9, 0x7b4f, 0x4429, {0x96, 0x24, 0x2a, 0x69, 0x0a, 0x93, 0x32, 0x01}};
INTERFACE64(ID3DXFile, &id64_ID3DXFile,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3DXFile, CreateEnumObject),
    METHOD64(ID3DXFile, CreateSaveObject), METHOD64(ID3DXFile, RegisterTemplates), METHOD64(ID3DXFile, RegisterEnumTemplates))
const GUID id64_ID3DXFileSaveObject = {0xcef08cfa, 0x7b4f, 0x4429, {0x96, 0x24, 0x2a, 0x69, 0x0a, 0x93, 0x32, 0x01}};
INTERFACE64(ID3DXFileSaveObject, &id64_ID3DXFileSaveObject,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3DXFileSaveObject, GetFile),
    METHOD64(ID3DXFileSaveObject, AddDataObject), METHOD64(ID3DXFileSaveObject, Save))
const GUID id64_ID3DXFileSaveData = {0xcef08cfb, 0x7b4f, 0x4429, {0x96, 0x24, 0x2a, 0x69, 0x0a, 0x93, 0x32, 0x01}};
INTERFACE64(ID3DXFileSaveData, &id64_ID3DXFileSaveData,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3DXFileSaveData, GetSave),
    METHOD64(ID3DXFileSaveData, GetName), METHOD64(ID3DXFileSaveData, GetId), METHOD64(ID3DXFileSaveData, GetType), METHOD64(ID3DXFileSaveData, AddDataObject),
    METHOD64(ID3DXFileSaveData, AddDataReference))
const GUID id64_ID3DXFileEnumObject = {0xcef08cfc, 0x7b4f, 0x4429, {0x96, 0x24, 0x2a, 0x69, 0x0a, 0x93, 0x32, 0x01}};
INTERFACE64(ID3DXFileEnumObject, &id64_ID3DXFileEnumObject,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3DXFileEnumObject, GetFile),
    METHOD64(ID3DXFileEnumObject, GetChildren), METHOD64(ID3DXFileEnumObject, GetChild), METHOD64(ID3DXFileEnumObject, GetDataObjectById),
    METHOD64(ID3DXFileEnumObject, GetDataObjectByName))
const GUID id64_ID3DXFileData = {0xcef08cfd, 0x7b4f, 0x4429, {0x96, 0x24, 0x2a, 0x69, 0x0a, 0x93, 0x32, 0x01}};
INTERFACE64(ID3DXFileData, &id64_ID3DXFileData,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3DXFileData, GetEnum),
    METHOD64(ID3DXFileData, GetName), METHOD64(ID3DXFileData, GetId), METHOD64(ID3DXFileData, Lock), METHOD64(ID3DXFileData, Unlock),
    METHOD64(ID3DXFileData, GetType), METHOD64(ID3DXFileData, IsReference), METHOD64(ID3DXFileData, GetChildren), METHOD64(ID3DXFileData, GetChild))
const GUID id64_ID3DXBaseMesh = {0x7ed943dd, 0x52e8, 0x40b5, {0xa8, 0xd8, 0x76, 0x68, 0x5c, 0x40, 0x63, 0x30}};
INTERFACE64(ID3DXBaseMesh, &id64_ID3DXBaseMesh,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3DXBaseMesh, DrawSubset),
    METHOD64(ID3DXBaseMesh, GetNumFaces), METHOD64(ID3DXBaseMesh, GetNumVertices), METHOD64(ID3DXBaseMesh, GetFVF), METHOD64(ID3DXBaseMesh, GetDeclaration),
    METHOD64(ID3DXBaseMesh, GetNumBytesPerVertex), METHOD64(ID3DXBaseMesh, GetOptions), METHOD64(ID3DXBaseMesh, GetDevice),
    METHOD64(ID3DXBaseMesh, CloneMeshFVF), METHOD64(ID3DXBaseMesh, CloneMesh), METHOD64(ID3DXBaseMesh, GetVertexBuffer),
    METHOD64(ID3DXBaseMesh, GetIndexBuffer), METHOD64(ID3DXBaseMesh, LockVertexBuffer), METHOD64(ID3DXBaseMesh, UnlockVertexBuffer),
    METHOD64(ID3DXBaseMesh, LockIndexBuffer), METHOD64(ID3DXBaseMesh, UnlockIndexBuffer), METHOD64(ID3DXBaseMesh, GetAttributeTable),
    METHOD64(ID3DXBaseMesh, ConvertPointRepsToAdjacency), METHOD64(ID3DXBaseMesh, ConvertAdjacencyToPointReps), METHOD64(ID3DXBaseMesh, GenerateAdjacency),
    METHOD64(ID3DXBaseMesh, UpdateSemantics))
const GUID id64_ID3DXMesh = {0x4020e5c2, 0x1403, 0x4929, {0x88, 0x3f, 0xe2, 0xe8, 0x49, 0xfa, 0xc1, 0x95}};
INTERFACE64(ID3DXMesh, &id64_ID3DXMesh,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3DXBaseMesh, DrawSubset),
    METHOD64(ID3DXBaseMesh, GetNumFaces), METHOD64(ID3DXBaseMesh, GetNumVertices), METHOD64(ID3DXBaseMesh, GetFVF), METHOD64(ID3DXBaseMesh, GetDeclaration),
    METHOD64(ID3DXBaseMesh, GetNumBytesPerVertex), METHOD64(ID3DXBaseMesh, GetOptions), METHOD64(ID3DXBaseMesh, GetDevice),
    METHOD64(ID3DXBaseMesh, CloneMeshFVF), METHOD64(ID3DXBaseMesh, CloneMesh), METHOD64(ID3DXBaseMesh, GetVertexBuffer),
    METHOD64(ID3DXBaseMesh, GetIndexBuffer), METHOD64(ID3DXBaseMesh, LockVertexBuffer), METHOD64(ID3DXBaseMesh, UnlockVertexBuffer),
    METHOD64(ID3DXBaseMesh, LockIndexBuffer), METHOD64(ID3DXBaseMesh, UnlockIndexBuffer), METHOD64(ID3DXBaseMesh, GetAttributeTable),
    METHOD64(ID3DXBaseMesh, ConvertPointRepsToAdjacency), METHOD64(ID3DXBaseMesh, ConvertAdjacencyToPointReps), METHOD64(ID3DXBaseMesh, GenerateAdjacency),
    METHOD64(ID3DXBaseMesh, UpdateSemantics), METHOD64(ID3DXMesh, LockAttributeBuffer), METHOD64(ID3DXMesh, UnlockAttributeBuffer),
    METHOD64(ID3DXMesh, Optimize), METHOD64(ID3DXMesh, OptimizeInplace), METHOD64(ID3DXMesh, SetAttributeTable))
const GUID id64_ID3DXSkinInfo = {0x11eaa540, 0xf9a6, 0x4d49, {0xae, 0x6a, 0xe1, 0x92, 0x21, 0xf7, 0x0c, 0xc4}};
INTERFACE64(ID3DXSkinInfo, &id64_ID3DXSkinInfo,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3DXSkinInfo, SetBoneInfluence),
    METHOD64(ID3DXSkinInfo, SetBoneVertexInfluence), METHOD64(ID3DXSkinInfo, GetNumBoneInfluences), METHOD64(ID3DXSkinInfo, GetBoneInfluence),
    METHOD64(ID3DXSkinInfo, GetBoneVertexInfluence), METHOD64(ID3DXSkinInfo, GetMaxVertexInfluences), METHOD64(ID3DXSkinInfo, GetNumBones),
    METHOD64(ID3DXSkinInfo, FindBoneVertexInfluenceIndex), METHOD64(ID3DXSkinInfo, GetMaxFaceInfluences), METHOD64(ID3DXSkinInfo, SetMinBoneInfluence),
    METHOD64(ID3DXSkinInfo, GetMinBoneInfluence), METHOD64(ID3DXSkinInfo, SetBoneName), METHOD64(ID3DXSkinInfo, GetBoneName),
    METHOD64(ID3DXSkinInfo, SetBoneOffsetMatrix), METHOD64(ID3DXSkinInfo, GetBoneOffsetMatrix), METHOD64(ID3DXSkinInfo, Clone), METHOD64(ID3DXSkinInfo, Remap),
    METHOD64(ID3DXSkinInfo, SetFVF), METHOD64(ID3DXSkinInfo, SetDeclaration), METHOD64(ID3DXSkinInfo, GetFVF), METHOD64(ID3DXSkinInfo, GetDeclaration),
    METHOD64(ID3DXSkinInfo, UpdateSkinnedMesh), METHOD64(ID3DXSkinInfo, ConvertToBlendedMesh), METHOD64(ID3DXSkinInfo, ConvertToIndexedBlendedMesh))
const GUID id64_ID3DXAnimationSet = {0x698cfb3f, 0x9289, 0x4d95, {0x9a, 0x57, 0x33, 0xa9, 0x4b, 0x5a, 0x65, 0xf9}};
INTERFACE64(ID3DXAnimationSet, &id64_ID3DXAnimationSet,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3DXAnimationSet, GetName),
    METHOD64(ID3DXAnimationSet, GetPeriod), METHOD64(ID3DXAnimationSet, GetPeriodicPosition), METHOD64(ID3DXAnimationSet, GetNumAnimations),
    METHOD64(ID3DXAnimationSet, GetAnimationNameByIndex), METHOD64(ID3DXAnimationSet, GetAnimationIndexByName), METHOD64(ID3DXAnimationSet, GetSRT),
    METHOD64(ID3DXAnimationSet, GetCallback))
const GUID id64_ID3DXKeyframedAnimationSet = {0xfa4e8e3a, 0x9786, 0x407d, {0x8b, 0x4c, 0x59, 0x95, 0x89, 0x37, 0x64, 0xaf}};
INTERFACE64(ID3DXKeyframedAnimationSet, &id64_ID3DXKeyframedAnimationSet,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3DXAnimationSet, GetName),
    METHOD64(ID3DXAnimationSet, GetPeriod), METHOD64(ID3DXAnimationSet, GetPeriodicPosition), METHOD64(ID3DXAnimationSet, GetNumAnimations),
    METHOD64(ID3DXAnimationSet, GetAnimationNameByIndex), METHOD64(ID3DXAnimationSet, GetAnimationIndexByName), METHOD64(ID3DXAnimationSet, GetSRT),
    METHOD64(ID3DXAnimationSet, GetCallback), METHOD64(ID3DXKeyframedAnimationSet, GetPlaybackType),
    METHOD64(ID3DXKeyframedAnimationSet, GetSourceTicksPerSecond), METHOD64(ID3DXKeyframedAnimationSet, GetNumScaleKeys),
    METHOD64(ID3DXKeyframedAnimationSet, GetScaleKeys), METHOD64(ID3DXKeyframedAnimationSet, GetScaleKey), METHOD64(ID3DXKeyframedAnimationSet, SetScaleKey),
    METHOD64(ID3DXKeyframedAnimationSet, GetNumRotationKeys), METHOD64(ID3DXKeyframedAnimationSet, GetRotationKeys),
    METHOD64(ID3DXKeyframedAnimationSet, GetRotationKey), METHOD64(ID3DXKeyframedAnimationSet, SetRotationKey),
    METHOD64(ID3DXKeyframedAnimationSet, GetNumTranslationKeys), METHOD64(ID3DXKeyframedAnimationSet, GetTranslationKeys),
    METHOD64(ID3DXKeyframedAnimationSet, GetTranslationKey), METHOD64(ID3DXKeyframedAnimationSet, SetTranslationKey),
    METHOD64(ID3DXKeyframedAnimationSet, GetNumCallbackKeys), METHOD64(ID3DXKeyframedAnimationSet, GetCallbackKeys),
    METHOD64(ID3DXKeyframedAnimationSet, GetCallbackKey), METHOD64(ID3DXKeyframedAnimationSet, SetCallbackKey),
    METHOD64(ID3DXKeyframedAnimationSet, UnregisterScaleKey), METHOD64(ID3DXKeyframedAnimationSet, UnregisterRotationKey),
    METHOD64(ID3DXKeyframedAnimationSet, UnregisterTranslationKey), METHOD64(ID3DXKeyframedAnimationSet, RegisterAnimationSRTKeys),
    METHOD64(ID3DXKeyframedAnimationSet, Compress), METHOD64(ID3DXKeyframedAnimationSet, UnregisterAnimation))
const GUID id64_ID3DXCompressedAnimationSet = {0x6cc2480d, 0x3808, 0x4739, {0x9f, 0x88, 0xde, 0x49, 0xfa, 0xcd, 0x8d, 0x4c}};
INTERFACE64(ID3DXCompressedAnimationSet, &id64_ID3DXCompressedAnimationSet,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3DXAnimationSet, GetName),
    METHOD64(ID3DXAnimationSet, GetPeriod), METHOD64(ID3DXAnimationSet, GetPeriodicPosition), METHOD64(ID3DXAnimationSet, GetNumAnimations),
    METHOD64(ID3DXAnimationSet, GetAnimationNameByIndex), METHOD64(ID3DXAnimationSet, GetAnimationIndexByName), METHOD64(ID3DXAnimationSet, GetSRT),
    METHOD64(ID3DXAnimationSet, GetCallback), METHOD64(ID3DXCompressedAnimationSet, GetPlaybackType),
    METHOD64(ID3DXCompressedAnimationSet, GetSourceTicksPerSecond), METHOD64(ID3DXCompressedAnimationSet, GetCompressedData),
    METHOD64(ID3DXCompressedAnimationSet, GetNumCallbackKeys), METHOD64(ID3DXCompressedAnimationSet, GetCallbackKeys))
const GUID id64_ID3DXAnimationController = {0xac8948ec, 0xf86d, 0x43e2, {0x96, 0xde, 0x31, 0xfc, 0x35, 0xf9, 0x6d, 0x9e}};
INTERFACE64(ID3DXAnimationController, &id64_ID3DXAnimationController,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3DXAnimationController, GetMaxNumAnimationOutputs),
    METHOD64(ID3DXAnimationController, GetMaxNumAnimationSets), METHOD64(ID3DXAnimationController, GetMaxNumTracks),
    METHOD64(ID3DXAnimationController, GetMaxNumEvents), METHOD64(ID3DXAnimationController, RegisterAnimationOutput),
    METHOD64(ID3DXAnimationController, RegisterAnimationSet), METHOD64(ID3DXAnimationController, UnregisterAnimationSet),
    METHOD64(ID3DXAnimationController, GetNumAnimationSets), METHOD64(ID3DXAnimationController, GetAnimationSet),
    METHOD64(ID3DXAnimationController, GetAnimationSetByName), KIT64(ID3DXAnimationController, AdvanceTime, d3dx_frames64::advance_time),
    METHOD64(ID3DXAnimationController, ResetTime), METHOD64(ID3DXAnimationController, GetTime), METHOD64(ID3DXAnimationController, SetTrackAnimationSet),
    METHOD64(ID3DXAnimationController, GetTrackAnimationSet), METHOD64(ID3DXAnimationController, SetTrackPriority),
    METHOD64(ID3DXAnimationController, SetTrackSpeed), METHOD64(ID3DXAnimationController, SetTrackWeight), METHOD64(ID3DXAnimationController, SetTrackPosition),
    METHOD64(ID3DXAnimationController, SetTrackEnable), METHOD64(ID3DXAnimationController, SetTrackDesc), METHOD64(ID3DXAnimationController, GetTrackDesc),
    METHOD64(ID3DXAnimationController, SetPriorityBlend), METHOD64(ID3DXAnimationController, GetPriorityBlend),
    METHOD64(ID3DXAnimationController, KeyTrackSpeed), METHOD64(ID3DXAnimationController, KeyTrackWeight), METHOD64(ID3DXAnimationController, KeyTrackPosition),
    METHOD64(ID3DXAnimationController, KeyTrackEnable), METHOD64(ID3DXAnimationController, KeyPriorityBlend), METHOD64(ID3DXAnimationController, UnkeyEvent),
    METHOD64(ID3DXAnimationController, UnkeyAllTrackEvents), METHOD64(ID3DXAnimationController, UnkeyAllPriorityBlends),
    METHOD64(ID3DXAnimationController, GetCurrentTrackEvent), METHOD64(ID3DXAnimationController, GetCurrentPriorityBlend),
    METHOD64(ID3DXAnimationController, GetUpcomingTrackEvent), METHOD64(ID3DXAnimationController, GetUpcomingPriorityBlend),
    METHOD64(ID3DXAnimationController, ValidateEvent), METHOD64(ID3DXAnimationController, GetEventDesc),
    METHOD64(ID3DXAnimationController, CloneAnimationController))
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
        interface64<ID3DXSprite>(),
        interface64<ID3DXFont>(),
        interface64<ID3DXLine>(),
        interface64<ID3DXRenderToSurface>(),
        interface64<ID3DXRenderToEnvMap>(),
        interface64<ID3DXConstantTable>(),
        interface64<ID3DXEffectPool>(),
        interface64<ID3DXEffectStateManager>(),
        interface64<ID3DXBaseEffect>(),
        interface64<ID3DXEffect>(),
        interface64<ID3DXFile>(),
        interface64<ID3DXFileSaveObject>(),
        interface64<ID3DXFileSaveData>(),
        interface64<ID3DXFileEnumObject>(),
        interface64<ID3DXFileData>(),
        interface64<ID3DXBaseMesh>(),
        interface64<ID3DXMesh>(),
        interface64<ID3DXSkinInfo>(),
        interface64<ID3DXAnimationSet>(),
        interface64<ID3DXKeyframedAnimationSet>(),
        interface64<ID3DXCompressedAnimationSet>(),
        interface64<ID3DXAnimationController>(),
    };
    com_interfaces64(all, static_cast<int>(sizeof all / sizeof *all));
}
}
