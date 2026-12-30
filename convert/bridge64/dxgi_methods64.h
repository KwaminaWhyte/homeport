// The interfaces of DXGI as Microsoft documents them, as far as the bridge for 64-bit programs needs them: which methods there
// are, in what order, and which arguments are objects. DXVK counts a character of a name as 4 bytes: the methods whose
// structures begin with a name are called KitGetDesc here, and the bridge changes what they give.
#ifndef CONVERT_DXGI_METHODS64_H
#define CONVERT_DXGI_METHODS64_H

#include <windows.h>
#include <unknwn.h>

typedef void Struct11; // one of Direct3D's structures, or a list of them
#ifndef KIT_LUID_DEFINED /* the kit's d3d9.h has it too */
#define KIT_LUID_DEFINED
typedef struct _LUID {
    DWORD LowPart;
    LONG HighPart;
} LUID, *PLUID;
#endif

struct IDXGIObject : IUnknown {
    STDMETHOD(SetPrivateData)(REFGUID name, UINT size, const void *data) PURE;
    STDMETHOD(SetPrivateDataInterface)(REFGUID name, const IUnknown *object) PURE;
    STDMETHOD(GetPrivateData)(REFGUID name, UINT *size, void *data) PURE;
    STDMETHOD(GetParent)(REFIID iid, void **parent) PURE;
};
struct IDXGIDeviceSubObject : IDXGIObject {
    STDMETHOD(GetDevice)(REFIID iid, void **device) PURE;
};
struct IDXGIOutput : IDXGIObject {
    STDMETHOD(KitGetDesc)(void *desc) PURE;
    STDMETHOD(GetDisplayModeList)(UINT format, UINT flags, UINT *count, Struct11 *modes) PURE;
    STDMETHOD(FindClosestMatchingMode)(const Struct11 *wanted, Struct11 *closest, IUnknown *device) PURE;
    STDMETHOD(WaitForVBlank)() PURE;
    STDMETHOD(TakeOwnership)(IUnknown *device, BOOL exclusive) PURE;
    STDMETHOD_(void, ReleaseOwnership)() PURE;
    STDMETHOD(GetGammaControlCapabilities)(Struct11 *capabilities) PURE;
    STDMETHOD(SetGammaControl)(const Struct11 *gamma) PURE;
    STDMETHOD(GetGammaControl)(Struct11 *gamma) PURE;
    STDMETHOD(SetDisplaySurface)(IUnknown *surface) PURE;
    STDMETHOD(GetDisplaySurfaceData)(IUnknown *surface) PURE;
    STDMETHOD(GetFrameStatistics)(Struct11 *statistics) PURE;
};
struct IDXGIAdapter : IDXGIObject {
    STDMETHOD(EnumOutputs)(UINT index, IDXGIOutput **output) PURE;
    STDMETHOD(KitGetDesc)(void *desc) PURE;
    STDMETHOD(CheckInterfaceSupport)(REFGUID name, LARGE_INTEGER *version) PURE;
};
struct IDXGIAdapter1 : IDXGIAdapter {
    STDMETHOD(KitGetDesc1)(void *desc) PURE;
};
struct IDXGIAdapter2 : IDXGIAdapter1 {
    STDMETHOD(KitGetDesc2)(void *desc) PURE;
};
struct IDXGIAdapter3 : IDXGIAdapter2 {
    STDMETHOD(RegisterHardwareContentProtectionTeardownStatusEvent)(HANDLE event, DWORD *cookie) PURE;
    STDMETHOD_(void, UnregisterHardwareContentProtectionTeardownStatus)(DWORD cookie) PURE;
    STDMETHOD(QueryVideoMemoryInfo)(UINT node, UINT group, Struct11 *info) PURE;
    STDMETHOD(SetVideoMemoryReservation)(UINT node, UINT group, UINT64 size) PURE;
    STDMETHOD(RegisterVideoMemoryBudgetChangeNotificationEvent)(HANDLE event, DWORD *cookie) PURE;
    STDMETHOD_(void, UnregisterVideoMemoryBudgetChangeNotification)(DWORD cookie) PURE;
};
struct IDXGISwapChain : IDXGIDeviceSubObject {
    STDMETHOD(Present)(UINT interval, UINT flags) PURE;
    STDMETHOD(GetBuffer)(UINT index, REFIID iid, void **surface) PURE;
    STDMETHOD(SetFullscreenState)(BOOL fullscreen, IDXGIOutput *output) PURE;
    STDMETHOD(GetFullscreenState)(BOOL *fullscreen, IDXGIOutput **output) PURE;
    STDMETHOD(GetDesc)(Struct11 *desc) PURE;
    STDMETHOD(ResizeBuffers)(UINT count, UINT width, UINT height, UINT format, UINT flags) PURE;
    STDMETHOD(ResizeTarget)(const Struct11 *mode) PURE;
    STDMETHOD(GetContainingOutput)(IDXGIOutput **output) PURE;
    STDMETHOD(GetFrameStatistics)(Struct11 *statistics) PURE;
    STDMETHOD(GetLastPresentCount)(UINT *count) PURE;
};
struct IDXGISwapChain1 : IDXGISwapChain {
    STDMETHOD(GetDesc1)(Struct11 *desc) PURE;
    STDMETHOD(GetFullscreenDesc)(Struct11 *desc) PURE;
    STDMETHOD(GetHwnd)(HWND *window) PURE;
    STDMETHOD(GetCoreWindow)(REFIID iid, void **window) PURE;
    STDMETHOD(Present1)(UINT interval, UINT flags, const Struct11 *parameters) PURE;
    STDMETHOD_(BOOL, IsTemporaryMonoSupported)() PURE;
    STDMETHOD(GetRestrictToOutput)(IDXGIOutput **output) PURE;
    STDMETHOD(SetBackgroundColor)(const Struct11 *colour) PURE;
    STDMETHOD(GetBackgroundColor)(Struct11 *colour) PURE;
    STDMETHOD(SetRotation)(UINT rotation) PURE;
    STDMETHOD(GetRotation)(Struct11 *rotation) PURE;
};
struct IDXGISwapChain2 : IDXGISwapChain1 {
    STDMETHOD(SetSourceSize)(UINT width, UINT height) PURE;
    STDMETHOD(GetSourceSize)(UINT *width, UINT *height) PURE;
    STDMETHOD(SetMaximumFrameLatency)(UINT frames) PURE;
    STDMETHOD(GetMaximumFrameLatency)(UINT *frames) PURE;
    STDMETHOD_(HANDLE, KitGetFrameLatencyWaitableObject)() PURE;
    STDMETHOD(SetMatrixTransform)(const Struct11 *matrix) PURE;
    STDMETHOD(GetMatrixTransform)(Struct11 *matrix) PURE;
};
struct IDXGISwapChain3 : IDXGISwapChain2 {
    STDMETHOD_(UINT, GetCurrentBackBufferIndex)() PURE;
    STDMETHOD(CheckColorSpaceSupport)(UINT space, UINT *support) PURE;
    STDMETHOD(SetColorSpace1)(UINT space) PURE;
    STDMETHOD(ResizeBuffers1)(UINT count, UINT width, UINT height, UINT format, UINT flags, const UINT *nodes, IUnknown *const *queues) PURE;
};
struct IDXGIFactory : IDXGIObject {
    STDMETHOD(EnumAdapters)(UINT index, IDXGIAdapter **adapter) PURE;
    STDMETHOD(MakeWindowAssociation)(HWND window, UINT flags) PURE;
    STDMETHOD(GetWindowAssociation)(HWND *window) PURE;
    STDMETHOD(CreateSwapChain)(IUnknown *device, Struct11 *desc, IDXGISwapChain **chain) PURE;
    STDMETHOD(CreateSoftwareAdapter)(HMODULE module, IDXGIAdapter **adapter) PURE;
};
struct IDXGIFactory1 : IDXGIFactory {
    STDMETHOD(EnumAdapters1)(UINT index, IDXGIAdapter1 **adapter) PURE;
    STDMETHOD_(BOOL, IsCurrent)() PURE;
};
struct IDXGIFactory2 : IDXGIFactory1 {
    STDMETHOD_(BOOL, IsWindowedStereoEnabled)() PURE;
    STDMETHOD(CreateSwapChainForHwnd)(IUnknown *device, HWND window, const Struct11 *desc,
        const Struct11 *fullscreen, IDXGIOutput *restrict_to, IDXGISwapChain1 **chain) PURE;
    STDMETHOD(CreateSwapChainForCoreWindow)(IUnknown *device, IUnknown *window, const Struct11 *desc,
        IDXGIOutput *restrict_to, IDXGISwapChain1 **chain) PURE;
    STDMETHOD(GetSharedResourceAdapterLuid)(HANDLE resource, LUID *luid) PURE;
    STDMETHOD(RegisterStereoStatusWindow)(HWND window, UINT message, DWORD *cookie) PURE;
    STDMETHOD(RegisterStereoStatusEvent)(HANDLE event, DWORD *cookie) PURE;
    STDMETHOD_(void, UnregisterStereoStatus)(DWORD cookie) PURE;
    STDMETHOD(RegisterOcclusionStatusWindow)(HWND window, UINT message, DWORD *cookie) PURE;
    STDMETHOD(RegisterOcclusionStatusEvent)(HANDLE event, DWORD *cookie) PURE;
    STDMETHOD_(void, UnregisterOcclusionStatus)(DWORD cookie) PURE;
    STDMETHOD(CreateSwapChainForComposition)(IUnknown *device, const Struct11 *desc, IDXGIOutput *restrict_to,
        IDXGISwapChain1 **chain) PURE;
};
struct IDXGIFactory3 : IDXGIFactory2 {
    STDMETHOD_(UINT, GetCreationFlags)() PURE;
};
struct IDXGIFactory4 : IDXGIFactory3 {
    STDMETHOD(EnumAdapterByLuid)(LUID luid, REFIID iid, void **adapter) PURE;
    STDMETHOD(EnumWarpAdapter)(REFIID iid, void **adapter) PURE;
};
struct IDXGIFactory5 : IDXGIFactory4 {
    STDMETHOD(CheckFeatureSupport)(UINT feature, void *data, UINT size) PURE;
};
struct IDXGIFactory6 : IDXGIFactory5 {
    STDMETHOD(EnumAdapterByGpuPreference)(UINT index, UINT preference, REFIID iid, void **adapter) PURE;
};
struct IDXGIFactory7 : IDXGIFactory6 {
    STDMETHOD(RegisterAdaptersChangedEvent)(HANDLE event, DWORD *cookie) PURE;
    STDMETHOD(UnregisterAdaptersChangedEvent)(DWORD cookie) PURE;
};
struct IDXGISurface : IDXGIDeviceSubObject {
    STDMETHOD(GetDesc)(Struct11 *desc) PURE;
    STDMETHOD(Map)(Struct11 *mapped, UINT flags) PURE;
    STDMETHOD(Unmap)() PURE;
};
struct IDXGISurface1 : IDXGISurface {
    STDMETHOD(GetDC)(BOOL discard, HDC *dc) PURE;
    STDMETHOD(ReleaseDC)(RECT *dirty) PURE;
};
struct IDXGIResource : IDXGIDeviceSubObject {
    STDMETHOD(GetSharedHandle)(HANDLE *shared) PURE;
    STDMETHOD(GetUsage)(UINT *usage) PURE;
    STDMETHOD(SetEvictionPriority)(UINT priority) PURE;
    STDMETHOD(GetEvictionPriority)(UINT *priority) PURE;
};
struct IDXGIDevice : IDXGIObject {
    STDMETHOD(GetAdapter)(IDXGIAdapter **adapter) PURE;
    STDMETHOD(CreateSurface)(const Struct11 *desc, UINT count, UINT usage, const Struct11 *shared, IDXGISurface **surface) PURE;
    STDMETHOD(QueryResourceResidency)(IUnknown *const *resources, Struct11 *where, UINT count) PURE;
    STDMETHOD(SetGPUThreadPriority)(INT priority) PURE;
    STDMETHOD(GetGPUThreadPriority)(INT *priority) PURE;
};
struct IDXGIDevice1 : IDXGIDevice {
    STDMETHOD(SetMaximumFrameLatency)(UINT most) PURE;
    STDMETHOD(GetMaximumFrameLatency)(UINT *most) PURE;
};
struct IDXGIKeyedMutex : IDXGIDeviceSubObject {
    STDMETHOD(AcquireSync)(UINT64 key, DWORD milliseconds) PURE;
    STDMETHOD(ReleaseSync)(UINT64 key) PURE;
};
struct IDXGIOutput1 : IDXGIOutput {
    STDMETHOD(GetDisplayModeList1)(UINT format, UINT flags, UINT *count, Struct11 *modes) PURE;
    STDMETHOD(FindClosestMatchingMode1)(const Struct11 *wanted, Struct11 *found, IUnknown *device) PURE;
    STDMETHOD(GetDisplaySurfaceData1)(IDXGIResource *to) PURE;
    STDMETHOD(DuplicateOutput)(IUnknown *device, IUnknown **duplication) PURE;
};
struct IDXGIOutput2 : IDXGIOutput1 {
    STDMETHOD_(BOOL, SupportsOverlays)() PURE;
};
struct IDXGIOutput3 : IDXGIOutput2 {
    STDMETHOD(CheckOverlaySupport)(UINT format, IUnknown *device, UINT *flags) PURE;
};
struct IDXGIOutput4 : IDXGIOutput3 {
    STDMETHOD(CheckOverlayColorSpaceSupport)(UINT format, UINT space, IUnknown *device, UINT *flags) PURE;
};
struct IDXGIOutput5 : IDXGIOutput4 {
    STDMETHOD(DuplicateOutput1)(IUnknown *device, UINT flags, UINT count, const UINT *formats, IUnknown **duplication) PURE;
};
struct IDXGIOutput6 : IDXGIOutput5 {
    STDMETHOD(KitGetDesc1)(void *desc) PURE;
    STDMETHOD(CheckHardwareCompositionSupport)(UINT *flags) PURE;
};
struct IDXGIAdapter4 : IDXGIAdapter3 { STDMETHOD(KitGetDesc3)(void *desc) PURE; };
struct IDXGISwapChain4 : IDXGISwapChain3 { STDMETHOD(SetHDRMetaData)(UINT type, UINT size, void *data) PURE; };

#define DXGI_ID(...) // interfaces64.py reads them. The older ones are in the kit's dxgi.h and bridge_com_ids.cpp.
DXGI_ID(IDXGIOutput1, 0x00cddea8, 0x939b, 0x4b83, 0xa3, 0x40, 0xa6, 0x85, 0x22, 0x66, 0x66, 0xcc)
DXGI_ID(IDXGIOutput2, 0x595e39d1, 0x2724, 0x4663, 0x99, 0xb1, 0xda, 0x96, 0x9d, 0xe2, 0x83, 0x64)
DXGI_ID(IDXGIOutput3, 0x8a6bb301, 0x7e7e, 0x41f4, 0xa8, 0xe0, 0x5b, 0x32, 0xf7, 0xf9, 0x9b, 0x18)
DXGI_ID(IDXGIOutput4, 0xdc7dca35, 0x2196, 0x414d, 0x9f, 0x53, 0x61, 0x78, 0x84, 0x03, 0x2a, 0x60)
DXGI_ID(IDXGIOutput5, 0x80a07424, 0xab52, 0x42eb, 0x83, 0x3c, 0x0c, 0x42, 0xfd, 0x28, 0x2d, 0x98)
DXGI_ID(IDXGIOutput6, 0x068346e8, 0xaaec, 0x4b84, 0xad, 0xd7, 0x13, 0x7f, 0x51, 0x3f, 0x77, 0xa1)
DXGI_ID(IDXGIFactory7, 0xa4966eed, 0x76db, 0x44da, 0x84, 0xc1, 0xee, 0x9a, 0x7a, 0xfb, 0x20, 0xa8)
DXGI_ID(IDXGIAdapter4, 0x3c8d99d1, 0x4fbf, 0x4181, 0xa8, 0x2c, 0xaf, 0x66, 0xbf, 0x7b, 0xd2, 0x4e)
DXGI_ID(IDXGISwapChain4, 0x3d585d5a, 0xbd4a, 0x489e, 0xb1, 0xf4, 0x3d, 0xbc, 0xb6, 0x45, 0x2f, 0xfb)
DXGI_ID(IDXGISurface1, 0x4ae63092, 0x6327, 0x4c1b, 0x80, 0xae, 0xbf, 0xe1, 0x2e, 0xa3, 0x2b, 0x86)
DXGI_ID(IDXGIKeyedMutex, 0x9d8e1289, 0xd7b3, 0x465f, 0x81, 0x26, 0x25, 0x0e, 0x34, 0x9a, 0xf8, 0x5d)
#undef DXGI_ID

#endif
