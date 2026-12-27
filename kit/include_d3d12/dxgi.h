/* DXGI for C++ programs that draw with Direct3D 12: factories, adapters, outputs and swap chains, after Microsoft's
 * documentation. The objects are DXVK's (kit/third_party/dxvk). They count a character of a name as 4 bytes, so the
 * calls that return names go through a few lines here. The other headers with dxgi in their name are this one. */
#ifndef KIT_DXGI_H
#define KIT_DXGI_H
#include "rpcndr.h"
#include <directx/dxgicommon.h>
#include <directx/dxgiformat.h>
#include <string.h>

#ifndef __cplusplus
#error "the kit's dxgi.h is for C++"
#endif

#define DXGI_STATUS_OCCLUDED _HRESULT_TYPEDEF_(0x087A0001)
#define DXGI_STATUS_MODE_CHANGED _HRESULT_TYPEDEF_(0x087A0007)
#define DXGI_ERROR_INVALID_CALL _HRESULT_TYPEDEF_(0x887A0001)
#define DXGI_ERROR_NOT_FOUND _HRESULT_TYPEDEF_(0x887A0002)
#define DXGI_ERROR_MORE_DATA _HRESULT_TYPEDEF_(0x887A0003)
#define DXGI_ERROR_UNSUPPORTED _HRESULT_TYPEDEF_(0x887A0004)
#define DXGI_ERROR_DEVICE_REMOVED _HRESULT_TYPEDEF_(0x887A0005)
#define DXGI_ERROR_DEVICE_HUNG _HRESULT_TYPEDEF_(0x887A0006)
#define DXGI_ERROR_DEVICE_RESET _HRESULT_TYPEDEF_(0x887A0007)
#define DXGI_ERROR_WAS_STILL_DRAWING _HRESULT_TYPEDEF_(0x887A000A)
#define DXGI_ERROR_NOT_CURRENTLY_AVAILABLE _HRESULT_TYPEDEF_(0x887A0022)
#define DXGI_ERROR_SDK_COMPONENT_MISSING _HRESULT_TYPEDEF_(0x887A002D)

typedef UINT DXGI_USAGE;
#define DXGI_USAGE_SHADER_INPUT 0x10u
#define DXGI_USAGE_RENDER_TARGET_OUTPUT 0x20u
#define DXGI_USAGE_BACK_BUFFER 0x40u
#define DXGI_USAGE_SHARED 0x80u
#define DXGI_USAGE_READ_ONLY 0x100u
#define DXGI_USAGE_DISCARD_ON_PRESENT 0x200u
#define DXGI_USAGE_UNORDERED_ACCESS 0x400u

#define DXGI_MAX_SWAP_CHAIN_BUFFERS 16
#define DXGI_PRESENT_TEST 0x1u
#define DXGI_PRESENT_DO_NOT_SEQUENCE 0x2u
#define DXGI_PRESENT_RESTART 0x4u
#define DXGI_PRESENT_DO_NOT_WAIT 0x8u
#define DXGI_PRESENT_ALLOW_TEARING 0x200u
#define DXGI_MWA_NO_WINDOW_CHANGES 0x1u
#define DXGI_MWA_NO_ALT_ENTER 0x2u
#define DXGI_MWA_NO_PRINT_SCREEN 0x4u
#define DXGI_CREATE_FACTORY_DEBUG 0x1u
#define DXGI_ENUM_MODES_INTERLACED 0x1u
#define DXGI_ENUM_MODES_SCALING 0x2u

typedef enum DXGI_MODE_SCANLINE_ORDER {
    DXGI_MODE_SCANLINE_ORDER_UNSPECIFIED, DXGI_MODE_SCANLINE_ORDER_PROGRESSIVE,
    DXGI_MODE_SCANLINE_ORDER_UPPER_FIELD_FIRST, DXGI_MODE_SCANLINE_ORDER_LOWER_FIELD_FIRST
} DXGI_MODE_SCANLINE_ORDER;
typedef enum DXGI_MODE_SCALING { DXGI_MODE_SCALING_UNSPECIFIED, DXGI_MODE_SCALING_CENTERED, DXGI_MODE_SCALING_STRETCHED } DXGI_MODE_SCALING;
typedef enum DXGI_MODE_ROTATION {
    DXGI_MODE_ROTATION_UNSPECIFIED, DXGI_MODE_ROTATION_IDENTITY, DXGI_MODE_ROTATION_ROTATE90,
    DXGI_MODE_ROTATION_ROTATE180, DXGI_MODE_ROTATION_ROTATE270
} DXGI_MODE_ROTATION;
typedef enum DXGI_SWAP_EFFECT {
    DXGI_SWAP_EFFECT_DISCARD = 0, DXGI_SWAP_EFFECT_SEQUENTIAL = 1, DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL = 3, DXGI_SWAP_EFFECT_FLIP_DISCARD = 4
} DXGI_SWAP_EFFECT;
typedef enum DXGI_SWAP_CHAIN_FLAG {
    DXGI_SWAP_CHAIN_FLAG_NONPREROTATED = 1, DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH = 2, DXGI_SWAP_CHAIN_FLAG_GDI_COMPATIBLE = 4,
    DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT = 64, DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING = 2048
} DXGI_SWAP_CHAIN_FLAG;
typedef enum DXGI_SCALING { DXGI_SCALING_STRETCH, DXGI_SCALING_NONE, DXGI_SCALING_ASPECT_RATIO_STRETCH } DXGI_SCALING;
typedef enum DXGI_ALPHA_MODE {
    DXGI_ALPHA_MODE_UNSPECIFIED, DXGI_ALPHA_MODE_PREMULTIPLIED, DXGI_ALPHA_MODE_STRAIGHT, DXGI_ALPHA_MODE_IGNORE
} DXGI_ALPHA_MODE;
typedef enum DXGI_ADAPTER_FLAG { DXGI_ADAPTER_FLAG_NONE, DXGI_ADAPTER_FLAG_REMOTE, DXGI_ADAPTER_FLAG_SOFTWARE } DXGI_ADAPTER_FLAG;
typedef enum DXGI_GPU_PREFERENCE {
    DXGI_GPU_PREFERENCE_UNSPECIFIED, DXGI_GPU_PREFERENCE_MINIMUM_POWER, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE
} DXGI_GPU_PREFERENCE;
typedef enum DXGI_FEATURE { DXGI_FEATURE_PRESENT_ALLOW_TEARING } DXGI_FEATURE;
typedef enum DXGI_MEMORY_SEGMENT_GROUP { DXGI_MEMORY_SEGMENT_GROUP_LOCAL, DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL } DXGI_MEMORY_SEGMENT_GROUP;
typedef enum DXGI_SWAP_CHAIN_COLOR_SPACE_SUPPORT_FLAG {
    DXGI_SWAP_CHAIN_COLOR_SPACE_SUPPORT_FLAG_PRESENT = 1, DXGI_SWAP_CHAIN_COLOR_SPACE_SUPPORT_FLAG_OVERLAY_PRESENT = 2
} DXGI_SWAP_CHAIN_COLOR_SPACE_SUPPORT_FLAG;

typedef struct DXGI_MODE_DESC {
    UINT Width, Height;
    DXGI_RATIONAL RefreshRate;
    DXGI_FORMAT Format;
    DXGI_MODE_SCANLINE_ORDER ScanlineOrdering;
    DXGI_MODE_SCALING Scaling;
} DXGI_MODE_DESC;
typedef struct DXGI_SWAP_CHAIN_DESC {
    DXGI_MODE_DESC BufferDesc;
    DXGI_SAMPLE_DESC SampleDesc;
    DXGI_USAGE BufferUsage;
    UINT BufferCount;
    HWND OutputWindow;
    BOOL Windowed;
    DXGI_SWAP_EFFECT SwapEffect;
    UINT Flags;
} DXGI_SWAP_CHAIN_DESC;
typedef struct DXGI_SWAP_CHAIN_DESC1 {
    UINT Width, Height;
    DXGI_FORMAT Format;
    BOOL Stereo;
    DXGI_SAMPLE_DESC SampleDesc;
    DXGI_USAGE BufferUsage;
    UINT BufferCount;
    DXGI_SCALING Scaling;
    DXGI_SWAP_EFFECT SwapEffect;
    DXGI_ALPHA_MODE AlphaMode;
    UINT Flags;
} DXGI_SWAP_CHAIN_DESC1;
typedef struct DXGI_SWAP_CHAIN_FULLSCREEN_DESC {
    DXGI_RATIONAL RefreshRate;
    DXGI_MODE_SCANLINE_ORDER ScanlineOrdering;
    DXGI_MODE_SCALING Scaling;
    BOOL Windowed;
} DXGI_SWAP_CHAIN_FULLSCREEN_DESC;
typedef struct DXGI_PRESENT_PARAMETERS {
    UINT DirtyRectsCount;
    RECT *pDirtyRects;
    RECT *pScrollRect;
    POINT *pScrollOffset;
} DXGI_PRESENT_PARAMETERS;
typedef struct DXGI_FRAME_STATISTICS {
    UINT PresentCount, PresentRefreshCount, SyncRefreshCount;
    LARGE_INTEGER SyncQPCTime, SyncGPUTime;
} DXGI_FRAME_STATISTICS;
typedef struct DXGI_RGB { float Red, Green, Blue; } DXGI_RGB;
typedef struct DXGI_RGBA { float r, g, b, a; } DXGI_RGBA;
typedef struct DXGI_MATRIX_3X2_F { float _11, _12, _21, _22, _31, _32; } DXGI_MATRIX_3X2_F;
typedef struct DXGI_GAMMA_CONTROL { DXGI_RGB Scale, Offset, GammaCurve[1025]; } DXGI_GAMMA_CONTROL;
typedef struct DXGI_GAMMA_CONTROL_CAPABILITIES {
    BOOL ScaleAndOffsetSupported;
    float MaxConvertedValue, MinConvertedValue;
    UINT NumGammaControlPoints;
    float ControlPointPositions[1025];
} DXGI_GAMMA_CONTROL_CAPABILITIES;
typedef struct DXGI_SURFACE_DESC { UINT Width, Height; DXGI_FORMAT Format; DXGI_SAMPLE_DESC SampleDesc; } DXGI_SURFACE_DESC;
typedef struct DXGI_OUTPUT_DESC {
    WCHAR DeviceName[32];
    RECT DesktopCoordinates;
    BOOL AttachedToDesktop;
    DXGI_MODE_ROTATION Rotation;
    HMONITOR Monitor;
} DXGI_OUTPUT_DESC;
typedef struct DXGI_ADAPTER_DESC {
    WCHAR Description[128];
    UINT VendorId, DeviceId, SubSysId, Revision;
    SIZE_T DedicatedVideoMemory, DedicatedSystemMemory, SharedSystemMemory;
    LUID AdapterLuid;
} DXGI_ADAPTER_DESC;
typedef struct DXGI_ADAPTER_DESC1 {
    WCHAR Description[128];
    UINT VendorId, DeviceId, SubSysId, Revision;
    SIZE_T DedicatedVideoMemory, DedicatedSystemMemory, SharedSystemMemory;
    LUID AdapterLuid;
    UINT Flags;
} DXGI_ADAPTER_DESC1;
typedef struct DXGI_QUERY_VIDEO_MEMORY_INFO { UINT64 Budget, CurrentUsage, AvailableForReservation, CurrentReservation; } DXGI_QUERY_VIDEO_MEMORY_INFO;

/* A description as DXVK writes it, and its way into the one of <T>. */
template <int Characters, class T> struct KitWideDesc {
    uint32_t name[Characters];
    unsigned char rest[sizeof(T) - Characters * sizeof(WCHAR)];
    void give(T *out) const
    {
        WCHAR *text = reinterpret_cast<WCHAR *>(out);
        for (int i = 0; i < Characters; ++i) text[i] = static_cast<WCHAR>(name[i]);
        memcpy(text + Characters, rest, sizeof rest);
    }
};

extern "C++" {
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
    STDMETHOD(GetDisplayModeList)(DXGI_FORMAT format, UINT flags, UINT *count, DXGI_MODE_DESC *modes) PURE;
    STDMETHOD(FindClosestMatchingMode)(const DXGI_MODE_DESC *wanted, DXGI_MODE_DESC *closest, IUnknown *device) PURE;
    STDMETHOD(WaitForVBlank)() PURE;
    STDMETHOD(TakeOwnership)(IUnknown *device, BOOL exclusive) PURE;
    STDMETHOD_(void, ReleaseOwnership)() PURE;
    STDMETHOD(GetGammaControlCapabilities)(DXGI_GAMMA_CONTROL_CAPABILITIES *capabilities) PURE;
    STDMETHOD(SetGammaControl)(const DXGI_GAMMA_CONTROL *gamma) PURE;
    STDMETHOD(GetGammaControl)(DXGI_GAMMA_CONTROL *gamma) PURE;
    STDMETHOD(SetDisplaySurface)(IUnknown *surface) PURE;
    STDMETHOD(GetDisplaySurfaceData)(IUnknown *surface) PURE;
    STDMETHOD(GetFrameStatistics)(DXGI_FRAME_STATISTICS *statistics) PURE;
    HRESULT GetDesc(DXGI_OUTPUT_DESC *desc)
    {
        /* The names are followed by padding on neither side: 128 or 64 bytes, then numbers of 4. */
        KitWideDesc<32, DXGI_OUTPUT_DESC> wide = {};
        HRESULT hr = desc ? KitGetDesc(&wide) : DXGI_ERROR_INVALID_CALL;
        if (SUCCEEDED(hr)) wide.give(desc);
        return hr;
    }
};
struct IDXGIAdapter : IDXGIObject {
    STDMETHOD(EnumOutputs)(UINT index, IDXGIOutput **output) PURE;
    STDMETHOD(KitGetDesc)(void *desc) PURE;
    STDMETHOD(CheckInterfaceSupport)(REFGUID name, LARGE_INTEGER *version) PURE;
    HRESULT GetDesc(DXGI_ADAPTER_DESC *desc)
    {
        alignas(8) KitWideDesc<128, DXGI_ADAPTER_DESC> wide = {};
        HRESULT hr = desc ? KitGetDesc(&wide) : DXGI_ERROR_INVALID_CALL;
        if (SUCCEEDED(hr)) wide.give(desc);
        return hr;
    }
};
struct IDXGIAdapter1 : IDXGIAdapter {
    STDMETHOD(KitGetDesc1)(void *desc) PURE;
    HRESULT GetDesc1(DXGI_ADAPTER_DESC1 *desc)
    {
        alignas(8) KitWideDesc<128, DXGI_ADAPTER_DESC1> wide = {};
        HRESULT hr = desc ? KitGetDesc1(&wide) : DXGI_ERROR_INVALID_CALL;
        if (SUCCEEDED(hr)) wide.give(desc);
        return hr;
    }
};
struct IDXGIAdapter2 : IDXGIAdapter1 {
    STDMETHOD(KitGetDesc2)(void *desc) PURE;
};
struct IDXGIAdapter3 : IDXGIAdapter2 {
    STDMETHOD(RegisterHardwareContentProtectionTeardownStatusEvent)(HANDLE event, DWORD *cookie) PURE;
    STDMETHOD_(void, UnregisterHardwareContentProtectionTeardownStatus)(DWORD cookie) PURE;
    STDMETHOD(QueryVideoMemoryInfo)(UINT node, DXGI_MEMORY_SEGMENT_GROUP group, DXGI_QUERY_VIDEO_MEMORY_INFO *info) PURE;
    STDMETHOD(SetVideoMemoryReservation)(UINT node, DXGI_MEMORY_SEGMENT_GROUP group, UINT64 size) PURE;
    STDMETHOD(RegisterVideoMemoryBudgetChangeNotificationEvent)(HANDLE event, DWORD *cookie) PURE;
    STDMETHOD_(void, UnregisterVideoMemoryBudgetChangeNotification)(DWORD cookie) PURE;
};
struct IDXGISwapChain : IDXGIDeviceSubObject {
    STDMETHOD(Present)(UINT interval, UINT flags) PURE;
    STDMETHOD(GetBuffer)(UINT index, REFIID iid, void **surface) PURE;
    STDMETHOD(SetFullscreenState)(BOOL fullscreen, IDXGIOutput *output) PURE;
    STDMETHOD(GetFullscreenState)(BOOL *fullscreen, IDXGIOutput **output) PURE;
    STDMETHOD(GetDesc)(DXGI_SWAP_CHAIN_DESC *desc) PURE;
    STDMETHOD(ResizeBuffers)(UINT count, UINT width, UINT height, DXGI_FORMAT format, UINT flags) PURE;
    STDMETHOD(ResizeTarget)(const DXGI_MODE_DESC *mode) PURE;
    STDMETHOD(GetContainingOutput)(IDXGIOutput **output) PURE;
    STDMETHOD(GetFrameStatistics)(DXGI_FRAME_STATISTICS *statistics) PURE;
    STDMETHOD(GetLastPresentCount)(UINT *count) PURE;
};
struct IDXGISwapChain1 : IDXGISwapChain {
    STDMETHOD(GetDesc1)(DXGI_SWAP_CHAIN_DESC1 *desc) PURE;
    STDMETHOD(GetFullscreenDesc)(DXGI_SWAP_CHAIN_FULLSCREEN_DESC *desc) PURE;
    STDMETHOD(GetHwnd)(HWND *window) PURE;
    STDMETHOD(GetCoreWindow)(REFIID iid, void **window) PURE;
    STDMETHOD(Present1)(UINT interval, UINT flags, const DXGI_PRESENT_PARAMETERS *parameters) PURE;
    STDMETHOD_(BOOL, IsTemporaryMonoSupported)() PURE;
    STDMETHOD(GetRestrictToOutput)(IDXGIOutput **output) PURE;
    STDMETHOD(SetBackgroundColor)(const DXGI_RGBA *colour) PURE;
    STDMETHOD(GetBackgroundColor)(DXGI_RGBA *colour) PURE;
    STDMETHOD(SetRotation)(DXGI_MODE_ROTATION rotation) PURE;
    STDMETHOD(GetRotation)(DXGI_MODE_ROTATION *rotation) PURE;
};
struct IDXGISwapChain2 : IDXGISwapChain1 {
    STDMETHOD(SetSourceSize)(UINT width, UINT height) PURE;
    STDMETHOD(GetSourceSize)(UINT *width, UINT *height) PURE;
    STDMETHOD(SetMaximumFrameLatency)(UINT frames) PURE;
    STDMETHOD(GetMaximumFrameLatency)(UINT *frames) PURE;
    STDMETHOD_(HANDLE, GetFrameLatencyWaitableObject)() PURE;
    STDMETHOD(SetMatrixTransform)(const DXGI_MATRIX_3X2_F *matrix) PURE;
    STDMETHOD(GetMatrixTransform)(DXGI_MATRIX_3X2_F *matrix) PURE;
};
struct IDXGISwapChain3 : IDXGISwapChain2 {
    STDMETHOD_(UINT, GetCurrentBackBufferIndex)() PURE;
    STDMETHOD(CheckColorSpaceSupport)(DXGI_COLOR_SPACE_TYPE space, UINT *support) PURE;
    STDMETHOD(SetColorSpace1)(DXGI_COLOR_SPACE_TYPE space) PURE;
    STDMETHOD(ResizeBuffers1)(UINT count, UINT width, UINT height, DXGI_FORMAT format, UINT flags, const UINT *nodes, IUnknown *const *queues) PURE;
};
struct IDXGIFactory : IDXGIObject {
    STDMETHOD(EnumAdapters)(UINT index, IDXGIAdapter **adapter) PURE;
    STDMETHOD(MakeWindowAssociation)(HWND window, UINT flags) PURE;
    STDMETHOD(GetWindowAssociation)(HWND *window) PURE;
    STDMETHOD(CreateSwapChain)(IUnknown *device, DXGI_SWAP_CHAIN_DESC *desc, IDXGISwapChain **chain) PURE;
    STDMETHOD(CreateSoftwareAdapter)(HMODULE module, IDXGIAdapter **adapter) PURE;
};
struct IDXGIFactory1 : IDXGIFactory {
    STDMETHOD(EnumAdapters1)(UINT index, IDXGIAdapter1 **adapter) PURE;
    STDMETHOD_(BOOL, IsCurrent)() PURE;
};
struct IDXGIFactory2 : IDXGIFactory1 {
    STDMETHOD_(BOOL, IsWindowedStereoEnabled)() PURE;
    STDMETHOD(CreateSwapChainForHwnd)(IUnknown *device, HWND window, const DXGI_SWAP_CHAIN_DESC1 *desc,
        const DXGI_SWAP_CHAIN_FULLSCREEN_DESC *fullscreen, IDXGIOutput *restrict_to, IDXGISwapChain1 **chain) PURE;
    STDMETHOD(CreateSwapChainForCoreWindow)(IUnknown *device, IUnknown *window, const DXGI_SWAP_CHAIN_DESC1 *desc,
        IDXGIOutput *restrict_to, IDXGISwapChain1 **chain) PURE;
    STDMETHOD(GetSharedResourceAdapterLuid)(HANDLE resource, LUID *luid) PURE;
    STDMETHOD(RegisterStereoStatusWindow)(HWND window, UINT message, DWORD *cookie) PURE;
    STDMETHOD(RegisterStereoStatusEvent)(HANDLE event, DWORD *cookie) PURE;
    STDMETHOD_(void, UnregisterStereoStatus)(DWORD cookie) PURE;
    STDMETHOD(RegisterOcclusionStatusWindow)(HWND window, UINT message, DWORD *cookie) PURE;
    STDMETHOD(RegisterOcclusionStatusEvent)(HANDLE event, DWORD *cookie) PURE;
    STDMETHOD_(void, UnregisterOcclusionStatus)(DWORD cookie) PURE;
    STDMETHOD(CreateSwapChainForComposition)(IUnknown *device, const DXGI_SWAP_CHAIN_DESC1 *desc, IDXGIOutput *restrict_to,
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
    STDMETHOD(CheckFeatureSupport)(DXGI_FEATURE feature, void *data, UINT size) PURE;
};
struct IDXGIFactory6 : IDXGIFactory5 {
    STDMETHOD(EnumAdapterByGpuPreference)(UINT index, DXGI_GPU_PREFERENCE preference, REFIID iid, void **adapter) PURE;
};
}

/* They have the names of dxguid.lib, but each program that asks for one makes its own. */
#define KIT_DXGI_ID(name, l, w1, w2, ...) static const GUID IID_##name __attribute__((unused)) = {l, w1, w2, {__VA_ARGS__}};
KIT_DXGI_ID(IDXGIObject, 0xaec22fb8, 0x76f3, 0x4639, 0x9b, 0xe0, 0x28, 0xeb, 0x43, 0xa6, 0x7a, 0x2e)
KIT_DXGI_ID(IDXGIDeviceSubObject, 0x3d3e0379, 0xf9de, 0x4d58, 0xbb, 0x6c, 0x18, 0xd6, 0x29, 0x92, 0xf1, 0xa6)
KIT_DXGI_ID(IDXGIOutput, 0xae02eedb, 0xc735, 0x4690, 0x8d, 0x52, 0x5a, 0x8d, 0xc2, 0x02, 0x13, 0xaa)
KIT_DXGI_ID(IDXGIAdapter, 0x2411e7e1, 0x12ac, 0x4ccf, 0xbd, 0x14, 0x97, 0x98, 0xe8, 0x53, 0x4d, 0xc0)
KIT_DXGI_ID(IDXGIAdapter1, 0x29038f61, 0x3839, 0x4626, 0x91, 0xfd, 0x08, 0x68, 0x79, 0x01, 0x1a, 0x05)
KIT_DXGI_ID(IDXGIAdapter2, 0x0aa1ae0a, 0xfa0e, 0x4b84, 0x86, 0x44, 0xe0, 0x5f, 0xf8, 0xe5, 0xac, 0xb5)
KIT_DXGI_ID(IDXGIAdapter3, 0x645967a4, 0x1392, 0x4310, 0xa7, 0x98, 0x80, 0x53, 0xce, 0x3e, 0x93, 0xfd)
KIT_DXGI_ID(IDXGISwapChain, 0x310d36a0, 0xd2e7, 0x4c0a, 0xaa, 0x04, 0x6a, 0x9d, 0x23, 0xb8, 0x88, 0x6a)
KIT_DXGI_ID(IDXGISwapChain1, 0x790a45f7, 0x0d42, 0x4876, 0x98, 0x3a, 0x0a, 0x55, 0xcf, 0xe6, 0xf4, 0xaa)
KIT_DXGI_ID(IDXGISwapChain2, 0xa8be2ac4, 0x199f, 0x4946, 0xb3, 0x31, 0x79, 0x59, 0x9f, 0xb9, 0x8d, 0xe7)
KIT_DXGI_ID(IDXGISwapChain3, 0x94d99bdb, 0xf1f8, 0x4ab0, 0xb2, 0x36, 0x7d, 0xa0, 0x17, 0x0e, 0xda, 0xb1)
KIT_DXGI_ID(IDXGIFactory, 0x7b7166ec, 0x21c7, 0x44ae, 0xb2, 0x1a, 0xc9, 0xae, 0x32, 0x1a, 0xe3, 0x69)
KIT_DXGI_ID(IDXGIFactory1, 0x770aae78, 0xf26f, 0x4dba, 0xa8, 0x29, 0x25, 0x3c, 0x83, 0xd1, 0xb3, 0x87)
KIT_DXGI_ID(IDXGIFactory2, 0x50c83a1c, 0xe072, 0x4c48, 0x87, 0xb0, 0x36, 0x30, 0xfa, 0x36, 0xa6, 0xd0)
KIT_DXGI_ID(IDXGIFactory3, 0x25483823, 0xcd46, 0x4c7d, 0x86, 0xca, 0x47, 0xaa, 0x95, 0xb8, 0x37, 0xbd)
KIT_DXGI_ID(IDXGIFactory4, 0x1bc6ea02, 0xef36, 0x464f, 0xbf, 0x0c, 0x21, 0xca, 0x39, 0xe5, 0x16, 0x8a)
KIT_DXGI_ID(IDXGIFactory5, 0x7632e1f5, 0xee65, 0x4dca, 0x87, 0xfd, 0x84, 0xcd, 0x75, 0xf8, 0x83, 0x8d)
KIT_DXGI_ID(IDXGIFactory6, 0xc1b6694f, 0xff09, 0x44a9, 0xb0, 0x3c, 0x77, 0x90, 0x0a, 0x0a, 0x1d, 0x17)
#undef KIT_DXGI_ID

#include "kit_d3d12_ids.h"
extern "C++" {
KIT_UUID(IDXGIObject) KIT_UUID(IDXGIDeviceSubObject) KIT_UUID(IDXGIOutput) KIT_UUID(IDXGIAdapter) KIT_UUID(IDXGIAdapter1)
KIT_UUID(IDXGIAdapter2) KIT_UUID(IDXGIAdapter3) KIT_UUID(IDXGISwapChain) KIT_UUID(IDXGISwapChain1) KIT_UUID(IDXGISwapChain2)
KIT_UUID(IDXGISwapChain3) KIT_UUID(IDXGIFactory) KIT_UUID(IDXGIFactory1) KIT_UUID(IDXGIFactory2) KIT_UUID(IDXGIFactory3)
KIT_UUID(IDXGIFactory4) KIT_UUID(IDXGIFactory5) KIT_UUID(IDXGIFactory6)
}

#include "kit_d3d11_host.h"
static inline HRESULT CreateDXGIFactory(REFIID iid, void **factory) { return kit_dxgi_create_factory(&iid, factory); }
static inline HRESULT CreateDXGIFactory1(REFIID iid, void **factory) { return kit_dxgi_create_factory1(&iid, factory); }
static inline HRESULT CreateDXGIFactory2(UINT flags, REFIID iid, void **factory) { return kit_dxgi_create_factory2(flags, &iid, factory); }
#endif
