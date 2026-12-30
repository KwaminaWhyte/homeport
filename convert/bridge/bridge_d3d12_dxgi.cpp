// The later DXGI interfaces, which Direct3D 12 programs use: factories 2 to 7, adapters 2 to 4 and swap chains 1 to 4.
// The methods they inherit are those of the Direct3D 11 bridge.
#include "bridge_d3d12.h"
#include "threads.h"
#include "../../kit/src/window/pace.h"

#include <algorithm>

namespace bridge12 {
namespace {

struct Inherited { // a method of an older interface, found by its name in the Direct3D 11 bridge
    void (*call)(Cpu *c) = nullptr;
    explicit Inherited(const char *name)
    {
        for (const Bridge *entry = guest_bridge_d3d11_dxgi; entry->name; ++entry)
            if (!std::strcmp(entry->name, name)) call = entry->call;
        if (!call) guest_stop("the bridge has no %s", name);
    }
};

D3D12_NAME(IDXGISwapChain4);

// Adapters: DXVK has a wide text of 4 bytes a letter, and sizes of 64 bits.
struct HostAdapter {
    uint32_t name[128], maker, device, subsystem, revision;
    uint64_t memory[3];
    uint32_t luid[2], flags, graphics_step, compute_step;
};
struct GuestAdapter {
    uint16_t name[128];
    uint32_t maker, device, subsystem, revision, memory[3], luid[2], flags, graphics_step, compute_step;
};
static_assert(sizeof(HostAdapter) == 576 && sizeof(GuestAdapter) == 304);

template <int Slot> void bridge_AdapterDesc(Cpu *c)
{
    HostAdapter from = {};
    HRESULT hr = call_slot<Slot, HRESULT, void *>(com_object(argument(c, 0)), &from);
    if (SUCCEEDED(hr) && argument(c, 1)) {
        auto *to = pointer<GuestAdapter>(argument(c, 1));
        for (int i = 0; i < 128; ++i) to->name[i] = static_cast<uint16_t>(from.name[i]);
        std::memcpy(&to->maker, &from.maker, 16);
        for (int i = 0; i < 3; ++i) to->memory[i] = static_cast<uint32_t>(std::min<uint64_t>(from.memory[i], 0xfffff000u));
        std::memcpy(to->luid, from.luid, 20);
    }
    finish(c, static_cast<uint32_t>(hr), 2);
}

void bridge_Present1(Cpu *c)
{
    PresentParameters<uint64_t> to = {};
    uint32_t given = argument(c, 3);
    if (given) {
        auto *from = pointer<const PresentParameters<uint32_t>>(given);
        to = {from->rect_count, host_pointer(from->rects), host_pointer(from->scroll_rect), host_pointer(from->scroll_offset)};
    }
    HRESULT hr = call_slot<22, HRESULT, uint32_t, uint32_t, const void *>(com_object(argument(c, 0)), argument(c, 1), argument(c, 2), given ? &to : nullptr);
    kit_pace_rest(SUCCEEDED(hr));
    finish(c, static_cast<uint32_t>(hr), 4);
}

void bridge_GetFrameLatencyWaitableObject(Cpu *c)
{
    void *handle = call_slot<33, void *>(com_object(argument(c, 0)));
    guest_waits_outside(true); // this thread now waits for the screen: a virtual clock must give it real time
    finish(c, number_of(handle), 1);
}

void bridge_ResizeBuffers1(Cpu *c)
{
    std::vector<void *> queues;
    uint32_t list = argument(c, 7);
    for (uint32_t i = 0; i < argument(c, 1) && list; ++i) queues.push_back(object_at(M32(list + i * 4)));
    HRESULT hr = call_slot<39, HRESULT, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, const void *, void **>(com_object(argument(c, 0)), argument(c, 1),
        argument(c, 2), argument(c, 3), argument(c, 4), argument(c, 5), argument(c, 6) ? pointer(argument(c, 6)) : nullptr, list ? queues.data() : nullptr);
    finish(c, static_cast<uint32_t>(hr), 8);
}

} // namespace

#define FROM(T, Old, name) {#T "::" #name, [](Cpu *c) { static const Inherited old(#Old "::" #name); old.call(c); }}
#define OBJECT(T, Old) {#T "::QueryInterface", com_query}, {#T "::AddRef", com_addref}, {#T "::Release", com_release}, FROM(T, Old, SetPrivateData), \
    FROM(T, Old, SetPrivateDataInterface), FROM(T, Old, GetPrivateData), FROM(T, Old, GetParent)
#define M(T, name, ...) {#T "::" #name, method<__VA_ARGS__>}
#define REFUSE(T, name, arguments) {#T "::" #name, [](Cpu *c) { refused(#T "::" #name); finish(c, static_cast<uint32_t>(E_NOTIMPL), 1 + arguments); }}

extern "C" const Bridge guest_bridge_d3d12_dxgi[];
extern "C" const Bridge guest_bridge_d3d12_dxgi[] = {
    OBJECT(IDXGIFactory7, IDXGIFactory1), FROM(IDXGIFactory7, IDXGIFactory1, EnumAdapters), FROM(IDXGIFactory7, IDXGIFactory1, MakeWindowAssociation),
    FROM(IDXGIFactory7, IDXGIFactory1, GetWindowAssociation), FROM(IDXGIFactory7, IDXGIFactory1, CreateSwapChain),
    FROM(IDXGIFactory7, IDXGIFactory1, CreateSoftwareAdapter), FROM(IDXGIFactory7, IDXGIFactory1, EnumAdapters1), FROM(IDXGIFactory7, IDXGIFactory1, IsCurrent),
    M(IDXGIFactory7, IsWindowedStereoEnabled, 14, int32_t),
    M(IDXGIFactory7, CreateSwapChainForHwnd, 15, HRESULT, Object, Handle, Place, Place, Object, Out<IDXGISwapChain4_>),
    REFUSE(IDXGIFactory7, CreateSwapChainForCoreWindow, 5), REFUSE(IDXGIFactory7, GetSharedResourceAdapterLuid, 2), REFUSE(IDXGIFactory7, RegisterStereoStatusWindow, 3),
    REFUSE(IDXGIFactory7, RegisterStereoStatusEvent, 2), REFUSE(IDXGIFactory7, UnregisterStereoStatus, 1), REFUSE(IDXGIFactory7, RegisterOcclusionStatusWindow, 3),
    REFUSE(IDXGIFactory7, RegisterOcclusionStatusEvent, 2), REFUSE(IDXGIFactory7, UnregisterOcclusionStatus, 1), REFUSE(IDXGIFactory7, CreateSwapChainForComposition, 4),
    M(IDXGIFactory7, GetCreationFlags, 25, uint32_t), M(IDXGIFactory7, EnumAdapterByLuid, 26, HRESULT, uint64_t, Place, Out<IDXGIAdapter4_>),
    M(IDXGIFactory7, EnumWarpAdapter, 27, HRESULT, Place, Out<IDXGIAdapter4_>), M(IDXGIFactory7, CheckFeatureSupport, 28, HRESULT, uint32_t, Place, uint32_t),
    M(IDXGIFactory7, EnumAdapterByGpuPreference, 29, HRESULT, uint32_t, uint32_t, Place, Out<IDXGIAdapter4_>),
    M(IDXGIFactory7, RegisterAdaptersChangedEvent, 30, HRESULT, Handle, Place), M(IDXGIFactory7, UnregisterAdaptersChangedEvent, 31, HRESULT, uint32_t),

    OBJECT(IDXGIAdapter4, IDXGIAdapter1), FROM(IDXGIAdapter4, IDXGIAdapter1, EnumOutputs), FROM(IDXGIAdapter4, IDXGIAdapter1, GetDesc),
    FROM(IDXGIAdapter4, IDXGIAdapter1, CheckInterfaceSupport), FROM(IDXGIAdapter4, IDXGIAdapter1, GetDesc1), {"IDXGIAdapter4::GetDesc2", bridge_AdapterDesc<11>},
    REFUSE(IDXGIAdapter4, RegisterHardwareContentProtectionTeardownStatusEvent, 2), REFUSE(IDXGIAdapter4, UnregisterHardwareContentProtectionTeardownStatus, 1),
    M(IDXGIAdapter4, QueryVideoMemoryInfo, 14, HRESULT, uint32_t, uint32_t, Place), M(IDXGIAdapter4, SetVideoMemoryReservation, 15, HRESULT, uint32_t, uint32_t, uint64_t),
    M(IDXGIAdapter4, RegisterVideoMemoryBudgetChangeNotificationEvent, 16, HRESULT, Handle, Place),
    M(IDXGIAdapter4, UnregisterVideoMemoryBudgetChangeNotification, 17, void, uint32_t), {"IDXGIAdapter4::GetDesc3", bridge_AdapterDesc<18>},

    OBJECT(IDXGISwapChain4, IDXGISwapChain), FROM(IDXGISwapChain4, IDXGISwapChain, GetDevice), FROM(IDXGISwapChain4, IDXGISwapChain, Present),
    FROM(IDXGISwapChain4, IDXGISwapChain, GetBuffer), FROM(IDXGISwapChain4, IDXGISwapChain, SetFullscreenState), FROM(IDXGISwapChain4, IDXGISwapChain, GetFullscreenState),
    FROM(IDXGISwapChain4, IDXGISwapChain, GetDesc), FROM(IDXGISwapChain4, IDXGISwapChain, ResizeBuffers), FROM(IDXGISwapChain4, IDXGISwapChain, ResizeTarget),
    FROM(IDXGISwapChain4, IDXGISwapChain, GetContainingOutput), FROM(IDXGISwapChain4, IDXGISwapChain, GetFrameStatistics),
    FROM(IDXGISwapChain4, IDXGISwapChain, GetLastPresentCount), M(IDXGISwapChain4, GetDesc1, 18, HRESULT, Place), M(IDXGISwapChain4, GetFullscreenDesc, 19, HRESULT, Place),
    M(IDXGISwapChain4, GetHwnd, 20, HRESULT, HandleOut), REFUSE(IDXGISwapChain4, GetCoreWindow, 2), {"IDXGISwapChain4::Present1", bridge_Present1},
    M(IDXGISwapChain4, IsTemporaryMonoSupported, 23, int32_t), M(IDXGISwapChain4, GetRestrictToOutput, 24, HRESULT, Out<IDXGIOutput_>),
    M(IDXGISwapChain4, SetBackgroundColor, 25, HRESULT, Place), M(IDXGISwapChain4, GetBackgroundColor, 26, HRESULT, Place), M(IDXGISwapChain4, SetRotation, 27, HRESULT, uint32_t),
    M(IDXGISwapChain4, GetRotation, 28, HRESULT, Place), M(IDXGISwapChain4, SetSourceSize, 29, HRESULT, uint32_t, uint32_t), M(IDXGISwapChain4, GetSourceSize, 30, HRESULT, Place, Place),
    M(IDXGISwapChain4, SetMaximumFrameLatency, 31, HRESULT, uint32_t), M(IDXGISwapChain4, GetMaximumFrameLatency, 32, HRESULT, Place),
    {"IDXGISwapChain4::GetFrameLatencyWaitableObject", bridge_GetFrameLatencyWaitableObject}, M(IDXGISwapChain4, SetMatrixTransform, 34, HRESULT, Place),
    M(IDXGISwapChain4, GetMatrixTransform, 35, HRESULT, Place), M(IDXGISwapChain4, GetCurrentBackBufferIndex, 36, uint32_t),
    M(IDXGISwapChain4, CheckColorSpaceSupport, 37, HRESULT, uint32_t, Place), M(IDXGISwapChain4, SetColorSpace1, 38, HRESULT, uint32_t),
    {"IDXGISwapChain4::ResizeBuffers1", bridge_ResizeBuffers1}, M(IDXGISwapChain4, SetHDRMetaData, 40, HRESULT, uint32_t, uint32_t, Place),
    {nullptr, nullptr},
};

} // namespace bridge12
