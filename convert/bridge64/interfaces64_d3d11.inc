// Written by interfaces64.py.
namespace {
template <> const Interface64 *interface64<IDXGIObject>();
template <> const Interface64 *interface64<IDXGIDeviceSubObject>();
template <> const Interface64 *interface64<IDXGIOutput>();
template <> const Interface64 *interface64<IDXGIAdapter>();
template <> const Interface64 *interface64<IDXGIAdapter1>();
template <> const Interface64 *interface64<IDXGIAdapter2>();
template <> const Interface64 *interface64<IDXGIAdapter3>();
template <> const Interface64 *interface64<IDXGISwapChain>();
template <> const Interface64 *interface64<IDXGISwapChain1>();
template <> const Interface64 *interface64<IDXGISwapChain2>();
template <> const Interface64 *interface64<IDXGISwapChain3>();
template <> const Interface64 *interface64<IDXGIFactory>();
template <> const Interface64 *interface64<IDXGIFactory1>();
template <> const Interface64 *interface64<IDXGIFactory2>();
template <> const Interface64 *interface64<IDXGIFactory3>();
template <> const Interface64 *interface64<IDXGIFactory4>();
template <> const Interface64 *interface64<IDXGIFactory5>();
template <> const Interface64 *interface64<IDXGIFactory6>();
template <> const Interface64 *interface64<IDXGIFactory7>();
template <> const Interface64 *interface64<IDXGISurface>();
template <> const Interface64 *interface64<IDXGISurface1>();
template <> const Interface64 *interface64<IDXGIResource>();
template <> const Interface64 *interface64<IDXGIDevice>();
template <> const Interface64 *interface64<IDXGIDevice1>();
template <> const Interface64 *interface64<IDXGIKeyedMutex>();
template <> const Interface64 *interface64<IDXGIOutput1>();
template <> const Interface64 *interface64<IDXGIOutput2>();
template <> const Interface64 *interface64<IDXGIOutput3>();
template <> const Interface64 *interface64<IDXGIOutput4>();
template <> const Interface64 *interface64<IDXGIOutput5>();
template <> const Interface64 *interface64<IDXGIOutput6>();
template <> const Interface64 *interface64<IDXGIAdapter4>();
template <> const Interface64 *interface64<IDXGISwapChain4>();
template <> const Interface64 *interface64<ID3D11DeviceChild>();
template <> const Interface64 *interface64<ID3D11Resource>();
template <> const Interface64 *interface64<ID3D11Buffer>();
template <> const Interface64 *interface64<ID3D11Texture1D>();
template <> const Interface64 *interface64<ID3D11Texture2D>();
template <> const Interface64 *interface64<ID3D11Texture2D1>();
template <> const Interface64 *interface64<ID3D11Texture3D>();
template <> const Interface64 *interface64<ID3D11Texture3D1>();
template <> const Interface64 *interface64<ID3D11View>();
template <> const Interface64 *interface64<ID3D11ShaderResourceView>();
template <> const Interface64 *interface64<ID3D11ShaderResourceView1>();
template <> const Interface64 *interface64<ID3D11RenderTargetView>();
template <> const Interface64 *interface64<ID3D11RenderTargetView1>();
template <> const Interface64 *interface64<ID3D11DepthStencilView>();
template <> const Interface64 *interface64<ID3D11UnorderedAccessView>();
template <> const Interface64 *interface64<ID3D11UnorderedAccessView1>();
template <> const Interface64 *interface64<ID3D11VertexShader>();
template <> const Interface64 *interface64<ID3D11HullShader>();
template <> const Interface64 *interface64<ID3D11DomainShader>();
template <> const Interface64 *interface64<ID3D11GeometryShader>();
template <> const Interface64 *interface64<ID3D11PixelShader>();
template <> const Interface64 *interface64<ID3D11ComputeShader>();
template <> const Interface64 *interface64<ID3D11InputLayout>();
template <> const Interface64 *interface64<ID3D11SamplerState>();
template <> const Interface64 *interface64<ID3D11BlendState>();
template <> const Interface64 *interface64<ID3D11BlendState1>();
template <> const Interface64 *interface64<ID3D11DepthStencilState>();
template <> const Interface64 *interface64<ID3D11RasterizerState>();
template <> const Interface64 *interface64<ID3D11RasterizerState1>();
template <> const Interface64 *interface64<ID3D11RasterizerState2>();
template <> const Interface64 *interface64<ID3D11Asynchronous>();
template <> const Interface64 *interface64<ID3D11Query>();
template <> const Interface64 *interface64<ID3D11Query1>();
template <> const Interface64 *interface64<ID3D11Predicate>();
template <> const Interface64 *interface64<ID3D11Counter>();
template <> const Interface64 *interface64<ID3D11CommandList>();
template <> const Interface64 *interface64<ID3D11DeviceContextState>();
template <> const Interface64 *interface64<ID3D11ClassInstance>();
template <> const Interface64 *interface64<ID3D11ClassLinkage>();
template <> const Interface64 *interface64<ID3D11DeviceContext>();
template <> const Interface64 *interface64<ID3D11DeviceContext1>();
template <> const Interface64 *interface64<ID3DUserDefinedAnnotation>();
template <> const Interface64 *interface64<ID3D11Multithread>();
template <> const Interface64 *interface64<ID3D11Device>();
template <> const Interface64 *interface64<ID3D11Device1>();
const GUID id64_IDXGIObject = {0xaec22fb8, 0x76f3, 0x4639, {0x9b, 0xe0, 0x28, 0xeb, 0x43, 0xa6, 0x7a, 0x2e}};
INTERFACE64(IDXGIObject, &id64_IDXGIObject,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent))
const GUID id64_IDXGIDeviceSubObject = {0x3d3e0379, 0xf9de, 0x4d58, {0xbb, 0x6c, 0x18, 0xd6, 0x29, 0x92, 0xf1, 0xa6}};
INTERFACE64(IDXGIDeviceSubObject, &id64_IDXGIDeviceSubObject,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent),
    METHOD64(IDXGIDeviceSubObject, GetDevice))
const GUID id64_IDXGIOutput = {0xae02eedb, 0xc735, 0x4690, {0x8d, 0x52, 0x5a, 0x8d, 0xc2, 0x02, 0x13, 0xaa}};
INTERFACE64(IDXGIOutput, &id64_IDXGIOutput,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent), WIDE64(IDXGIOutput, KitGetDesc),
    METHOD64(IDXGIOutput, GetDisplayModeList), METHOD64(IDXGIOutput, FindClosestMatchingMode), METHOD64(IDXGIOutput, WaitForVBlank),
    METHOD64(IDXGIOutput, TakeOwnership), METHOD64(IDXGIOutput, ReleaseOwnership), METHOD64(IDXGIOutput, GetGammaControlCapabilities),
    METHOD64(IDXGIOutput, SetGammaControl), METHOD64(IDXGIOutput, GetGammaControl), METHOD64(IDXGIOutput, SetDisplaySurface),
    METHOD64(IDXGIOutput, GetDisplaySurfaceData), METHOD64(IDXGIOutput, GetFrameStatistics))
const GUID id64_IDXGIAdapter = {0x2411e7e1, 0x12ac, 0x4ccf, {0xbd, 0x14, 0x97, 0x98, 0xe8, 0x53, 0x4d, 0xc0}};
INTERFACE64(IDXGIAdapter, &id64_IDXGIAdapter,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent),
    METHOD64(IDXGIAdapter, EnumOutputs), WIDE64(IDXGIAdapter, KitGetDesc), METHOD64(IDXGIAdapter, CheckInterfaceSupport))
const GUID id64_IDXGIAdapter1 = {0x29038f61, 0x3839, 0x4626, {0x91, 0xfd, 0x08, 0x68, 0x79, 0x01, 0x1a, 0x05}};
INTERFACE64(IDXGIAdapter1, &id64_IDXGIAdapter1,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent),
    METHOD64(IDXGIAdapter, EnumOutputs), WIDE64(IDXGIAdapter, KitGetDesc), METHOD64(IDXGIAdapter, CheckInterfaceSupport), WIDE64(IDXGIAdapter1, KitGetDesc1))
const GUID id64_IDXGIAdapter2 = {0x0aa1ae0a, 0xfa0e, 0x4b84, {0x86, 0x44, 0xe0, 0x5f, 0xf8, 0xe5, 0xac, 0xb5}};
INTERFACE64(IDXGIAdapter2, &id64_IDXGIAdapter2,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent),
    METHOD64(IDXGIAdapter, EnumOutputs), WIDE64(IDXGIAdapter, KitGetDesc), METHOD64(IDXGIAdapter, CheckInterfaceSupport), WIDE64(IDXGIAdapter1, KitGetDesc1),
    WIDE64(IDXGIAdapter2, KitGetDesc2))
const GUID id64_IDXGIAdapter3 = {0x645967a4, 0x1392, 0x4310, {0xa7, 0x98, 0x80, 0x53, 0xce, 0x3e, 0x93, 0xfd}};
INTERFACE64(IDXGIAdapter3, &id64_IDXGIAdapter3,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent),
    METHOD64(IDXGIAdapter, EnumOutputs), WIDE64(IDXGIAdapter, KitGetDesc), METHOD64(IDXGIAdapter, CheckInterfaceSupport), WIDE64(IDXGIAdapter1, KitGetDesc1),
    WIDE64(IDXGIAdapter2, KitGetDesc2), METHOD64(IDXGIAdapter3, RegisterHardwareContentProtectionTeardownStatusEvent),
    METHOD64(IDXGIAdapter3, UnregisterHardwareContentProtectionTeardownStatus), METHOD64(IDXGIAdapter3, QueryVideoMemoryInfo),
    METHOD64(IDXGIAdapter3, SetVideoMemoryReservation), METHOD64(IDXGIAdapter3, RegisterVideoMemoryBudgetChangeNotificationEvent),
    METHOD64(IDXGIAdapter3, UnregisterVideoMemoryBudgetChangeNotification))
const GUID id64_IDXGISwapChain = {0x310d36a0, 0xd2e7, 0x4c0a, {0xaa, 0x04, 0x6a, 0x9d, 0x23, 0xb8, 0x88, 0x6a}};
INTERFACE64(IDXGISwapChain, &id64_IDXGISwapChain,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent),
    METHOD64(IDXGIDeviceSubObject, GetDevice), METHOD64(IDXGISwapChain, Present), METHOD64(IDXGISwapChain, GetBuffer),
    METHOD64(IDXGISwapChain, SetFullscreenState), METHOD64(IDXGISwapChain, GetFullscreenState), METHOD64(IDXGISwapChain, GetDesc),
    METHOD64(IDXGISwapChain, ResizeBuffers), METHOD64(IDXGISwapChain, ResizeTarget), METHOD64(IDXGISwapChain, GetContainingOutput),
    METHOD64(IDXGISwapChain, GetFrameStatistics), METHOD64(IDXGISwapChain, GetLastPresentCount))
const GUID id64_IDXGISwapChain1 = {0x790a45f7, 0x0d42, 0x4876, {0x98, 0x3a, 0x0a, 0x55, 0xcf, 0xe6, 0xf4, 0xaa}};
INTERFACE64(IDXGISwapChain1, &id64_IDXGISwapChain1,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent),
    METHOD64(IDXGIDeviceSubObject, GetDevice), METHOD64(IDXGISwapChain, Present), METHOD64(IDXGISwapChain, GetBuffer),
    METHOD64(IDXGISwapChain, SetFullscreenState), METHOD64(IDXGISwapChain, GetFullscreenState), METHOD64(IDXGISwapChain, GetDesc),
    METHOD64(IDXGISwapChain, ResizeBuffers), METHOD64(IDXGISwapChain, ResizeTarget), METHOD64(IDXGISwapChain, GetContainingOutput),
    METHOD64(IDXGISwapChain, GetFrameStatistics), METHOD64(IDXGISwapChain, GetLastPresentCount), METHOD64(IDXGISwapChain1, GetDesc1),
    METHOD64(IDXGISwapChain1, GetFullscreenDesc), METHOD64(IDXGISwapChain1, GetHwnd), METHOD64(IDXGISwapChain1, GetCoreWindow),
    METHOD64(IDXGISwapChain1, Present1), METHOD64(IDXGISwapChain1, IsTemporaryMonoSupported), METHOD64(IDXGISwapChain1, GetRestrictToOutput),
    METHOD64(IDXGISwapChain1, SetBackgroundColor), METHOD64(IDXGISwapChain1, GetBackgroundColor), METHOD64(IDXGISwapChain1, SetRotation),
    METHOD64(IDXGISwapChain1, GetRotation))
const GUID id64_IDXGISwapChain2 = {0xa8be2ac4, 0x199f, 0x4946, {0xb3, 0x31, 0x79, 0x59, 0x9f, 0xb9, 0x8d, 0xe7}};
INTERFACE64(IDXGISwapChain2, &id64_IDXGISwapChain2,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent),
    METHOD64(IDXGIDeviceSubObject, GetDevice), METHOD64(IDXGISwapChain, Present), METHOD64(IDXGISwapChain, GetBuffer),
    METHOD64(IDXGISwapChain, SetFullscreenState), METHOD64(IDXGISwapChain, GetFullscreenState), METHOD64(IDXGISwapChain, GetDesc),
    METHOD64(IDXGISwapChain, ResizeBuffers), METHOD64(IDXGISwapChain, ResizeTarget), METHOD64(IDXGISwapChain, GetContainingOutput),
    METHOD64(IDXGISwapChain, GetFrameStatistics), METHOD64(IDXGISwapChain, GetLastPresentCount), METHOD64(IDXGISwapChain1, GetDesc1),
    METHOD64(IDXGISwapChain1, GetFullscreenDesc), METHOD64(IDXGISwapChain1, GetHwnd), METHOD64(IDXGISwapChain1, GetCoreWindow),
    METHOD64(IDXGISwapChain1, Present1), METHOD64(IDXGISwapChain1, IsTemporaryMonoSupported), METHOD64(IDXGISwapChain1, GetRestrictToOutput),
    METHOD64(IDXGISwapChain1, SetBackgroundColor), METHOD64(IDXGISwapChain1, GetBackgroundColor), METHOD64(IDXGISwapChain1, SetRotation),
    METHOD64(IDXGISwapChain1, GetRotation), METHOD64(IDXGISwapChain2, SetSourceSize), METHOD64(IDXGISwapChain2, GetSourceSize),
    METHOD64(IDXGISwapChain2, SetMaximumFrameLatency), METHOD64(IDXGISwapChain2, GetMaximumFrameLatency),
    WIDE64(IDXGISwapChain2, KitGetFrameLatencyWaitableObject), METHOD64(IDXGISwapChain2, SetMatrixTransform), METHOD64(IDXGISwapChain2, GetMatrixTransform))
const GUID id64_IDXGISwapChain3 = {0x94d99bdb, 0xf1f8, 0x4ab0, {0xb2, 0x36, 0x7d, 0xa0, 0x17, 0x0e, 0xda, 0xb1}};
INTERFACE64(IDXGISwapChain3, &id64_IDXGISwapChain3,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent),
    METHOD64(IDXGIDeviceSubObject, GetDevice), METHOD64(IDXGISwapChain, Present), METHOD64(IDXGISwapChain, GetBuffer),
    METHOD64(IDXGISwapChain, SetFullscreenState), METHOD64(IDXGISwapChain, GetFullscreenState), METHOD64(IDXGISwapChain, GetDesc),
    METHOD64(IDXGISwapChain, ResizeBuffers), METHOD64(IDXGISwapChain, ResizeTarget), METHOD64(IDXGISwapChain, GetContainingOutput),
    METHOD64(IDXGISwapChain, GetFrameStatistics), METHOD64(IDXGISwapChain, GetLastPresentCount), METHOD64(IDXGISwapChain1, GetDesc1),
    METHOD64(IDXGISwapChain1, GetFullscreenDesc), METHOD64(IDXGISwapChain1, GetHwnd), METHOD64(IDXGISwapChain1, GetCoreWindow),
    METHOD64(IDXGISwapChain1, Present1), METHOD64(IDXGISwapChain1, IsTemporaryMonoSupported), METHOD64(IDXGISwapChain1, GetRestrictToOutput),
    METHOD64(IDXGISwapChain1, SetBackgroundColor), METHOD64(IDXGISwapChain1, GetBackgroundColor), METHOD64(IDXGISwapChain1, SetRotation),
    METHOD64(IDXGISwapChain1, GetRotation), METHOD64(IDXGISwapChain2, SetSourceSize), METHOD64(IDXGISwapChain2, GetSourceSize),
    METHOD64(IDXGISwapChain2, SetMaximumFrameLatency), METHOD64(IDXGISwapChain2, GetMaximumFrameLatency),
    WIDE64(IDXGISwapChain2, KitGetFrameLatencyWaitableObject), METHOD64(IDXGISwapChain2, SetMatrixTransform), METHOD64(IDXGISwapChain2, GetMatrixTransform),
    METHOD64(IDXGISwapChain3, GetCurrentBackBufferIndex), METHOD64(IDXGISwapChain3, CheckColorSpaceSupport), METHOD64(IDXGISwapChain3, SetColorSpace1),
    METHOD64(IDXGISwapChain3, ResizeBuffers1))
const GUID id64_IDXGIFactory = {0x7b7166ec, 0x21c7, 0x44ae, {0xb2, 0x1a, 0xc9, 0xae, 0x32, 0x1a, 0xe3, 0x69}};
INTERFACE64(IDXGIFactory, &id64_IDXGIFactory,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent),
    METHOD64(IDXGIFactory, EnumAdapters), METHOD64(IDXGIFactory, MakeWindowAssociation), METHOD64(IDXGIFactory, GetWindowAssociation),
    METHOD64(IDXGIFactory, CreateSwapChain), METHOD64(IDXGIFactory, CreateSoftwareAdapter))
const GUID id64_IDXGIFactory1 = {0x770aae78, 0xf26f, 0x4dba, {0xa8, 0x29, 0x25, 0x3c, 0x83, 0xd1, 0xb3, 0x87}};
INTERFACE64(IDXGIFactory1, &id64_IDXGIFactory1,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent),
    METHOD64(IDXGIFactory, EnumAdapters), METHOD64(IDXGIFactory, MakeWindowAssociation), METHOD64(IDXGIFactory, GetWindowAssociation),
    METHOD64(IDXGIFactory, CreateSwapChain), METHOD64(IDXGIFactory, CreateSoftwareAdapter), METHOD64(IDXGIFactory1, EnumAdapters1),
    METHOD64(IDXGIFactory1, IsCurrent))
const GUID id64_IDXGIFactory2 = {0x50c83a1c, 0xe072, 0x4c48, {0x87, 0xb0, 0x36, 0x30, 0xfa, 0x36, 0xa6, 0xd0}};
INTERFACE64(IDXGIFactory2, &id64_IDXGIFactory2,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent),
    METHOD64(IDXGIFactory, EnumAdapters), METHOD64(IDXGIFactory, MakeWindowAssociation), METHOD64(IDXGIFactory, GetWindowAssociation),
    METHOD64(IDXGIFactory, CreateSwapChain), METHOD64(IDXGIFactory, CreateSoftwareAdapter), METHOD64(IDXGIFactory1, EnumAdapters1),
    METHOD64(IDXGIFactory1, IsCurrent), METHOD64(IDXGIFactory2, IsWindowedStereoEnabled), METHOD64(IDXGIFactory2, CreateSwapChainForHwnd),
    METHOD64(IDXGIFactory2, CreateSwapChainForCoreWindow), METHOD64(IDXGIFactory2, GetSharedResourceAdapterLuid),
    METHOD64(IDXGIFactory2, RegisterStereoStatusWindow), METHOD64(IDXGIFactory2, RegisterStereoStatusEvent), METHOD64(IDXGIFactory2, UnregisterStereoStatus),
    METHOD64(IDXGIFactory2, RegisterOcclusionStatusWindow), METHOD64(IDXGIFactory2, RegisterOcclusionStatusEvent),
    METHOD64(IDXGIFactory2, UnregisterOcclusionStatus), METHOD64(IDXGIFactory2, CreateSwapChainForComposition))
const GUID id64_IDXGIFactory3 = {0x25483823, 0xcd46, 0x4c7d, {0x86, 0xca, 0x47, 0xaa, 0x95, 0xb8, 0x37, 0xbd}};
INTERFACE64(IDXGIFactory3, &id64_IDXGIFactory3,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent),
    METHOD64(IDXGIFactory, EnumAdapters), METHOD64(IDXGIFactory, MakeWindowAssociation), METHOD64(IDXGIFactory, GetWindowAssociation),
    METHOD64(IDXGIFactory, CreateSwapChain), METHOD64(IDXGIFactory, CreateSoftwareAdapter), METHOD64(IDXGIFactory1, EnumAdapters1),
    METHOD64(IDXGIFactory1, IsCurrent), METHOD64(IDXGIFactory2, IsWindowedStereoEnabled), METHOD64(IDXGIFactory2, CreateSwapChainForHwnd),
    METHOD64(IDXGIFactory2, CreateSwapChainForCoreWindow), METHOD64(IDXGIFactory2, GetSharedResourceAdapterLuid),
    METHOD64(IDXGIFactory2, RegisterStereoStatusWindow), METHOD64(IDXGIFactory2, RegisterStereoStatusEvent), METHOD64(IDXGIFactory2, UnregisterStereoStatus),
    METHOD64(IDXGIFactory2, RegisterOcclusionStatusWindow), METHOD64(IDXGIFactory2, RegisterOcclusionStatusEvent),
    METHOD64(IDXGIFactory2, UnregisterOcclusionStatus), METHOD64(IDXGIFactory2, CreateSwapChainForComposition), METHOD64(IDXGIFactory3, GetCreationFlags))
const GUID id64_IDXGIFactory4 = {0x1bc6ea02, 0xef36, 0x464f, {0xbf, 0x0c, 0x21, 0xca, 0x39, 0xe5, 0x16, 0x8a}};
INTERFACE64(IDXGIFactory4, &id64_IDXGIFactory4,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent),
    METHOD64(IDXGIFactory, EnumAdapters), METHOD64(IDXGIFactory, MakeWindowAssociation), METHOD64(IDXGIFactory, GetWindowAssociation),
    METHOD64(IDXGIFactory, CreateSwapChain), METHOD64(IDXGIFactory, CreateSoftwareAdapter), METHOD64(IDXGIFactory1, EnumAdapters1),
    METHOD64(IDXGIFactory1, IsCurrent), METHOD64(IDXGIFactory2, IsWindowedStereoEnabled), METHOD64(IDXGIFactory2, CreateSwapChainForHwnd),
    METHOD64(IDXGIFactory2, CreateSwapChainForCoreWindow), METHOD64(IDXGIFactory2, GetSharedResourceAdapterLuid),
    METHOD64(IDXGIFactory2, RegisterStereoStatusWindow), METHOD64(IDXGIFactory2, RegisterStereoStatusEvent), METHOD64(IDXGIFactory2, UnregisterStereoStatus),
    METHOD64(IDXGIFactory2, RegisterOcclusionStatusWindow), METHOD64(IDXGIFactory2, RegisterOcclusionStatusEvent),
    METHOD64(IDXGIFactory2, UnregisterOcclusionStatus), METHOD64(IDXGIFactory2, CreateSwapChainForComposition), METHOD64(IDXGIFactory3, GetCreationFlags),
    METHOD64(IDXGIFactory4, EnumAdapterByLuid), METHOD64(IDXGIFactory4, EnumWarpAdapter))
const GUID id64_IDXGIFactory5 = {0x7632e1f5, 0xee65, 0x4dca, {0x87, 0xfd, 0x84, 0xcd, 0x75, 0xf8, 0x83, 0x8d}};
INTERFACE64(IDXGIFactory5, &id64_IDXGIFactory5,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent),
    METHOD64(IDXGIFactory, EnumAdapters), METHOD64(IDXGIFactory, MakeWindowAssociation), METHOD64(IDXGIFactory, GetWindowAssociation),
    METHOD64(IDXGIFactory, CreateSwapChain), METHOD64(IDXGIFactory, CreateSoftwareAdapter), METHOD64(IDXGIFactory1, EnumAdapters1),
    METHOD64(IDXGIFactory1, IsCurrent), METHOD64(IDXGIFactory2, IsWindowedStereoEnabled), METHOD64(IDXGIFactory2, CreateSwapChainForHwnd),
    METHOD64(IDXGIFactory2, CreateSwapChainForCoreWindow), METHOD64(IDXGIFactory2, GetSharedResourceAdapterLuid),
    METHOD64(IDXGIFactory2, RegisterStereoStatusWindow), METHOD64(IDXGIFactory2, RegisterStereoStatusEvent), METHOD64(IDXGIFactory2, UnregisterStereoStatus),
    METHOD64(IDXGIFactory2, RegisterOcclusionStatusWindow), METHOD64(IDXGIFactory2, RegisterOcclusionStatusEvent),
    METHOD64(IDXGIFactory2, UnregisterOcclusionStatus), METHOD64(IDXGIFactory2, CreateSwapChainForComposition), METHOD64(IDXGIFactory3, GetCreationFlags),
    METHOD64(IDXGIFactory4, EnumAdapterByLuid), METHOD64(IDXGIFactory4, EnumWarpAdapter), METHOD64(IDXGIFactory5, CheckFeatureSupport))
const GUID id64_IDXGIFactory6 = {0xc1b6694f, 0xff09, 0x44a9, {0xb0, 0x3c, 0x77, 0x90, 0x0a, 0x0a, 0x1d, 0x17}};
INTERFACE64(IDXGIFactory6, &id64_IDXGIFactory6,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent),
    METHOD64(IDXGIFactory, EnumAdapters), METHOD64(IDXGIFactory, MakeWindowAssociation), METHOD64(IDXGIFactory, GetWindowAssociation),
    METHOD64(IDXGIFactory, CreateSwapChain), METHOD64(IDXGIFactory, CreateSoftwareAdapter), METHOD64(IDXGIFactory1, EnumAdapters1),
    METHOD64(IDXGIFactory1, IsCurrent), METHOD64(IDXGIFactory2, IsWindowedStereoEnabled), METHOD64(IDXGIFactory2, CreateSwapChainForHwnd),
    METHOD64(IDXGIFactory2, CreateSwapChainForCoreWindow), METHOD64(IDXGIFactory2, GetSharedResourceAdapterLuid),
    METHOD64(IDXGIFactory2, RegisterStereoStatusWindow), METHOD64(IDXGIFactory2, RegisterStereoStatusEvent), METHOD64(IDXGIFactory2, UnregisterStereoStatus),
    METHOD64(IDXGIFactory2, RegisterOcclusionStatusWindow), METHOD64(IDXGIFactory2, RegisterOcclusionStatusEvent),
    METHOD64(IDXGIFactory2, UnregisterOcclusionStatus), METHOD64(IDXGIFactory2, CreateSwapChainForComposition), METHOD64(IDXGIFactory3, GetCreationFlags),
    METHOD64(IDXGIFactory4, EnumAdapterByLuid), METHOD64(IDXGIFactory4, EnumWarpAdapter), METHOD64(IDXGIFactory5, CheckFeatureSupport),
    METHOD64(IDXGIFactory6, EnumAdapterByGpuPreference))
const GUID id64_IDXGIFactory7 = {0xa4966eed, 0x76db, 0x44da, {0x84, 0xc1, 0xee, 0x9a, 0x7a, 0xfb, 0x20, 0xa8}};
INTERFACE64(IDXGIFactory7, &id64_IDXGIFactory7,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent),
    METHOD64(IDXGIFactory, EnumAdapters), METHOD64(IDXGIFactory, MakeWindowAssociation), METHOD64(IDXGIFactory, GetWindowAssociation),
    METHOD64(IDXGIFactory, CreateSwapChain), METHOD64(IDXGIFactory, CreateSoftwareAdapter), METHOD64(IDXGIFactory1, EnumAdapters1),
    METHOD64(IDXGIFactory1, IsCurrent), METHOD64(IDXGIFactory2, IsWindowedStereoEnabled), METHOD64(IDXGIFactory2, CreateSwapChainForHwnd),
    METHOD64(IDXGIFactory2, CreateSwapChainForCoreWindow), METHOD64(IDXGIFactory2, GetSharedResourceAdapterLuid),
    METHOD64(IDXGIFactory2, RegisterStereoStatusWindow), METHOD64(IDXGIFactory2, RegisterStereoStatusEvent), METHOD64(IDXGIFactory2, UnregisterStereoStatus),
    METHOD64(IDXGIFactory2, RegisterOcclusionStatusWindow), METHOD64(IDXGIFactory2, RegisterOcclusionStatusEvent),
    METHOD64(IDXGIFactory2, UnregisterOcclusionStatus), METHOD64(IDXGIFactory2, CreateSwapChainForComposition), METHOD64(IDXGIFactory3, GetCreationFlags),
    METHOD64(IDXGIFactory4, EnumAdapterByLuid), METHOD64(IDXGIFactory4, EnumWarpAdapter), METHOD64(IDXGIFactory5, CheckFeatureSupport),
    METHOD64(IDXGIFactory6, EnumAdapterByGpuPreference), METHOD64(IDXGIFactory7, RegisterAdaptersChangedEvent),
    METHOD64(IDXGIFactory7, UnregisterAdaptersChangedEvent))
const GUID id64_IDXGISurface = {0xcafcb56c, 0x6ac3, 0x4889, {0xbf, 0x47, 0x9e, 0x23, 0xbb, 0xd2, 0x60, 0xec}};
INTERFACE64(IDXGISurface, &id64_IDXGISurface,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent),
    METHOD64(IDXGIDeviceSubObject, GetDevice), METHOD64(IDXGISurface, GetDesc), METHOD64(IDXGISurface, Map), METHOD64(IDXGISurface, Unmap))
const GUID id64_IDXGISurface1 = {0x4ae63092, 0x6327, 0x4c1b, {0x80, 0xae, 0xbf, 0xe1, 0x2e, 0xa3, 0x2b, 0x86}};
INTERFACE64(IDXGISurface1, &id64_IDXGISurface1,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent),
    METHOD64(IDXGIDeviceSubObject, GetDevice), METHOD64(IDXGISurface, GetDesc), METHOD64(IDXGISurface, Map), METHOD64(IDXGISurface, Unmap),
    METHOD64(IDXGISurface1, GetDC), METHOD64(IDXGISurface1, ReleaseDC))
const GUID id64_IDXGIResource = {0x035f3ab4, 0x482e, 0x4e50, {0xb4, 0x1f, 0x8a, 0x7f, 0x8b, 0xd8, 0x96, 0x0b}};
INTERFACE64(IDXGIResource, &id64_IDXGIResource,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent),
    METHOD64(IDXGIDeviceSubObject, GetDevice), METHOD64(IDXGIResource, GetSharedHandle), METHOD64(IDXGIResource, GetUsage),
    METHOD64(IDXGIResource, SetEvictionPriority), METHOD64(IDXGIResource, GetEvictionPriority))
const GUID id64_IDXGIDevice = {0x54ec77fa, 0x1377, 0x44e6, {0x8c, 0x32, 0x88, 0xfd, 0x5f, 0x44, 0xc8, 0x4c}};
INTERFACE64(IDXGIDevice, &id64_IDXGIDevice,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent), METHOD64(IDXGIDevice, GetAdapter),
    METHOD64(IDXGIDevice, CreateSurface), METHOD64(IDXGIDevice, QueryResourceResidency), METHOD64(IDXGIDevice, SetGPUThreadPriority),
    METHOD64(IDXGIDevice, GetGPUThreadPriority))
const GUID id64_IDXGIDevice1 = {0x77db970f, 0x6276, 0x48ba, {0xba, 0x28, 0x07, 0x01, 0x43, 0xb4, 0x39, 0x2c}};
INTERFACE64(IDXGIDevice1, &id64_IDXGIDevice1,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent), METHOD64(IDXGIDevice, GetAdapter),
    METHOD64(IDXGIDevice, CreateSurface), METHOD64(IDXGIDevice, QueryResourceResidency), METHOD64(IDXGIDevice, SetGPUThreadPriority),
    METHOD64(IDXGIDevice, GetGPUThreadPriority), METHOD64(IDXGIDevice1, SetMaximumFrameLatency), METHOD64(IDXGIDevice1, GetMaximumFrameLatency))
const GUID id64_IDXGIKeyedMutex = {0x9d8e1289, 0xd7b3, 0x465f, {0x81, 0x26, 0x25, 0x0e, 0x34, 0x9a, 0xf8, 0x5d}};
INTERFACE64(IDXGIKeyedMutex, &id64_IDXGIKeyedMutex,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent),
    METHOD64(IDXGIDeviceSubObject, GetDevice), METHOD64(IDXGIKeyedMutex, AcquireSync), METHOD64(IDXGIKeyedMutex, ReleaseSync))
const GUID id64_IDXGIOutput1 = {0x00cddea8, 0x939b, 0x4b83, {0xa3, 0x40, 0xa6, 0x85, 0x22, 0x66, 0x66, 0xcc}};
INTERFACE64(IDXGIOutput1, &id64_IDXGIOutput1,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent), WIDE64(IDXGIOutput, KitGetDesc),
    METHOD64(IDXGIOutput, GetDisplayModeList), METHOD64(IDXGIOutput, FindClosestMatchingMode), METHOD64(IDXGIOutput, WaitForVBlank),
    METHOD64(IDXGIOutput, TakeOwnership), METHOD64(IDXGIOutput, ReleaseOwnership), METHOD64(IDXGIOutput, GetGammaControlCapabilities),
    METHOD64(IDXGIOutput, SetGammaControl), METHOD64(IDXGIOutput, GetGammaControl), METHOD64(IDXGIOutput, SetDisplaySurface),
    METHOD64(IDXGIOutput, GetDisplaySurfaceData), METHOD64(IDXGIOutput, GetFrameStatistics), METHOD64(IDXGIOutput1, GetDisplayModeList1),
    METHOD64(IDXGIOutput1, FindClosestMatchingMode1), METHOD64(IDXGIOutput1, GetDisplaySurfaceData1), METHOD64(IDXGIOutput1, DuplicateOutput))
const GUID id64_IDXGIOutput2 = {0x595e39d1, 0x2724, 0x4663, {0x99, 0xb1, 0xda, 0x96, 0x9d, 0xe2, 0x83, 0x64}};
INTERFACE64(IDXGIOutput2, &id64_IDXGIOutput2,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent), WIDE64(IDXGIOutput, KitGetDesc),
    METHOD64(IDXGIOutput, GetDisplayModeList), METHOD64(IDXGIOutput, FindClosestMatchingMode), METHOD64(IDXGIOutput, WaitForVBlank),
    METHOD64(IDXGIOutput, TakeOwnership), METHOD64(IDXGIOutput, ReleaseOwnership), METHOD64(IDXGIOutput, GetGammaControlCapabilities),
    METHOD64(IDXGIOutput, SetGammaControl), METHOD64(IDXGIOutput, GetGammaControl), METHOD64(IDXGIOutput, SetDisplaySurface),
    METHOD64(IDXGIOutput, GetDisplaySurfaceData), METHOD64(IDXGIOutput, GetFrameStatistics), METHOD64(IDXGIOutput1, GetDisplayModeList1),
    METHOD64(IDXGIOutput1, FindClosestMatchingMode1), METHOD64(IDXGIOutput1, GetDisplaySurfaceData1), METHOD64(IDXGIOutput1, DuplicateOutput),
    METHOD64(IDXGIOutput2, SupportsOverlays))
const GUID id64_IDXGIOutput3 = {0x8a6bb301, 0x7e7e, 0x41f4, {0xa8, 0xe0, 0x5b, 0x32, 0xf7, 0xf9, 0x9b, 0x18}};
INTERFACE64(IDXGIOutput3, &id64_IDXGIOutput3,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent), WIDE64(IDXGIOutput, KitGetDesc),
    METHOD64(IDXGIOutput, GetDisplayModeList), METHOD64(IDXGIOutput, FindClosestMatchingMode), METHOD64(IDXGIOutput, WaitForVBlank),
    METHOD64(IDXGIOutput, TakeOwnership), METHOD64(IDXGIOutput, ReleaseOwnership), METHOD64(IDXGIOutput, GetGammaControlCapabilities),
    METHOD64(IDXGIOutput, SetGammaControl), METHOD64(IDXGIOutput, GetGammaControl), METHOD64(IDXGIOutput, SetDisplaySurface),
    METHOD64(IDXGIOutput, GetDisplaySurfaceData), METHOD64(IDXGIOutput, GetFrameStatistics), METHOD64(IDXGIOutput1, GetDisplayModeList1),
    METHOD64(IDXGIOutput1, FindClosestMatchingMode1), METHOD64(IDXGIOutput1, GetDisplaySurfaceData1), METHOD64(IDXGIOutput1, DuplicateOutput),
    METHOD64(IDXGIOutput2, SupportsOverlays), METHOD64(IDXGIOutput3, CheckOverlaySupport))
const GUID id64_IDXGIOutput4 = {0xdc7dca35, 0x2196, 0x414d, {0x9f, 0x53, 0x61, 0x78, 0x84, 0x03, 0x2a, 0x60}};
INTERFACE64(IDXGIOutput4, &id64_IDXGIOutput4,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent), WIDE64(IDXGIOutput, KitGetDesc),
    METHOD64(IDXGIOutput, GetDisplayModeList), METHOD64(IDXGIOutput, FindClosestMatchingMode), METHOD64(IDXGIOutput, WaitForVBlank),
    METHOD64(IDXGIOutput, TakeOwnership), METHOD64(IDXGIOutput, ReleaseOwnership), METHOD64(IDXGIOutput, GetGammaControlCapabilities),
    METHOD64(IDXGIOutput, SetGammaControl), METHOD64(IDXGIOutput, GetGammaControl), METHOD64(IDXGIOutput, SetDisplaySurface),
    METHOD64(IDXGIOutput, GetDisplaySurfaceData), METHOD64(IDXGIOutput, GetFrameStatistics), METHOD64(IDXGIOutput1, GetDisplayModeList1),
    METHOD64(IDXGIOutput1, FindClosestMatchingMode1), METHOD64(IDXGIOutput1, GetDisplaySurfaceData1), METHOD64(IDXGIOutput1, DuplicateOutput),
    METHOD64(IDXGIOutput2, SupportsOverlays), METHOD64(IDXGIOutput3, CheckOverlaySupport), METHOD64(IDXGIOutput4, CheckOverlayColorSpaceSupport))
const GUID id64_IDXGIOutput5 = {0x80a07424, 0xab52, 0x42eb, {0x83, 0x3c, 0x0c, 0x42, 0xfd, 0x28, 0x2d, 0x98}};
INTERFACE64(IDXGIOutput5, &id64_IDXGIOutput5,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent), WIDE64(IDXGIOutput, KitGetDesc),
    METHOD64(IDXGIOutput, GetDisplayModeList), METHOD64(IDXGIOutput, FindClosestMatchingMode), METHOD64(IDXGIOutput, WaitForVBlank),
    METHOD64(IDXGIOutput, TakeOwnership), METHOD64(IDXGIOutput, ReleaseOwnership), METHOD64(IDXGIOutput, GetGammaControlCapabilities),
    METHOD64(IDXGIOutput, SetGammaControl), METHOD64(IDXGIOutput, GetGammaControl), METHOD64(IDXGIOutput, SetDisplaySurface),
    METHOD64(IDXGIOutput, GetDisplaySurfaceData), METHOD64(IDXGIOutput, GetFrameStatistics), METHOD64(IDXGIOutput1, GetDisplayModeList1),
    METHOD64(IDXGIOutput1, FindClosestMatchingMode1), METHOD64(IDXGIOutput1, GetDisplaySurfaceData1), METHOD64(IDXGIOutput1, DuplicateOutput),
    METHOD64(IDXGIOutput2, SupportsOverlays), METHOD64(IDXGIOutput3, CheckOverlaySupport), METHOD64(IDXGIOutput4, CheckOverlayColorSpaceSupport),
    METHOD64(IDXGIOutput5, DuplicateOutput1))
const GUID id64_IDXGIOutput6 = {0x068346e8, 0xaaec, 0x4b84, {0xad, 0xd7, 0x13, 0x7f, 0x51, 0x3f, 0x77, 0xa1}};
INTERFACE64(IDXGIOutput6, &id64_IDXGIOutput6,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent), WIDE64(IDXGIOutput, KitGetDesc),
    METHOD64(IDXGIOutput, GetDisplayModeList), METHOD64(IDXGIOutput, FindClosestMatchingMode), METHOD64(IDXGIOutput, WaitForVBlank),
    METHOD64(IDXGIOutput, TakeOwnership), METHOD64(IDXGIOutput, ReleaseOwnership), METHOD64(IDXGIOutput, GetGammaControlCapabilities),
    METHOD64(IDXGIOutput, SetGammaControl), METHOD64(IDXGIOutput, GetGammaControl), METHOD64(IDXGIOutput, SetDisplaySurface),
    METHOD64(IDXGIOutput, GetDisplaySurfaceData), METHOD64(IDXGIOutput, GetFrameStatistics), METHOD64(IDXGIOutput1, GetDisplayModeList1),
    METHOD64(IDXGIOutput1, FindClosestMatchingMode1), METHOD64(IDXGIOutput1, GetDisplaySurfaceData1), METHOD64(IDXGIOutput1, DuplicateOutput),
    METHOD64(IDXGIOutput2, SupportsOverlays), METHOD64(IDXGIOutput3, CheckOverlaySupport), METHOD64(IDXGIOutput4, CheckOverlayColorSpaceSupport),
    METHOD64(IDXGIOutput5, DuplicateOutput1), WIDE64(IDXGIOutput6, KitGetDesc1), METHOD64(IDXGIOutput6, CheckHardwareCompositionSupport))
const GUID id64_IDXGIAdapter4 = {0x3c8d99d1, 0x4fbf, 0x4181, {0xa8, 0x2c, 0xaf, 0x66, 0xbf, 0x7b, 0xd2, 0x4e}};
INTERFACE64(IDXGIAdapter4, &id64_IDXGIAdapter4,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent),
    METHOD64(IDXGIAdapter, EnumOutputs), WIDE64(IDXGIAdapter, KitGetDesc), METHOD64(IDXGIAdapter, CheckInterfaceSupport), WIDE64(IDXGIAdapter1, KitGetDesc1),
    WIDE64(IDXGIAdapter2, KitGetDesc2), METHOD64(IDXGIAdapter3, RegisterHardwareContentProtectionTeardownStatusEvent),
    METHOD64(IDXGIAdapter3, UnregisterHardwareContentProtectionTeardownStatus), METHOD64(IDXGIAdapter3, QueryVideoMemoryInfo),
    METHOD64(IDXGIAdapter3, SetVideoMemoryReservation), METHOD64(IDXGIAdapter3, RegisterVideoMemoryBudgetChangeNotificationEvent),
    METHOD64(IDXGIAdapter3, UnregisterVideoMemoryBudgetChangeNotification), WIDE64(IDXGIAdapter4, KitGetDesc3))
const GUID id64_IDXGISwapChain4 = {0x3d585d5a, 0xbd4a, 0x489e, {0xb1, 0xf4, 0x3d, 0xbc, 0xb6, 0x45, 0x2f, 0xfb}};
INTERFACE64(IDXGISwapChain4, &id64_IDXGISwapChain4,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(IDXGIObject, SetPrivateData),
    METHOD64(IDXGIObject, SetPrivateDataInterface), METHOD64(IDXGIObject, GetPrivateData), METHOD64(IDXGIObject, GetParent),
    METHOD64(IDXGIDeviceSubObject, GetDevice), METHOD64(IDXGISwapChain, Present), METHOD64(IDXGISwapChain, GetBuffer),
    METHOD64(IDXGISwapChain, SetFullscreenState), METHOD64(IDXGISwapChain, GetFullscreenState), METHOD64(IDXGISwapChain, GetDesc),
    METHOD64(IDXGISwapChain, ResizeBuffers), METHOD64(IDXGISwapChain, ResizeTarget), METHOD64(IDXGISwapChain, GetContainingOutput),
    METHOD64(IDXGISwapChain, GetFrameStatistics), METHOD64(IDXGISwapChain, GetLastPresentCount), METHOD64(IDXGISwapChain1, GetDesc1),
    METHOD64(IDXGISwapChain1, GetFullscreenDesc), METHOD64(IDXGISwapChain1, GetHwnd), METHOD64(IDXGISwapChain1, GetCoreWindow),
    METHOD64(IDXGISwapChain1, Present1), METHOD64(IDXGISwapChain1, IsTemporaryMonoSupported), METHOD64(IDXGISwapChain1, GetRestrictToOutput),
    METHOD64(IDXGISwapChain1, SetBackgroundColor), METHOD64(IDXGISwapChain1, GetBackgroundColor), METHOD64(IDXGISwapChain1, SetRotation),
    METHOD64(IDXGISwapChain1, GetRotation), METHOD64(IDXGISwapChain2, SetSourceSize), METHOD64(IDXGISwapChain2, GetSourceSize),
    METHOD64(IDXGISwapChain2, SetMaximumFrameLatency), METHOD64(IDXGISwapChain2, GetMaximumFrameLatency),
    WIDE64(IDXGISwapChain2, KitGetFrameLatencyWaitableObject), METHOD64(IDXGISwapChain2, SetMatrixTransform), METHOD64(IDXGISwapChain2, GetMatrixTransform),
    METHOD64(IDXGISwapChain3, GetCurrentBackBufferIndex), METHOD64(IDXGISwapChain3, CheckColorSpaceSupport), METHOD64(IDXGISwapChain3, SetColorSpace1),
    METHOD64(IDXGISwapChain3, ResizeBuffers1), METHOD64(IDXGISwapChain4, SetHDRMetaData))
const GUID id64_ID3D11DeviceChild = {0x1841e5c8, 0x16b0, 0x489b, {0xbc, 0xc8, 0x44, 0xcf, 0xb0, 0xd5, 0xde, 0xae}};
INTERFACE64(ID3D11DeviceChild, &id64_ID3D11DeviceChild,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface))
const GUID id64_ID3D11Resource = {0xdc8e63f3, 0xd12b, 0x4952, {0xb4, 0x7b, 0x5e, 0x45, 0x02, 0x6a, 0x86, 0x2d}};
INTERFACE64(ID3D11Resource, &id64_ID3D11Resource,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11Resource, GetType), METHOD64(ID3D11Resource, SetEvictionPriority), METHOD64(ID3D11Resource, GetEvictionPriority))
const GUID id64_ID3D11Buffer = {0x48570b85, 0xd1ee, 0x4fcd, {0xa2, 0x50, 0xeb, 0x35, 0x07, 0x22, 0xb0, 0x37}};
INTERFACE64(ID3D11Buffer, &id64_ID3D11Buffer,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11Resource, GetType), METHOD64(ID3D11Resource, SetEvictionPriority), METHOD64(ID3D11Resource, GetEvictionPriority),
    METHOD64(ID3D11Buffer, GetDesc))
const GUID id64_ID3D11Texture1D = {0xf8fb5c27, 0xc6b3, 0x4f75, {0xa4, 0xc8, 0x43, 0x9a, 0xf2, 0xef, 0x56, 0x4c}};
INTERFACE64(ID3D11Texture1D, &id64_ID3D11Texture1D,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11Resource, GetType), METHOD64(ID3D11Resource, SetEvictionPriority), METHOD64(ID3D11Resource, GetEvictionPriority),
    METHOD64(ID3D11Texture1D, GetDesc))
const GUID id64_ID3D11Texture2D = {0x6f15aaf2, 0xd208, 0x4e89, {0x9a, 0xb4, 0x48, 0x95, 0x35, 0xd3, 0x4f, 0x9c}};
INTERFACE64(ID3D11Texture2D, &id64_ID3D11Texture2D,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11Resource, GetType), METHOD64(ID3D11Resource, SetEvictionPriority), METHOD64(ID3D11Resource, GetEvictionPriority),
    METHOD64(ID3D11Texture2D, GetDesc))
const GUID id64_ID3D11Texture2D1 = {0x51218251, 0x1e33, 0x4617, {0x9c, 0xcb, 0x4d, 0x3a, 0x43, 0x67, 0xe7, 0xbb}};
INTERFACE64(ID3D11Texture2D1, &id64_ID3D11Texture2D1,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11Resource, GetType), METHOD64(ID3D11Resource, SetEvictionPriority), METHOD64(ID3D11Resource, GetEvictionPriority),
    METHOD64(ID3D11Texture2D, GetDesc), METHOD64(ID3D11Texture2D1, GetDesc1))
const GUID id64_ID3D11Texture3D = {0x037e866e, 0xf56d, 0x4357, {0xa8, 0xaf, 0x9d, 0xab, 0xbe, 0x6e, 0x25, 0x0e}};
INTERFACE64(ID3D11Texture3D, &id64_ID3D11Texture3D,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11Resource, GetType), METHOD64(ID3D11Resource, SetEvictionPriority), METHOD64(ID3D11Resource, GetEvictionPriority),
    METHOD64(ID3D11Texture3D, GetDesc))
const GUID id64_ID3D11Texture3D1 = {0x0c711683, 0x2853, 0x4846, {0x9b, 0xb0, 0xf3, 0xe6, 0x06, 0x39, 0xe4, 0x6a}};
INTERFACE64(ID3D11Texture3D1, &id64_ID3D11Texture3D1,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11Resource, GetType), METHOD64(ID3D11Resource, SetEvictionPriority), METHOD64(ID3D11Resource, GetEvictionPriority),
    METHOD64(ID3D11Texture3D, GetDesc), METHOD64(ID3D11Texture3D1, GetDesc1))
const GUID id64_ID3D11View = {0x839d1216, 0xbb2e, 0x412b, {0xb7, 0xf4, 0xa9, 0xdb, 0xeb, 0xe0, 0x8e, 0xd1}};
INTERFACE64(ID3D11View, &id64_ID3D11View,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11View, GetResource))
const GUID id64_ID3D11ShaderResourceView = {0xb0e06fe0, 0x8192, 0x4e1a, {0xb1, 0xca, 0x36, 0xd7, 0x41, 0x47, 0x10, 0xb2}};
INTERFACE64(ID3D11ShaderResourceView, &id64_ID3D11ShaderResourceView,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11View, GetResource), METHOD64(ID3D11ShaderResourceView, GetDesc))
const GUID id64_ID3D11ShaderResourceView1 = {0x91308b87, 0x9040, 0x411d, {0x8c, 0x67, 0xc3, 0x92, 0x53, 0xce, 0x38, 0x02}};
INTERFACE64(ID3D11ShaderResourceView1, &id64_ID3D11ShaderResourceView1,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11View, GetResource), METHOD64(ID3D11ShaderResourceView, GetDesc), METHOD64(ID3D11ShaderResourceView1, GetDesc1))
const GUID id64_ID3D11RenderTargetView = {0xdfdba067, 0x0b8d, 0x4865, {0x87, 0x5b, 0xd7, 0xb4, 0x51, 0x6c, 0xc1, 0x64}};
INTERFACE64(ID3D11RenderTargetView, &id64_ID3D11RenderTargetView,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11View, GetResource), METHOD64(ID3D11RenderTargetView, GetDesc))
const GUID id64_ID3D11RenderTargetView1 = {0xffbe2e23, 0xf011, 0x418a, {0xac, 0x56, 0x5c, 0xee, 0xd7, 0xc5, 0xb9, 0x4b}};
INTERFACE64(ID3D11RenderTargetView1, &id64_ID3D11RenderTargetView1,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11View, GetResource), METHOD64(ID3D11RenderTargetView, GetDesc), METHOD64(ID3D11RenderTargetView1, GetDesc1))
const GUID id64_ID3D11DepthStencilView = {0x9fdac92a, 0x1876, 0x48c3, {0xaf, 0xad, 0x25, 0xb9, 0x4f, 0x84, 0xa9, 0xb6}};
INTERFACE64(ID3D11DepthStencilView, &id64_ID3D11DepthStencilView,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11View, GetResource), METHOD64(ID3D11DepthStencilView, GetDesc))
const GUID id64_ID3D11UnorderedAccessView = {0x28acf509, 0x7f5c, 0x48f6, {0x86, 0x11, 0xf3, 0x16, 0x01, 0x0a, 0x63, 0x80}};
INTERFACE64(ID3D11UnorderedAccessView, &id64_ID3D11UnorderedAccessView,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11View, GetResource), METHOD64(ID3D11UnorderedAccessView, GetDesc))
const GUID id64_ID3D11UnorderedAccessView1 = {0x7b3b6153, 0xa886, 0x4544, {0xab, 0x37, 0x65, 0x37, 0xc8, 0x50, 0x04, 0x03}};
INTERFACE64(ID3D11UnorderedAccessView1, &id64_ID3D11UnorderedAccessView1,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11View, GetResource), METHOD64(ID3D11UnorderedAccessView, GetDesc), METHOD64(ID3D11UnorderedAccessView1, GetDesc1))
const GUID id64_ID3D11VertexShader = {0x3b301d64, 0xd678, 0x4289, {0x88, 0x97, 0x22, 0xf8, 0x92, 0x8b, 0x72, 0xf3}};
INTERFACE64(ID3D11VertexShader, &id64_ID3D11VertexShader,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface))
const GUID id64_ID3D11HullShader = {0x8e5c6061, 0x628a, 0x4c8e, {0x82, 0x64, 0xbb, 0xe4, 0x5c, 0xb3, 0xd5, 0xdd}};
INTERFACE64(ID3D11HullShader, &id64_ID3D11HullShader,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface))
const GUID id64_ID3D11DomainShader = {0xf582c508, 0x0f36, 0x490c, {0x99, 0x77, 0x31, 0xee, 0xce, 0x26, 0x8c, 0xfa}};
INTERFACE64(ID3D11DomainShader, &id64_ID3D11DomainShader,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface))
const GUID id64_ID3D11GeometryShader = {0x38325b96, 0xeffb, 0x4022, {0xba, 0x02, 0x2e, 0x79, 0x5b, 0x70, 0x27, 0x5c}};
INTERFACE64(ID3D11GeometryShader, &id64_ID3D11GeometryShader,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface))
const GUID id64_ID3D11PixelShader = {0xea82e40d, 0x51dc, 0x4f33, {0x93, 0xd4, 0xdb, 0x7c, 0x91, 0x25, 0xae, 0x8c}};
INTERFACE64(ID3D11PixelShader, &id64_ID3D11PixelShader,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface))
const GUID id64_ID3D11ComputeShader = {0x4f5b196e, 0xc2bd, 0x495e, {0xbd, 0x01, 0x1f, 0xde, 0xd3, 0x8e, 0x49, 0x69}};
INTERFACE64(ID3D11ComputeShader, &id64_ID3D11ComputeShader,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface))
const GUID id64_ID3D11InputLayout = {0xe4819ddc, 0x4cf0, 0x4025, {0xbd, 0x26, 0x5d, 0xe8, 0x2a, 0x3e, 0x07, 0xb7}};
INTERFACE64(ID3D11InputLayout, &id64_ID3D11InputLayout,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface))
const GUID id64_ID3D11SamplerState = {0xda6fea51, 0x564c, 0x4487, {0x98, 0x10, 0xf0, 0xd0, 0xf9, 0xb4, 0xe3, 0xa5}};
INTERFACE64(ID3D11SamplerState, &id64_ID3D11SamplerState,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11SamplerState, GetDesc))
const GUID id64_ID3D11BlendState = {0x75b68faa, 0x347d, 0x4159, {0x8f, 0x45, 0xa0, 0x64, 0x0f, 0x01, 0xcd, 0x9a}};
INTERFACE64(ID3D11BlendState, &id64_ID3D11BlendState,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11BlendState, GetDesc))
const GUID id64_ID3D11BlendState1 = {0xcc86fabe, 0xda55, 0x401d, {0x85, 0xe7, 0xe3, 0xc9, 0xde, 0x28, 0x77, 0xe9}};
INTERFACE64(ID3D11BlendState1, &id64_ID3D11BlendState1,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11BlendState, GetDesc), METHOD64(ID3D11BlendState1, GetDesc1))
const GUID id64_ID3D11DepthStencilState = {0x03823efb, 0x8d8f, 0x4e1c, {0x9a, 0xa2, 0xf6, 0x4b, 0xb2, 0xcb, 0xfd, 0xf1}};
INTERFACE64(ID3D11DepthStencilState, &id64_ID3D11DepthStencilState,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11DepthStencilState, GetDesc))
const GUID id64_ID3D11RasterizerState = {0x9bb4ab81, 0xab1a, 0x4d8f, {0xb5, 0x06, 0xfc, 0x04, 0x20, 0x0b, 0x6e, 0xe7}};
INTERFACE64(ID3D11RasterizerState, &id64_ID3D11RasterizerState,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11RasterizerState, GetDesc))
const GUID id64_ID3D11RasterizerState1 = {0x1217d7a6, 0x5039, 0x418c, {0xb0, 0x42, 0x9c, 0xbe, 0x25, 0x6a, 0xfd, 0x6e}};
INTERFACE64(ID3D11RasterizerState1, &id64_ID3D11RasterizerState1,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11RasterizerState, GetDesc), METHOD64(ID3D11RasterizerState1, GetDesc1))
const GUID id64_ID3D11RasterizerState2 = {0x6fbd02fb, 0x209f, 0x46c4, {0xb0, 0x59, 0x2e, 0xd1, 0x55, 0x86, 0xa6, 0xac}};
INTERFACE64(ID3D11RasterizerState2, &id64_ID3D11RasterizerState2,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11RasterizerState, GetDesc), METHOD64(ID3D11RasterizerState1, GetDesc1), METHOD64(ID3D11RasterizerState2, GetDesc2))
INTERFACE64(ID3D11Asynchronous, nullptr,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11Asynchronous, GetDataSize))
const GUID id64_ID3D11Query = {0xd6c00747, 0x87b7, 0x425e, {0xb8, 0x4d, 0x44, 0xd1, 0x08, 0x56, 0x0a, 0xfd}};
INTERFACE64(ID3D11Query, &id64_ID3D11Query,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11Asynchronous, GetDataSize), METHOD64(ID3D11Query, GetDesc))
const GUID id64_ID3D11Query1 = {0x631b4766, 0x36dc, 0x461d, {0x8d, 0xb6, 0xc4, 0x7e, 0x13, 0xe6, 0x09, 0x16}};
INTERFACE64(ID3D11Query1, &id64_ID3D11Query1,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11Asynchronous, GetDataSize), METHOD64(ID3D11Query, GetDesc), METHOD64(ID3D11Query1, GetDesc1))
const GUID id64_ID3D11Predicate = {0x9eb576dd, 0x9f77, 0x4d86, {0x81, 0xaa, 0x8b, 0xab, 0x5f, 0xe4, 0x90, 0xe2}};
INTERFACE64(ID3D11Predicate, &id64_ID3D11Predicate,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11Asynchronous, GetDataSize), METHOD64(ID3D11Query, GetDesc))
INTERFACE64(ID3D11Counter, nullptr,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11Asynchronous, GetDataSize), METHOD64(ID3D11Counter, GetDesc))
const GUID id64_ID3D11CommandList = {0xa24bc4d1, 0x769e, 0x43f7, {0x80, 0x13, 0x98, 0xff, 0x56, 0x6c, 0x18, 0xe2}};
INTERFACE64(ID3D11CommandList, &id64_ID3D11CommandList,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11CommandList, GetContextFlags))
const GUID id64_ID3D11DeviceContextState = {0x5c1e0d8a, 0x7c23, 0x48f9, {0x8c, 0x59, 0xa9, 0x29, 0x58, 0xce, 0xff, 0x11}};
INTERFACE64(ID3D11DeviceContextState, &id64_ID3D11DeviceContextState,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface))
const GUID id64_ID3D11ClassInstance = {0xa6cd7faa, 0xb0b7, 0x4a2f, {0x94, 0x36, 0x86, 0x62, 0xa6, 0x57, 0x97, 0xcb}};
INTERFACE64(ID3D11ClassInstance, &id64_ID3D11ClassInstance,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11ClassInstance, GetClassLinkage), METHOD64(ID3D11ClassInstance, GetDesc), METHOD64(ID3D11ClassInstance, GetInstanceName),
    METHOD64(ID3D11ClassInstance, GetTypeName))
const GUID id64_ID3D11ClassLinkage = {0xddf57cba, 0x9543, 0x46e4, {0xa1, 0x2b, 0xf2, 0x07, 0xa0, 0xfe, 0x7f, 0xed}};
INTERFACE64(ID3D11ClassLinkage, &id64_ID3D11ClassLinkage,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11ClassLinkage, GetClassInstance), METHOD64(ID3D11ClassLinkage, CreateClassInstance))
const GUID id64_ID3D11DeviceContext = {0xc0bfa96c, 0xe089, 0x44fb, {0x8e, 0xaf, 0x26, 0xf8, 0x79, 0x61, 0x90, 0xda}};
INTERFACE64(ID3D11DeviceContext, &id64_ID3D11DeviceContext,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11DeviceContext, VSSetConstantBuffers), METHOD64(ID3D11DeviceContext, PSSetShaderResources), METHOD64(ID3D11DeviceContext, PSSetShader),
    METHOD64(ID3D11DeviceContext, PSSetSamplers), METHOD64(ID3D11DeviceContext, VSSetShader), METHOD64(ID3D11DeviceContext, DrawIndexed),
    METHOD64(ID3D11DeviceContext, Draw), METHOD64(ID3D11DeviceContext, Map), METHOD64(ID3D11DeviceContext, Unmap),
    METHOD64(ID3D11DeviceContext, PSSetConstantBuffers), METHOD64(ID3D11DeviceContext, IASetInputLayout), METHOD64(ID3D11DeviceContext, IASetVertexBuffers),
    METHOD64(ID3D11DeviceContext, IASetIndexBuffer), METHOD64(ID3D11DeviceContext, DrawIndexedInstanced), METHOD64(ID3D11DeviceContext, DrawInstanced),
    METHOD64(ID3D11DeviceContext, GSSetConstantBuffers), METHOD64(ID3D11DeviceContext, GSSetShader), METHOD64(ID3D11DeviceContext, IASetPrimitiveTopology),
    METHOD64(ID3D11DeviceContext, VSSetShaderResources), METHOD64(ID3D11DeviceContext, VSSetSamplers), METHOD64(ID3D11DeviceContext, Begin),
    METHOD64(ID3D11DeviceContext, End), METHOD64(ID3D11DeviceContext, GetData), METHOD64(ID3D11DeviceContext, SetPredication),
    METHOD64(ID3D11DeviceContext, GSSetShaderResources), METHOD64(ID3D11DeviceContext, GSSetSamplers), METHOD64(ID3D11DeviceContext, OMSetRenderTargets),
    METHOD64(ID3D11DeviceContext, OMSetRenderTargetsAndUnorderedAccessViews), METHOD64(ID3D11DeviceContext, OMSetBlendState),
    METHOD64(ID3D11DeviceContext, OMSetDepthStencilState), METHOD64(ID3D11DeviceContext, SOSetTargets), METHOD64(ID3D11DeviceContext, DrawAuto),
    METHOD64(ID3D11DeviceContext, DrawIndexedInstancedIndirect), METHOD64(ID3D11DeviceContext, DrawInstancedIndirect), METHOD64(ID3D11DeviceContext, Dispatch),
    METHOD64(ID3D11DeviceContext, DispatchIndirect), METHOD64(ID3D11DeviceContext, RSSetState), METHOD64(ID3D11DeviceContext, RSSetViewports),
    METHOD64(ID3D11DeviceContext, RSSetScissorRects), METHOD64(ID3D11DeviceContext, CopySubresourceRegion), METHOD64(ID3D11DeviceContext, CopyResource),
    METHOD64(ID3D11DeviceContext, UpdateSubresource), METHOD64(ID3D11DeviceContext, CopyStructureCount), METHOD64(ID3D11DeviceContext, ClearRenderTargetView),
    METHOD64(ID3D11DeviceContext, ClearUnorderedAccessViewUint), METHOD64(ID3D11DeviceContext, ClearUnorderedAccessViewFloat),
    METHOD64(ID3D11DeviceContext, ClearDepthStencilView), METHOD64(ID3D11DeviceContext, GenerateMips), METHOD64(ID3D11DeviceContext, SetResourceMinLOD),
    METHOD64(ID3D11DeviceContext, GetResourceMinLOD), METHOD64(ID3D11DeviceContext, ResolveSubresource), METHOD64(ID3D11DeviceContext, ExecuteCommandList),
    METHOD64(ID3D11DeviceContext, HSSetShaderResources), METHOD64(ID3D11DeviceContext, HSSetShader), METHOD64(ID3D11DeviceContext, HSSetSamplers),
    METHOD64(ID3D11DeviceContext, HSSetConstantBuffers), METHOD64(ID3D11DeviceContext, DSSetShaderResources), METHOD64(ID3D11DeviceContext, DSSetShader),
    METHOD64(ID3D11DeviceContext, DSSetSamplers), METHOD64(ID3D11DeviceContext, DSSetConstantBuffers), METHOD64(ID3D11DeviceContext, CSSetShaderResources),
    METHOD64(ID3D11DeviceContext, CSSetUnorderedAccessViews), METHOD64(ID3D11DeviceContext, CSSetShader), METHOD64(ID3D11DeviceContext, CSSetSamplers),
    METHOD64(ID3D11DeviceContext, CSSetConstantBuffers), METHOD64(ID3D11DeviceContext, VSGetConstantBuffers),
    METHOD64(ID3D11DeviceContext, PSGetShaderResources), METHOD64(ID3D11DeviceContext, PSGetShader), METHOD64(ID3D11DeviceContext, PSGetSamplers),
    METHOD64(ID3D11DeviceContext, VSGetShader), METHOD64(ID3D11DeviceContext, PSGetConstantBuffers), METHOD64(ID3D11DeviceContext, IAGetInputLayout),
    METHOD64(ID3D11DeviceContext, IAGetVertexBuffers), METHOD64(ID3D11DeviceContext, IAGetIndexBuffer), METHOD64(ID3D11DeviceContext, GSGetConstantBuffers),
    METHOD64(ID3D11DeviceContext, GSGetShader), METHOD64(ID3D11DeviceContext, IAGetPrimitiveTopology), METHOD64(ID3D11DeviceContext, VSGetShaderResources),
    METHOD64(ID3D11DeviceContext, VSGetSamplers), METHOD64(ID3D11DeviceContext, GetPredication), METHOD64(ID3D11DeviceContext, GSGetShaderResources),
    METHOD64(ID3D11DeviceContext, GSGetSamplers), METHOD64(ID3D11DeviceContext, OMGetRenderTargets),
    METHOD64(ID3D11DeviceContext, OMGetRenderTargetsAndUnorderedAccessViews), METHOD64(ID3D11DeviceContext, OMGetBlendState),
    METHOD64(ID3D11DeviceContext, OMGetDepthStencilState), METHOD64(ID3D11DeviceContext, SOGetTargets), METHOD64(ID3D11DeviceContext, RSGetState),
    METHOD64(ID3D11DeviceContext, RSGetViewports), METHOD64(ID3D11DeviceContext, RSGetScissorRects), METHOD64(ID3D11DeviceContext, HSGetShaderResources),
    METHOD64(ID3D11DeviceContext, HSGetShader), METHOD64(ID3D11DeviceContext, HSGetSamplers), METHOD64(ID3D11DeviceContext, HSGetConstantBuffers),
    METHOD64(ID3D11DeviceContext, DSGetShaderResources), METHOD64(ID3D11DeviceContext, DSGetShader), METHOD64(ID3D11DeviceContext, DSGetSamplers),
    METHOD64(ID3D11DeviceContext, DSGetConstantBuffers), METHOD64(ID3D11DeviceContext, CSGetShaderResources),
    METHOD64(ID3D11DeviceContext, CSGetUnorderedAccessViews), METHOD64(ID3D11DeviceContext, CSGetShader), METHOD64(ID3D11DeviceContext, CSGetSamplers),
    METHOD64(ID3D11DeviceContext, CSGetConstantBuffers), METHOD64(ID3D11DeviceContext, ClearState), METHOD64(ID3D11DeviceContext, Flush),
    METHOD64(ID3D11DeviceContext, GetType), METHOD64(ID3D11DeviceContext, GetContextFlags), METHOD64(ID3D11DeviceContext, FinishCommandList))
const GUID id64_ID3D11DeviceContext1 = {0xbb2c6faa, 0xb5fb, 0x4082, {0x8e, 0x6b, 0x38, 0x8b, 0x8c, 0xfa, 0x90, 0xe1}};
INTERFACE64(ID3D11DeviceContext1, &id64_ID3D11DeviceContext1,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11DeviceChild, GetDevice),
    METHOD64(ID3D11DeviceChild, GetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateData), METHOD64(ID3D11DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D11DeviceContext, VSSetConstantBuffers), METHOD64(ID3D11DeviceContext, PSSetShaderResources), METHOD64(ID3D11DeviceContext, PSSetShader),
    METHOD64(ID3D11DeviceContext, PSSetSamplers), METHOD64(ID3D11DeviceContext, VSSetShader), METHOD64(ID3D11DeviceContext, DrawIndexed),
    METHOD64(ID3D11DeviceContext, Draw), METHOD64(ID3D11DeviceContext, Map), METHOD64(ID3D11DeviceContext, Unmap),
    METHOD64(ID3D11DeviceContext, PSSetConstantBuffers), METHOD64(ID3D11DeviceContext, IASetInputLayout), METHOD64(ID3D11DeviceContext, IASetVertexBuffers),
    METHOD64(ID3D11DeviceContext, IASetIndexBuffer), METHOD64(ID3D11DeviceContext, DrawIndexedInstanced), METHOD64(ID3D11DeviceContext, DrawInstanced),
    METHOD64(ID3D11DeviceContext, GSSetConstantBuffers), METHOD64(ID3D11DeviceContext, GSSetShader), METHOD64(ID3D11DeviceContext, IASetPrimitiveTopology),
    METHOD64(ID3D11DeviceContext, VSSetShaderResources), METHOD64(ID3D11DeviceContext, VSSetSamplers), METHOD64(ID3D11DeviceContext, Begin),
    METHOD64(ID3D11DeviceContext, End), METHOD64(ID3D11DeviceContext, GetData), METHOD64(ID3D11DeviceContext, SetPredication),
    METHOD64(ID3D11DeviceContext, GSSetShaderResources), METHOD64(ID3D11DeviceContext, GSSetSamplers), METHOD64(ID3D11DeviceContext, OMSetRenderTargets),
    METHOD64(ID3D11DeviceContext, OMSetRenderTargetsAndUnorderedAccessViews), METHOD64(ID3D11DeviceContext, OMSetBlendState),
    METHOD64(ID3D11DeviceContext, OMSetDepthStencilState), METHOD64(ID3D11DeviceContext, SOSetTargets), METHOD64(ID3D11DeviceContext, DrawAuto),
    METHOD64(ID3D11DeviceContext, DrawIndexedInstancedIndirect), METHOD64(ID3D11DeviceContext, DrawInstancedIndirect), METHOD64(ID3D11DeviceContext, Dispatch),
    METHOD64(ID3D11DeviceContext, DispatchIndirect), METHOD64(ID3D11DeviceContext, RSSetState), METHOD64(ID3D11DeviceContext, RSSetViewports),
    METHOD64(ID3D11DeviceContext, RSSetScissorRects), METHOD64(ID3D11DeviceContext, CopySubresourceRegion), METHOD64(ID3D11DeviceContext, CopyResource),
    METHOD64(ID3D11DeviceContext, UpdateSubresource), METHOD64(ID3D11DeviceContext, CopyStructureCount), METHOD64(ID3D11DeviceContext, ClearRenderTargetView),
    METHOD64(ID3D11DeviceContext, ClearUnorderedAccessViewUint), METHOD64(ID3D11DeviceContext, ClearUnorderedAccessViewFloat),
    METHOD64(ID3D11DeviceContext, ClearDepthStencilView), METHOD64(ID3D11DeviceContext, GenerateMips), METHOD64(ID3D11DeviceContext, SetResourceMinLOD),
    METHOD64(ID3D11DeviceContext, GetResourceMinLOD), METHOD64(ID3D11DeviceContext, ResolveSubresource), METHOD64(ID3D11DeviceContext, ExecuteCommandList),
    METHOD64(ID3D11DeviceContext, HSSetShaderResources), METHOD64(ID3D11DeviceContext, HSSetShader), METHOD64(ID3D11DeviceContext, HSSetSamplers),
    METHOD64(ID3D11DeviceContext, HSSetConstantBuffers), METHOD64(ID3D11DeviceContext, DSSetShaderResources), METHOD64(ID3D11DeviceContext, DSSetShader),
    METHOD64(ID3D11DeviceContext, DSSetSamplers), METHOD64(ID3D11DeviceContext, DSSetConstantBuffers), METHOD64(ID3D11DeviceContext, CSSetShaderResources),
    METHOD64(ID3D11DeviceContext, CSSetUnorderedAccessViews), METHOD64(ID3D11DeviceContext, CSSetShader), METHOD64(ID3D11DeviceContext, CSSetSamplers),
    METHOD64(ID3D11DeviceContext, CSSetConstantBuffers), METHOD64(ID3D11DeviceContext, VSGetConstantBuffers),
    METHOD64(ID3D11DeviceContext, PSGetShaderResources), METHOD64(ID3D11DeviceContext, PSGetShader), METHOD64(ID3D11DeviceContext, PSGetSamplers),
    METHOD64(ID3D11DeviceContext, VSGetShader), METHOD64(ID3D11DeviceContext, PSGetConstantBuffers), METHOD64(ID3D11DeviceContext, IAGetInputLayout),
    METHOD64(ID3D11DeviceContext, IAGetVertexBuffers), METHOD64(ID3D11DeviceContext, IAGetIndexBuffer), METHOD64(ID3D11DeviceContext, GSGetConstantBuffers),
    METHOD64(ID3D11DeviceContext, GSGetShader), METHOD64(ID3D11DeviceContext, IAGetPrimitiveTopology), METHOD64(ID3D11DeviceContext, VSGetShaderResources),
    METHOD64(ID3D11DeviceContext, VSGetSamplers), METHOD64(ID3D11DeviceContext, GetPredication), METHOD64(ID3D11DeviceContext, GSGetShaderResources),
    METHOD64(ID3D11DeviceContext, GSGetSamplers), METHOD64(ID3D11DeviceContext, OMGetRenderTargets),
    METHOD64(ID3D11DeviceContext, OMGetRenderTargetsAndUnorderedAccessViews), METHOD64(ID3D11DeviceContext, OMGetBlendState),
    METHOD64(ID3D11DeviceContext, OMGetDepthStencilState), METHOD64(ID3D11DeviceContext, SOGetTargets), METHOD64(ID3D11DeviceContext, RSGetState),
    METHOD64(ID3D11DeviceContext, RSGetViewports), METHOD64(ID3D11DeviceContext, RSGetScissorRects), METHOD64(ID3D11DeviceContext, HSGetShaderResources),
    METHOD64(ID3D11DeviceContext, HSGetShader), METHOD64(ID3D11DeviceContext, HSGetSamplers), METHOD64(ID3D11DeviceContext, HSGetConstantBuffers),
    METHOD64(ID3D11DeviceContext, DSGetShaderResources), METHOD64(ID3D11DeviceContext, DSGetShader), METHOD64(ID3D11DeviceContext, DSGetSamplers),
    METHOD64(ID3D11DeviceContext, DSGetConstantBuffers), METHOD64(ID3D11DeviceContext, CSGetShaderResources),
    METHOD64(ID3D11DeviceContext, CSGetUnorderedAccessViews), METHOD64(ID3D11DeviceContext, CSGetShader), METHOD64(ID3D11DeviceContext, CSGetSamplers),
    METHOD64(ID3D11DeviceContext, CSGetConstantBuffers), METHOD64(ID3D11DeviceContext, ClearState), METHOD64(ID3D11DeviceContext, Flush),
    METHOD64(ID3D11DeviceContext, GetType), METHOD64(ID3D11DeviceContext, GetContextFlags), METHOD64(ID3D11DeviceContext, FinishCommandList),
    METHOD64(ID3D11DeviceContext1, CopySubresourceRegion1), METHOD64(ID3D11DeviceContext1, UpdateSubresource1), METHOD64(ID3D11DeviceContext1, DiscardResource),
    METHOD64(ID3D11DeviceContext1, DiscardView), METHOD64(ID3D11DeviceContext1, VSSetConstantBuffers1), METHOD64(ID3D11DeviceContext1, HSSetConstantBuffers1),
    METHOD64(ID3D11DeviceContext1, DSSetConstantBuffers1), METHOD64(ID3D11DeviceContext1, GSSetConstantBuffers1),
    METHOD64(ID3D11DeviceContext1, PSSetConstantBuffers1), METHOD64(ID3D11DeviceContext1, CSSetConstantBuffers1),
    METHOD64(ID3D11DeviceContext1, VSGetConstantBuffers1), METHOD64(ID3D11DeviceContext1, HSGetConstantBuffers1),
    METHOD64(ID3D11DeviceContext1, DSGetConstantBuffers1), METHOD64(ID3D11DeviceContext1, GSGetConstantBuffers1),
    METHOD64(ID3D11DeviceContext1, PSGetConstantBuffers1), METHOD64(ID3D11DeviceContext1, CSGetConstantBuffers1),
    METHOD64(ID3D11DeviceContext1, SwapDeviceContextState), METHOD64(ID3D11DeviceContext1, ClearView), METHOD64(ID3D11DeviceContext1, DiscardView1))
const GUID id64_ID3DUserDefinedAnnotation = {0xb2daad8b, 0x03d4, 0x4dbf, {0x95, 0xeb, 0x32, 0xab, 0x4b, 0x63, 0xd0, 0xab}};
INTERFACE64(ID3DUserDefinedAnnotation, &id64_ID3DUserDefinedAnnotation,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3DUserDefinedAnnotation, BeginEvent),
    METHOD64(ID3DUserDefinedAnnotation, EndEvent), METHOD64(ID3DUserDefinedAnnotation, SetMarker), METHOD64(ID3DUserDefinedAnnotation, GetStatus))
const GUID id64_ID3D11Multithread = {0x9b7e4e00, 0x342c, 0x4106, {0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0}};
INTERFACE64(ID3D11Multithread, &id64_ID3D11Multithread,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11Multithread, Enter),
    METHOD64(ID3D11Multithread, Leave), METHOD64(ID3D11Multithread, SetMultithreadProtected), METHOD64(ID3D11Multithread, GetMultithreadProtected))
const GUID id64_ID3D11Device = {0xdb6f6ddb, 0xac77, 0x4e88, {0x82, 0x53, 0x81, 0x9d, 0xf9, 0xbb, 0xf1, 0x40}};
INTERFACE64(ID3D11Device, &id64_ID3D11Device,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11Device, CreateBuffer),
    METHOD64(ID3D11Device, CreateTexture1D), METHOD64(ID3D11Device, CreateTexture2D), METHOD64(ID3D11Device, CreateTexture3D),
    METHOD64(ID3D11Device, CreateShaderResourceView), METHOD64(ID3D11Device, CreateUnorderedAccessView), METHOD64(ID3D11Device, CreateRenderTargetView),
    METHOD64(ID3D11Device, CreateDepthStencilView), METHOD64(ID3D11Device, CreateInputLayout), METHOD64(ID3D11Device, CreateVertexShader),
    METHOD64(ID3D11Device, CreateGeometryShader), METHOD64(ID3D11Device, CreateGeometryShaderWithStreamOutput), METHOD64(ID3D11Device, CreatePixelShader),
    METHOD64(ID3D11Device, CreateHullShader), METHOD64(ID3D11Device, CreateDomainShader), METHOD64(ID3D11Device, CreateComputeShader),
    METHOD64(ID3D11Device, CreateClassLinkage), METHOD64(ID3D11Device, CreateBlendState), METHOD64(ID3D11Device, CreateDepthStencilState),
    METHOD64(ID3D11Device, CreateRasterizerState), METHOD64(ID3D11Device, CreateSamplerState), METHOD64(ID3D11Device, CreateQuery),
    METHOD64(ID3D11Device, CreatePredicate), METHOD64(ID3D11Device, CreateCounter), METHOD64(ID3D11Device, CreateDeferredContext),
    METHOD64(ID3D11Device, OpenSharedResource), METHOD64(ID3D11Device, CheckFormatSupport), METHOD64(ID3D11Device, CheckMultisampleQualityLevels),
    METHOD64(ID3D11Device, CheckCounterInfo), METHOD64(ID3D11Device, CheckCounter), METHOD64(ID3D11Device, CheckFeatureSupport),
    METHOD64(ID3D11Device, GetPrivateData), METHOD64(ID3D11Device, SetPrivateData), METHOD64(ID3D11Device, SetPrivateDataInterface),
    METHOD64(ID3D11Device, GetFeatureLevel), METHOD64(ID3D11Device, GetCreationFlags), METHOD64(ID3D11Device, GetDeviceRemovedReason),
    METHOD64(ID3D11Device, GetImmediateContext), METHOD64(ID3D11Device, SetExceptionMode), METHOD64(ID3D11Device, GetExceptionMode))
const GUID id64_ID3D11Device1 = {0xa04bfb29, 0x08ef, 0x43d6, {0xa4, 0x9c, 0xa9, 0xbd, 0xbd, 0xcb, 0xe6, 0x86}};
INTERFACE64(ID3D11Device1, &id64_ID3D11Device1,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D11Device, CreateBuffer),
    METHOD64(ID3D11Device, CreateTexture1D), METHOD64(ID3D11Device, CreateTexture2D), METHOD64(ID3D11Device, CreateTexture3D),
    METHOD64(ID3D11Device, CreateShaderResourceView), METHOD64(ID3D11Device, CreateUnorderedAccessView), METHOD64(ID3D11Device, CreateRenderTargetView),
    METHOD64(ID3D11Device, CreateDepthStencilView), METHOD64(ID3D11Device, CreateInputLayout), METHOD64(ID3D11Device, CreateVertexShader),
    METHOD64(ID3D11Device, CreateGeometryShader), METHOD64(ID3D11Device, CreateGeometryShaderWithStreamOutput), METHOD64(ID3D11Device, CreatePixelShader),
    METHOD64(ID3D11Device, CreateHullShader), METHOD64(ID3D11Device, CreateDomainShader), METHOD64(ID3D11Device, CreateComputeShader),
    METHOD64(ID3D11Device, CreateClassLinkage), METHOD64(ID3D11Device, CreateBlendState), METHOD64(ID3D11Device, CreateDepthStencilState),
    METHOD64(ID3D11Device, CreateRasterizerState), METHOD64(ID3D11Device, CreateSamplerState), METHOD64(ID3D11Device, CreateQuery),
    METHOD64(ID3D11Device, CreatePredicate), METHOD64(ID3D11Device, CreateCounter), METHOD64(ID3D11Device, CreateDeferredContext),
    METHOD64(ID3D11Device, OpenSharedResource), METHOD64(ID3D11Device, CheckFormatSupport), METHOD64(ID3D11Device, CheckMultisampleQualityLevels),
    METHOD64(ID3D11Device, CheckCounterInfo), METHOD64(ID3D11Device, CheckCounter), METHOD64(ID3D11Device, CheckFeatureSupport),
    METHOD64(ID3D11Device, GetPrivateData), METHOD64(ID3D11Device, SetPrivateData), METHOD64(ID3D11Device, SetPrivateDataInterface),
    METHOD64(ID3D11Device, GetFeatureLevel), METHOD64(ID3D11Device, GetCreationFlags), METHOD64(ID3D11Device, GetDeviceRemovedReason),
    METHOD64(ID3D11Device, GetImmediateContext), METHOD64(ID3D11Device, SetExceptionMode), METHOD64(ID3D11Device, GetExceptionMode),
    METHOD64(ID3D11Device1, GetImmediateContext1), METHOD64(ID3D11Device1, CreateDeferredContext1), METHOD64(ID3D11Device1, CreateBlendState1),
    METHOD64(ID3D11Device1, CreateRasterizerState1), METHOD64(ID3D11Device1, CreateDeviceContextState), METHOD64(ID3D11Device1, OpenSharedResource1),
    METHOD64(ID3D11Device1, OpenSharedResourceByName))
void know_interfaces64_d3d11()
{
    static const Interface64 *const all[] = {
        interface64<IDXGIObject>(),
        interface64<IDXGIDeviceSubObject>(),
        interface64<IDXGIOutput>(),
        interface64<IDXGIAdapter>(),
        interface64<IDXGIAdapter1>(),
        interface64<IDXGIAdapter2>(),
        interface64<IDXGIAdapter3>(),
        interface64<IDXGISwapChain>(),
        interface64<IDXGISwapChain1>(),
        interface64<IDXGISwapChain2>(),
        interface64<IDXGISwapChain3>(),
        interface64<IDXGIFactory>(),
        interface64<IDXGIFactory1>(),
        interface64<IDXGIFactory2>(),
        interface64<IDXGIFactory3>(),
        interface64<IDXGIFactory4>(),
        interface64<IDXGIFactory5>(),
        interface64<IDXGIFactory6>(),
        interface64<IDXGIFactory7>(),
        interface64<IDXGISurface>(),
        interface64<IDXGISurface1>(),
        interface64<IDXGIResource>(),
        interface64<IDXGIDevice>(),
        interface64<IDXGIDevice1>(),
        interface64<IDXGIKeyedMutex>(),
        interface64<IDXGIOutput1>(),
        interface64<IDXGIOutput2>(),
        interface64<IDXGIOutput3>(),
        interface64<IDXGIOutput4>(),
        interface64<IDXGIOutput5>(),
        interface64<IDXGIOutput6>(),
        interface64<IDXGIAdapter4>(),
        interface64<IDXGISwapChain4>(),
        interface64<ID3D11DeviceChild>(),
        interface64<ID3D11Resource>(),
        interface64<ID3D11Buffer>(),
        interface64<ID3D11Texture1D>(),
        interface64<ID3D11Texture2D>(),
        interface64<ID3D11Texture2D1>(),
        interface64<ID3D11Texture3D>(),
        interface64<ID3D11Texture3D1>(),
        interface64<ID3D11View>(),
        interface64<ID3D11ShaderResourceView>(),
        interface64<ID3D11ShaderResourceView1>(),
        interface64<ID3D11RenderTargetView>(),
        interface64<ID3D11RenderTargetView1>(),
        interface64<ID3D11DepthStencilView>(),
        interface64<ID3D11UnorderedAccessView>(),
        interface64<ID3D11UnorderedAccessView1>(),
        interface64<ID3D11VertexShader>(),
        interface64<ID3D11HullShader>(),
        interface64<ID3D11DomainShader>(),
        interface64<ID3D11GeometryShader>(),
        interface64<ID3D11PixelShader>(),
        interface64<ID3D11ComputeShader>(),
        interface64<ID3D11InputLayout>(),
        interface64<ID3D11SamplerState>(),
        interface64<ID3D11BlendState>(),
        interface64<ID3D11BlendState1>(),
        interface64<ID3D11DepthStencilState>(),
        interface64<ID3D11RasterizerState>(),
        interface64<ID3D11RasterizerState1>(),
        interface64<ID3D11RasterizerState2>(),
        interface64<ID3D11Query>(),
        interface64<ID3D11Query1>(),
        interface64<ID3D11Predicate>(),
        interface64<ID3D11CommandList>(),
        interface64<ID3D11DeviceContextState>(),
        interface64<ID3D11ClassInstance>(),
        interface64<ID3D11ClassLinkage>(),
        interface64<ID3D11DeviceContext>(),
        interface64<ID3D11DeviceContext1>(),
        interface64<ID3DUserDefinedAnnotation>(),
        interface64<ID3D11Multithread>(),
        interface64<ID3D11Device>(),
        interface64<ID3D11Device1>(),
    };
    com_interfaces64(all, static_cast<int>(sizeof all / sizeof *all));
}
}
