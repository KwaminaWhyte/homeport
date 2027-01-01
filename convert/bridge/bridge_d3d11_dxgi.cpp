// Direct3D 11 creation, shader reflection entry, and DXGI factory, adapter, output and swap chain methods.
#include "bridge_private_data.h"
#include "bridge_d3d11.h"
#include "../../kit/src/window/pace.h"
#include "threads.h"

#include <algorithm>
#include <chrono>
#include <cmath>

extern "C" void kit_trace(const char *kind, const char *format, ...) __attribute__((format(printf, 2, 3)));

namespace {

template <class Fn, class... A> auto dxgi_call(void *object, int slot, A... args)
{
    using Ret = decltype(std::declval<Fn>()(object, args...));
    Fn fn = vtable_slot<Fn>(object, slot);
    if constexpr (std::is_void_v<Ret>) fn(object, args...);
    else return fn(object, args...);
}

void write_handle_out(uint32_t out, void *object, const char *type)
{
    if (out) M32(out) = object ? wrap_com(object, type) : 0;
}

void bridge_CreateDXGIFactory1(Cpu *c)
{
    const GUID *iid = pointer<const GUID>(argument(c, 0));
    uint32_t out = argument(c, 1);
    const char *type = com_iid_type(*iid);
    if (!type) {
        if (out) M32(out) = 0;
        finish(c, (uint32_t)E_NOINTERFACE, 2);
        return;
    }
    void *factory = nullptr;
    int32_t hr = kit_dxgi_create_factory1(iid, &factory);
    if (factory && out) M32(out) = wrap_com(factory, type);
    else if (out) M32(out) = 0;
    finish(c, (uint32_t)hr, 2);
}

void bridge_CreateDXGIFactory2(Cpu *c)
{
    uint32_t flags = argument(c, 0);
    const GUID *iid = pointer<const GUID>(argument(c, 1));
    uint32_t out = argument(c, 2);
    const char *type = com_iid_type(*iid);
    if (!type) {
        if (out) M32(out) = 0;
        finish(c, (uint32_t)E_NOINTERFACE, 3);
        return;
    }
    void *factory = nullptr;
    int32_t hr = kit_dxgi_create_factory2(flags, iid, &factory);
    if (factory && out) M32(out) = wrap_com(factory, type);
    else if (out) M32(out) = 0;
    finish(c, (uint32_t)hr, 3);
}

void bridge_D3D11CreateDevice(Cpu *c, bool with_swap_chain)
{
    void *adapter = argument(c, 0) ? native_object(argument(c, 0)) : nullptr;
    uint32_t driver_type = argument(c, 1);
    void *software = argument(c, 2) ? object_of(argument(c, 2)) : nullptr;
    uint32_t flags = argument(c, 3);
    const uint32_t *levels = argument(c, 4) ? pointer<const uint32_t>(argument(c, 4)) : nullptr;
    uint32_t level_count = argument(c, 5);
    uint32_t sdk_version = argument(c, 6);
    uint32_t desc_addr = with_swap_chain ? argument(c, 7) : 0;
    uint32_t pp_swap = with_swap_chain ? argument(c, 8) : 0;
    uint32_t pp_device = with_swap_chain ? argument(c, 9) : argument(c, 7);
    uint32_t p_level = with_swap_chain ? argument(c, 10) : argument(c, 8);
    uint32_t pp_context = with_swap_chain ? argument(c, 11) : argument(c, 9);

    if (pp_swap) M32(pp_swap) = 0;
    if (pp_device) M32(pp_device) = 0;
    if (pp_context) M32(pp_context) = 0;
    uint32_t chosen_level = 0;
    void *swap_chain = nullptr, *device = nullptr, *context = nullptr;
    int32_t hr;
    if (with_swap_chain) {
        const GuestSwapChainDesc *guest = pointer<const GuestSwapChainDesc>(desc_addr);
        kit_d3d11_swap_chain_desc desc = convert_swap_chain_desc(guest);
        hr = kit_d3d11_create_device_and_swap_chain(adapter, driver_type, software, flags, levels, level_count,
            sdk_version, &desc, &swap_chain, &device, &chosen_level, &context);
        if (pp_swap && swap_chain) M32(pp_swap) = wrap_com(swap_chain, "IDXGISwapChain");
    } else {
        hr = kit_d3d11_create_device(adapter, driver_type, software, flags, levels, level_count,
            sdk_version, &device, &chosen_level, &context);
    }
    if (pp_device && device) M32(pp_device) = wrap_com(device, "ID3D11Device");
    if (pp_context && context) M32(pp_context) = wrap_com(context, "ID3D11DeviceContext");
    if (p_level) M32(p_level) = chosen_level;
    finish(c, (uint32_t)hr, with_swap_chain ? 12 : 10);
}

void bridge_D3D11CreateDevice(Cpu *c) { bridge_D3D11CreateDevice(c, false); }
void bridge_D3D11CreateDeviceAndSwapChain(Cpu *c) { bridge_D3D11CreateDevice(c, true); }

// -- DXGI objects -----------------------------------------------------------

void bridge_DXGI_GetParent(Cpu *c)
{
    void *object = native_object(argument(c, 0));
    const GUID *iid = pointer<const GUID>(argument(c, 1));
    uint32_t out = argument(c, 2);
    const char *type = com_iid_type(*iid);
    if (!type) {
        if (out) M32(out) = 0;
        finish_method(c, (uint32_t)E_NOINTERFACE, 2);
        return;
    }
    void *parent = nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, const GUID &, void **);
    HRESULT hr = dxgi_call<Fn>(object, 6, *iid, &parent);
    if (SUCCEEDED(hr) && parent && out) M32(out) = wrap_com(parent, type);
    else if (out) M32(out) = 0;
    finish_method(c, (uint32_t)hr, 2);
}

void bridge_DXGI_GetDevice(Cpu *c)
{
    void *object = native_object(argument(c, 0));
    const GUID *iid = pointer<const GUID>(argument(c, 1));
    uint32_t out = argument(c, 2);
    const char *type = com_iid_type(*iid);
    if (!type) {
        if (out) M32(out) = 0;
        finish_method(c, (uint32_t)E_NOINTERFACE, 2);
        return;
    }
    void *device = nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, const GUID &, void **);
    HRESULT hr = dxgi_call<Fn>(object, 7, *iid, &device);
    if (SUCCEEDED(hr) && device && out) M32(out) = wrap_com(device, type);
    else if (out) M32(out) = 0;
    finish_method(c, (uint32_t)hr, 2);
}

void bridge_DXGI_SetPrivateData(Cpu *c)
{
    void *object = native_object(argument(c, 0));
    const GUID *guid = pointer<const GUID>(argument(c, 1));
    uint32_t size = argument(c, 2), data = argument(c, 3);
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, const GUID &, UINT, const void *);
    HRESULT hr = dxgi_call<Fn>(object, 3, *guid, size, data ? pointer<const void>(data) : nullptr);
    finish_method(c, (uint32_t)hr, 3);
}

void bridge_SwapChain_Present(Cpu *c)
{
    using Clock = std::chrono::steady_clock;
    static auto previous = Clock::now();
    static double total_interval = 0, longest_interval = 0, total_call = 0, longest_call = 0;
    static int frames = 0;
    auto started = Clock::now();
    void *chain = native_object(argument(c, 0));
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, uint32_t, uint32_t);
    HRESULT hr = dxgi_call<Fn>(chain, 8, argument(c, 1), argument(c, 2));
    auto finished = Clock::now();
    double interval = std::chrono::duration<double, std::milli>(started - previous).count();
    double call = std::chrono::duration<double, std::milli>(finished - started).count();
    previous = finished;
    if (interval > 50) kit_trace("frame", "long interval=%.1f present=%.1f sync=%u flags=0x%x hr=0x%x", interval, call, argument(c, 1), argument(c, 2), (unsigned)hr);
    total_interval += interval, total_call += call;
    longest_interval = std::max(longest_interval, interval), longest_call = std::max(longest_call, call);
    if (++frames >= 30) {
        kit_trace("frame", "%d frames interval avg=%.1f max=%.1f present avg=%.1f max=%.1f hr=0x%x", frames,
            total_interval / frames, longest_interval, total_call / frames, longest_call, (unsigned)hr);
        total_interval = longest_interval = total_call = longest_call = 0, frames = 0;
    }
    kit_pace_rest(SUCCEEDED(hr));
    finish_method(c, (uint32_t)hr, 2);
}

void bridge_SwapChain_GetBuffer(Cpu *c)
{
    void *chain = native_object(argument(c, 0));
    const GUID *iid = pointer<const GUID>(argument(c, 2));
    uint32_t out = argument(c, 3);
    const char *type = com_iid_type(*iid);
    if (!type) {
        if (out) M32(out) = 0;
        finish_method(c, (uint32_t)E_NOINTERFACE, 3);
        return;
    }
    void *surface = nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, uint32_t, const GUID &, void **);
    HRESULT hr = dxgi_call<Fn>(chain, 9, argument(c, 1), *iid, &surface);
    if (SUCCEEDED(hr) && surface && out) M32(out) = wrap_com(surface, type);
    else if (out) M32(out) = 0;
    finish_method(c, (uint32_t)hr, 3);
}

void bridge_SwapChain_SetFullscreenState(Cpu *c)
{
    void *chain = native_object(argument(c, 0));
    void *output = argument(c, 2) ? native_object(argument(c, 2)) : nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, int32_t, void *);
    HRESULT hr = dxgi_call<Fn>(chain, 10, (int32_t)argument(c, 1), output);
    finish_method(c, (uint32_t)hr, 2);
}

void bridge_SwapChain_GetFullscreenState(Cpu *c)
{
    void *chain = native_object(argument(c, 0));
    uint32_t full_addr = argument(c, 1), out = argument(c, 2);
    int32_t full = 0;
    void *output = nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, int32_t *, void **);
    HRESULT hr = dxgi_call<Fn>(chain, 11, full_addr ? &full : nullptr, out ? &output : nullptr);
    if (full_addr) M32(full_addr) = full ? 1 : 0;
    if (out) M32(out) = output ? wrap_com(output, "IDXGIOutput") : 0;
    finish_method(c, (uint32_t)hr, 2);
}

void bridge_SwapChain_GetDesc(Cpu *c)
{
    void *chain = native_object(argument(c, 0));
    uint32_t out = argument(c, 1);
    kit_d3d11_swap_chain_desc host = {};
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, kit_d3d11_swap_chain_desc *);
    HRESULT hr = dxgi_call<Fn>(chain, 12, &host);
    if (out && SUCCEEDED(hr)) {
        GuestSwapChainDesc *g = pointer<GuestSwapChainDesc>(out);
        g->width = host.width; g->height = host.height;
        g->refresh_num = host.refresh_num; g->refresh_den = host.refresh_den;
        g->format = host.format; g->scanline = host.scanline; g->scaling = host.scaling;
        g->sample_count = host.sample_count; g->sample_quality = host.sample_quality;
        g->buffer_usage = host.buffer_usage; g->buffer_count = host.buffer_count;
        g->output_window = host.output_window ? number_of(host.output_window) : 0;
        g->windowed = host.windowed; g->swap_effect = host.swap_effect; g->flags = host.flags;
    }
    finish_method(c, (uint32_t)hr, 1);
}

void bridge_SwapChain_ResizeBuffers(Cpu *c)
{
    void *chain = native_object(argument(c, 0));
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
    HRESULT hr = dxgi_call<Fn>(chain, 13, argument(c, 1), argument(c, 2), argument(c, 3), argument(c, 4), argument(c, 5));
    finish_method(c, (uint32_t)hr, 5);
}

void bridge_SwapChain_ResizeTarget(Cpu *c)
{
    void *chain = native_object(argument(c, 0));
    const void *desc = argument(c, 1) ? pointer<const void>(argument(c, 1)) : nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, const void *);
    HRESULT hr = dxgi_call<Fn>(chain, 14, desc);
    finish_method(c, (uint32_t)hr, 1);
}

void bridge_SwapChain_GetContainingOutput(Cpu *c)
{
    void *chain = native_object(argument(c, 0));
    uint32_t out = argument(c, 1);
    void *output = nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, void **);
    HRESULT hr = dxgi_call<Fn>(chain, 15, out ? &output : nullptr);
    if (out) M32(out) = output ? wrap_com(output, "IDXGIOutput") : 0;
    finish_method(c, (uint32_t)hr, 1);
}

void bridge_SwapChain_GetFrameStatistics(Cpu *c)
{
    void *chain = native_object(argument(c, 0));
    uint32_t out = argument(c, 1);
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, void *);
    HRESULT hr = dxgi_call<Fn>(chain, 16, out ? pointer<void>(out) : nullptr);
    finish_method(c, (uint32_t)hr, 1);
}

void bridge_SwapChain_GetLastPresentCount(Cpu *c)
{
    void *chain = native_object(argument(c, 0));
    uint32_t out = argument(c, 1);
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, UINT *);
    HRESULT hr = dxgi_call<Fn>(chain, 17, out ? pointer<UINT>(out) : nullptr);
    finish_method(c, (uint32_t)hr, 1);
}

void bridge_Factory_EnumAdapters(Cpu *c, int slot, bool one)
{
    void *factory = native_object(argument(c, 0));
    uint32_t out = argument(c, 2);
    void *adapter = nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, uint32_t, void **);
    HRESULT hr = dxgi_call<Fn>(factory, slot, argument(c, 1), out ? &adapter : nullptr);
    if (out) M32(out) = adapter ? wrap_com(adapter, one ? "IDXGIAdapter1" : "IDXGIAdapter") : 0;
    finish_method(c, (uint32_t)hr, 2);
}
void bridge_Factory_EnumAdapters(Cpu *c) { bridge_Factory_EnumAdapters(c, 7, false); }
void bridge_Factory1_EnumAdapters1(Cpu *c) { bridge_Factory_EnumAdapters(c, 12, true); }

void bridge_Factory_MakeWindowAssociation(Cpu *c)
{
    void *factory = native_object(argument(c, 0));
    void *window = argument(c, 1) ? object_of(argument(c, 1)) : nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, void *, uint32_t);
    HRESULT hr = dxgi_call<Fn>(factory, 8, window, argument(c, 2));
    finish_method(c, (uint32_t)hr, 2);
}

void bridge_Factory_GetWindowAssociation(Cpu *c)
{
    void *factory = native_object(argument(c, 0));
    uint32_t out = argument(c, 1);
    void *window = nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, void **);
    HRESULT hr = dxgi_call<Fn>(factory, 9, out ? &window : nullptr);
    if (out) M32(out) = window ? number_of(window) : 0;
    finish_method(c, (uint32_t)hr, 1);
}

void bridge_Factory_CreateSwapChain(Cpu *c)
{
    void *factory = native_object(argument(c, 0));
    void *device = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    const GuestSwapChainDesc *g = pointer<const GuestSwapChainDesc>(argument(c, 2));
    kit_d3d11_swap_chain_desc desc = convert_swap_chain_desc(g);
    uint32_t out = argument(c, 3);
    void *chain = nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, void *, const kit_d3d11_swap_chain_desc *, void **);
    HRESULT hr = dxgi_call<Fn>(factory, 10, device, &desc, out ? &chain : nullptr);
    if (out) M32(out) = chain ? wrap_com(chain, "IDXGISwapChain") : 0;
    finish_method(c, (uint32_t)hr, 3);
}

void bridge_Factory_CreateSoftwareAdapter(Cpu *c)
{
    void *factory = native_object(argument(c, 0));
    uint32_t out = argument(c, 2);
    void *adapter = nullptr;
    void *module = argument(c, 1) ? object_of(argument(c, 1)) : nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, void *, void **);
    HRESULT hr = dxgi_call<Fn>(factory, 11, module, out ? &adapter : nullptr);
    if (out) M32(out) = adapter ? wrap_com(adapter, "IDXGIAdapter") : 0;
    finish_method(c, (uint32_t)hr, 2);
}

void bridge_Factory1_IsCurrent(Cpu *c)
{
    void *factory = native_object(argument(c, 0));
    using Fn = int32_t (STDMETHODCALLTYPE *)(void *);
    finish_method(c, (uint32_t)dxgi_call<Fn>(factory, 13), 0);
}

void bridge_Adapter_EnumOutputs(Cpu *c)
{
    void *adapter = native_object(argument(c, 0));
    uint32_t out = argument(c, 2);
    void *output = nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, uint32_t, void **);
    HRESULT hr = dxgi_call<Fn>(adapter, 7, argument(c, 1), out ? &output : nullptr);
    if (out) M32(out) = output ? wrap_com(output, "IDXGIOutput") : 0;
    finish_method(c, (uint32_t)hr, 2);
}

void write_adapter_desc(uint32_t out, const uint8_t *storage, bool with_flags)
{
    if (!out) return;
    // DXVK is built with a 4-byte wchar_t, so its DXGI_ADAPTER_DESC has 512-byte Description.
    uint8_t *g = reinterpret_cast<uint8_t *>(pointer<uint8_t>(out));
    for (int i = 0; i < 128; i++) {
        uint16_t c = 0;
        memcpy(&c, storage + i * 4, 2);
        memcpy(g + i * 2, &c, 2);
    }
    uint32_t vendor, device, subsys, revision;
    memcpy(&vendor, storage + 512, 4); memcpy(&device, storage + 516, 4);
    memcpy(&subsys, storage + 520, 4); memcpy(&revision, storage + 524, 4);
    memcpy(g + 256, &vendor, 4); memcpy(g + 260, &device, 4);
    memcpy(g + 264, &subsys, 4); memcpy(g + 268, &revision, 4);
    uint64_t video, system, shared;
    memcpy(&video, storage + 528, 8); memcpy(&system, storage + 536, 8); memcpy(&shared, storage + 544, 8);
    uint32_t v32 = (uint32_t)video, s32 = (uint32_t)system, sh32 = (uint32_t)shared;
    memcpy(g + 272, &v32, 4); memcpy(g + 276, &s32, 4); memcpy(g + 280, &sh32, 4);
    memcpy(g + 284, storage + 552, 8);
    if (with_flags) memcpy(g + 292, storage + 560, 4);
}

void bridge_Adapter_GetDesc(Cpu *c, int slot, bool desc1)
{
    void *adapter = native_object(argument(c, 0));
    uint32_t out = argument(c, 1);
    alignas(8) uint8_t storage[640] = {};
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, void *);
    HRESULT hr = dxgi_call<Fn>(adapter, slot, storage);
    if (out && SUCCEEDED(hr)) write_adapter_desc(out, storage, desc1);
    finish_method(c, (uint32_t)hr, 1);
}
void bridge_Adapter_GetDesc(Cpu *c) { bridge_Adapter_GetDesc(c, 8, false); }
void bridge_Adapter1_GetDesc1(Cpu *c) { bridge_Adapter_GetDesc(c, 10, true); }

void bridge_Adapter_CheckInterfaceSupport(Cpu *c)
{
    void *adapter = native_object(argument(c, 0));
    const GUID *iid = pointer<const GUID>(argument(c, 1));
    uint32_t out = argument(c, 2);
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, const GUID &, void *);
    HRESULT hr = dxgi_call<Fn>(adapter, 9, *iid, out ? pointer<void>(out) : nullptr);
    finish_method(c, (uint32_t)hr, 2);
}

void bridge_Output_GetDesc(Cpu *c)
{
    void *output = native_object(argument(c, 0));
    uint32_t out = argument(c, 1);
    alignas(8) uint8_t storage[256] = {};
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, void *);
    HRESULT hr = dxgi_call<Fn>(output, 7, storage);
    if (out && SUCCEEDED(hr)) {
        // DXVK has a 4-byte wchar_t: DeviceName is 128 bytes, then the rect, flags and monitor.
        uint8_t *g = reinterpret_cast<uint8_t *>(pointer<uint8_t>(out));
        for (int i = 0; i < 32; i++) {
            uint16_t ch = 0;
            memcpy(&ch, storage + i * 4, 2);
            memcpy(g + i * 2, &ch, 2);
        }
        memcpy(g + 64, storage + 128, 16);
        memcpy(g + 80, storage + 144, 4);
        memcpy(g + 84, storage + 148, 4);
        void *monitor;
        memcpy(&monitor, storage + 152, sizeof monitor);
        uint32_t handle = monitor ? number_of(monitor) : 0;
        memcpy(g + 88, &handle, 4);
    }
    finish_method(c, (uint32_t)hr, 1);
}

void bridge_Output_GetDisplayModeList(Cpu *c)
{
    void *output = native_object(argument(c, 0));
    uint32_t out_count = argument(c, 3), out_modes = argument(c, 4);
    UINT count = 0;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, uint32_t, uint32_t, UINT *, void *);
    HRESULT hr = dxgi_call<Fn>(output, 8, argument(c, 1), argument(c, 2),
        out_count ? pointer<UINT>(out_count) : nullptr, out_modes ? pointer<void>(out_modes) : nullptr);
    (void)count;
    finish_method(c, (uint32_t)hr, 4);
}

void bridge_Output_FindClosestMatchingMode(Cpu *c)
{
    void *output = native_object(argument(c, 0));
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, const void *, void *, void *);
    HRESULT hr = dxgi_call<Fn>(output, 9,
        argument(c, 1) ? pointer<const void>(argument(c, 1)) : nullptr,
        argument(c, 2) ? pointer<void>(argument(c, 2)) : nullptr,
        argument(c, 3) ? native_object(argument(c, 3)) : nullptr);
    finish_method(c, (uint32_t)hr, 3);
}

void bridge_Output_WaitForVBlank(Cpu *c)
{
    void *output = native_object(argument(c, 0));
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *);
    finish_method(c, (uint32_t)dxgi_call<Fn>(output, 10), 0);
}

void bridge_Output_TakeOwnership(Cpu *c)
{
    void *output = native_object(argument(c, 0));
    void *device = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, void *, int32_t);
    finish_method(c, (uint32_t)dxgi_call<Fn>(output, 11, device, (int32_t)argument(c, 2)), 2);
}

void bridge_Output_ReleaseOwnership(Cpu *c)
{
    void *output = native_object(argument(c, 0));
    using Fn = void (STDMETHODCALLTYPE *)(void *);
    dxgi_call<Fn>(output, 12);
    finish_method(c, 0, 0);
}

void bridge_Output_GammaControlCapabilities(Cpu *c)
{
    void *output = native_object(argument(c, 0));
    uint32_t out = argument(c, 1);
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, void *);
    HRESULT hr = dxgi_call<Fn>(output, 13, out ? pointer<void>(out) : nullptr);
    finish_method(c, (uint32_t)hr, 1);
}

void bridge_Output_SetGammaControl(Cpu *c)
{
    void *output = native_object(argument(c, 0));
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, const void *);
    HRESULT hr = dxgi_call<Fn>(output, 14, argument(c, 1) ? pointer<const void>(argument(c, 1)) : nullptr);
    finish_method(c, (uint32_t)hr, 1);
}

void bridge_Output_GetGammaControl(Cpu *c)
{
    void *output = native_object(argument(c, 0));
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, void *);
    HRESULT hr = dxgi_call<Fn>(output, 15, argument(c, 1) ? pointer<void>(argument(c, 1)) : nullptr);
    finish_method(c, (uint32_t)hr, 1);
}

void bridge_Output_SetDisplaySurface(Cpu *c)
{
    void *output = native_object(argument(c, 0));
    void *surface = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, void *);
    finish_method(c, (uint32_t)dxgi_call<Fn>(output, 16, surface), 1);
}

void bridge_Output_GetDisplaySurfaceData(Cpu *c)
{
    void *output = native_object(argument(c, 0));
    void *surface = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, void *);
    finish_method(c, (uint32_t)dxgi_call<Fn>(output, 17, surface), 1);
}

void bridge_Output_GetFrameStatistics(Cpu *c)
{
    void *output = native_object(argument(c, 0));
    uint32_t out = argument(c, 1);
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, void *);
    HRESULT hr = dxgi_call<Fn>(output, 18, out ? pointer<void>(out) : nullptr);
    finish_method(c, (uint32_t)hr, 1);
}

void bridge_Device_GetAdapter(Cpu *c)
{
    void *device = native_object(argument(c, 0));
    uint32_t out = argument(c, 1);
    void *adapter = nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, void **);
    HRESULT hr = dxgi_call<Fn>(device, 7, out ? &adapter : nullptr);
    if (out) M32(out) = adapter ? wrap_com(adapter, "IDXGIAdapter") : 0;
    finish_method(c, (uint32_t)hr, 1);
}

void bridge_Device_SetGPUThreadPriority(Cpu *c)
{
    void *device = native_object(argument(c, 0));
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, int32_t);
    finish_method(c, (uint32_t)dxgi_call<Fn>(device, 10, (int32_t)argument(c, 1)), 1);
}

void bridge_Device_GetGPUThreadPriority(Cpu *c)
{
    void *device = native_object(argument(c, 0));
    uint32_t out = argument(c, 1);
    int32_t priority = 0;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, int32_t *);
    HRESULT hr = dxgi_call<Fn>(device, 11, &priority);
    if (out) M32(out) = (uint32_t)priority;
    finish_method(c, (uint32_t)hr, 1);
}

void bridge_Device_SetMaximumFrameLatency(Cpu *c)
{
    void *device = native_object(argument(c, 0));
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, uint32_t);
    finish_method(c, (uint32_t)dxgi_call<Fn>(device, 12, argument(c, 1)), 1);
}

void bridge_Device_GetMaximumFrameLatency(Cpu *c)
{
    void *device = native_object(argument(c, 0));
    uint32_t out = argument(c, 1);
    UINT latency = 0;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, UINT *);
    HRESULT hr = dxgi_call<Fn>(device, 13, out ? &latency : nullptr);
    if (out) M32(out) = latency;
    finish_method(c, (uint32_t)hr, 1);
}

void bridge_Surface_GetDesc(Cpu *c)
{
    void *surface = native_object(argument(c, 0));
    uint32_t out = argument(c, 1);
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, void *);
    HRESULT hr = dxgi_call<Fn>(surface, 8, out ? pointer<void>(out) : nullptr);
    finish_method(c, (uint32_t)hr, 1);
}

void bridge_Resource_GetSharedHandle(Cpu *c)
{
    void *resource = native_object(argument(c, 0));
    uint32_t out = argument(c, 1);
    void *handle = nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, void **);
    HRESULT hr = dxgi_call<Fn>(resource, 8, out ? &handle : nullptr);
    if (out) M32(out) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(handle)); // a number of 32 bits already
    finish_method(c, (uint32_t)hr, 1);
}

// Whoever has it may be another thread of the program, so they run meanwhile.
void bridge_KeyedMutex_AcquireSync(Cpu *c)
{
    void *mutex = native_object(argument(c, 0));
    const uint64_t key = argument(c, 1) | static_cast<uint64_t>(argument(c, 2)) << 32;
    HRESULT result = S_OK;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, uint64_t, uint32_t);
    guest_wait([&] { return (result = dxgi_call<Fn>(mutex, 8, key, 0u)) != static_cast<HRESULT>(WAIT_TIMEOUT); }, argument(c, 3), {"a picture that two devices share"});
    finish_method(c, static_cast<uint32_t>(result), 3);
}
void bridge_KeyedMutex_ReleaseSync(Cpu *c)
{
    void *mutex = native_object(argument(c, 0));
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, uint64_t);
    finish_method(c, static_cast<uint32_t>(dxgi_call<Fn>(mutex, 9, argument(c, 1) | static_cast<uint64_t>(argument(c, 2)) << 32)), 2);
}

} // anonymous namespace

BRIDGE_TABLE(guest_bridge_d3d11_dxgi) {
    {"CreateDXGIFactory", bridge_CreateDXGIFactory1}, {"CreateDXGIFactory1", bridge_CreateDXGIFactory1},
    {"CreateDXGIFactory2", bridge_CreateDXGIFactory2},
    {"D3D11CreateDevice", bridge_D3D11CreateDevice},
    {"D3D11CreateDeviceAndSwapChain", bridge_D3D11CreateDeviceAndSwapChain},
    {"IDXGIObject::QueryInterface", com_query}, {"IDXGIObject::AddRef", com_addref}, {"IDXGIObject::Release", com_release},
    {"IDXGIObject::SetPrivateData", bridge_DXGI_SetPrivateData}, {"IDXGIObject::SetPrivateDataInterface", set_private_interface<4>},
    {"IDXGIObject::GetPrivateData", get_private_data<5>}, {"IDXGIObject::GetParent", bridge_DXGI_GetParent},
    {"IDXGIDeviceSubObject::QueryInterface", com_query}, {"IDXGIDeviceSubObject::AddRef", com_addref}, {"IDXGIDeviceSubObject::Release", com_release},
    {"IDXGIDeviceSubObject::SetPrivateData", bridge_DXGI_SetPrivateData}, {"IDXGIDeviceSubObject::SetPrivateDataInterface", set_private_interface<4>},
    {"IDXGIDeviceSubObject::GetPrivateData", get_private_data<5>}, {"IDXGIDeviceSubObject::GetParent", bridge_DXGI_GetParent},
    {"IDXGIDeviceSubObject::GetDevice", bridge_DXGI_GetDevice},
    {"IDXGISwapChain::QueryInterface", com_query}, {"IDXGISwapChain::AddRef", com_addref}, {"IDXGISwapChain::Release", com_release},
    {"IDXGISwapChain::SetPrivateData", bridge_DXGI_SetPrivateData}, {"IDXGISwapChain::SetPrivateDataInterface", set_private_interface<4>},
    {"IDXGISwapChain::GetPrivateData", get_private_data<5>}, {"IDXGISwapChain::GetParent", bridge_DXGI_GetParent},
    {"IDXGISwapChain::GetDevice", bridge_DXGI_GetDevice}, {"IDXGISwapChain::Present", bridge_SwapChain_Present},
    {"IDXGISwapChain::GetBuffer", bridge_SwapChain_GetBuffer}, {"IDXGISwapChain::SetFullscreenState", bridge_SwapChain_SetFullscreenState},
    {"IDXGISwapChain::GetFullscreenState", bridge_SwapChain_GetFullscreenState}, {"IDXGISwapChain::GetDesc", bridge_SwapChain_GetDesc},
    {"IDXGISwapChain::ResizeBuffers", bridge_SwapChain_ResizeBuffers}, {"IDXGISwapChain::ResizeTarget", bridge_SwapChain_ResizeTarget},
    {"IDXGISwapChain::GetContainingOutput", bridge_SwapChain_GetContainingOutput}, {"IDXGISwapChain::GetFrameStatistics", bridge_SwapChain_GetFrameStatistics},
    {"IDXGISwapChain::GetLastPresentCount", bridge_SwapChain_GetLastPresentCount},
    {"IDXGIFactory::QueryInterface", com_query}, {"IDXGIFactory::AddRef", com_addref}, {"IDXGIFactory::Release", com_release},
    {"IDXGIFactory::SetPrivateData", bridge_DXGI_SetPrivateData}, {"IDXGIFactory::SetPrivateDataInterface", set_private_interface<4>},
    {"IDXGIFactory::GetPrivateData", get_private_data<5>}, {"IDXGIFactory::GetParent", bridge_DXGI_GetParent},
    {"IDXGIFactory::EnumAdapters", bridge_Factory_EnumAdapters}, {"IDXGIFactory::MakeWindowAssociation", bridge_Factory_MakeWindowAssociation},
    {"IDXGIFactory::GetWindowAssociation", bridge_Factory_GetWindowAssociation}, {"IDXGIFactory::CreateSwapChain", bridge_Factory_CreateSwapChain},
    {"IDXGIFactory::CreateSoftwareAdapter", bridge_Factory_CreateSoftwareAdapter},
    {"IDXGIFactory1::QueryInterface", com_query}, {"IDXGIFactory1::AddRef", com_addref}, {"IDXGIFactory1::Release", com_release},
    {"IDXGIFactory1::SetPrivateData", bridge_DXGI_SetPrivateData}, {"IDXGIFactory1::SetPrivateDataInterface", set_private_interface<4>},
    {"IDXGIFactory1::GetPrivateData", get_private_data<5>}, {"IDXGIFactory1::GetParent", bridge_DXGI_GetParent},
    {"IDXGIFactory1::EnumAdapters", bridge_Factory_EnumAdapters}, {"IDXGIFactory1::MakeWindowAssociation", bridge_Factory_MakeWindowAssociation},
    {"IDXGIFactory1::GetWindowAssociation", bridge_Factory_GetWindowAssociation}, {"IDXGIFactory1::CreateSwapChain", bridge_Factory_CreateSwapChain},
    {"IDXGIFactory1::CreateSoftwareAdapter", bridge_Factory_CreateSoftwareAdapter}, {"IDXGIFactory1::EnumAdapters1", bridge_Factory1_EnumAdapters1},
    {"IDXGIFactory1::IsCurrent", bridge_Factory1_IsCurrent},
    {"IDXGIAdapter::QueryInterface", com_query}, {"IDXGIAdapter::AddRef", com_addref}, {"IDXGIAdapter::Release", com_release},
    {"IDXGIAdapter::SetPrivateData", bridge_DXGI_SetPrivateData}, {"IDXGIAdapter::SetPrivateDataInterface", set_private_interface<4>},
    {"IDXGIAdapter::GetPrivateData", get_private_data<5>}, {"IDXGIAdapter::GetParent", bridge_DXGI_GetParent},
    {"IDXGIAdapter::EnumOutputs", bridge_Adapter_EnumOutputs}, {"IDXGIAdapter::GetDesc", bridge_Adapter_GetDesc},
    {"IDXGIAdapter::CheckInterfaceSupport", bridge_Adapter_CheckInterfaceSupport},
    {"IDXGIAdapter1::QueryInterface", com_query}, {"IDXGIAdapter1::AddRef", com_addref}, {"IDXGIAdapter1::Release", com_release},
    {"IDXGIAdapter1::SetPrivateData", bridge_DXGI_SetPrivateData}, {"IDXGIAdapter1::SetPrivateDataInterface", set_private_interface<4>},
    {"IDXGIAdapter1::GetPrivateData", get_private_data<5>}, {"IDXGIAdapter1::GetParent", bridge_DXGI_GetParent},
    {"IDXGIAdapter1::EnumOutputs", bridge_Adapter_EnumOutputs}, {"IDXGIAdapter1::GetDesc", bridge_Adapter_GetDesc},
    {"IDXGIAdapter1::CheckInterfaceSupport", bridge_Adapter_CheckInterfaceSupport}, {"IDXGIAdapter1::GetDesc1", bridge_Adapter1_GetDesc1},
    {"IDXGIOutput::QueryInterface", com_query}, {"IDXGIOutput::AddRef", com_addref}, {"IDXGIOutput::Release", com_release},
    {"IDXGIOutput::SetPrivateData", bridge_DXGI_SetPrivateData}, {"IDXGIOutput::SetPrivateDataInterface", set_private_interface<4>},
    {"IDXGIOutput::GetPrivateData", get_private_data<5>}, {"IDXGIOutput::GetParent", bridge_DXGI_GetParent},
    {"IDXGIOutput::GetDesc", bridge_Output_GetDesc}, {"IDXGIOutput::GetDisplayModeList", bridge_Output_GetDisplayModeList},
    {"IDXGIOutput::FindClosestMatchingMode", bridge_Output_FindClosestMatchingMode}, {"IDXGIOutput::WaitForVBlank", bridge_Output_WaitForVBlank},
    {"IDXGIOutput::TakeOwnership", bridge_Output_TakeOwnership}, {"IDXGIOutput::ReleaseOwnership", bridge_Output_ReleaseOwnership},
    {"IDXGIOutput::GetGammaControlCapabilities", bridge_Output_GammaControlCapabilities}, {"IDXGIOutput::SetGammaControl", bridge_Output_SetGammaControl},
    {"IDXGIOutput::GetGammaControl", bridge_Output_GetGammaControl}, {"IDXGIOutput::SetDisplaySurface", bridge_Output_SetDisplaySurface},
    {"IDXGIOutput::GetDisplaySurfaceData", bridge_Output_GetDisplaySurfaceData}, {"IDXGIOutput::GetFrameStatistics", bridge_Output_GetFrameStatistics},
    {"IDXGIDevice::QueryInterface", com_query}, {"IDXGIDevice::AddRef", com_addref}, {"IDXGIDevice::Release", com_release},
    {"IDXGIDevice::SetPrivateData", bridge_DXGI_SetPrivateData}, {"IDXGIDevice::SetPrivateDataInterface", set_private_interface<4>},
    {"IDXGIDevice::GetPrivateData", get_private_data<5>}, {"IDXGIDevice::GetParent", bridge_DXGI_GetParent},
    {"IDXGIDevice::GetAdapter", bridge_Device_GetAdapter}, {"IDXGIDevice::CreateSurface", nullptr},
    {"IDXGIDevice::QueryResourceResidency", nullptr}, {"IDXGIDevice::SetGPUThreadPriority", bridge_Device_SetGPUThreadPriority},
    {"IDXGIDevice::GetGPUThreadPriority", bridge_Device_GetGPUThreadPriority},
    {"IDXGIDevice1::QueryInterface", com_query}, {"IDXGIDevice1::AddRef", com_addref}, {"IDXGIDevice1::Release", com_release},
    {"IDXGIDevice1::SetPrivateData", bridge_DXGI_SetPrivateData}, {"IDXGIDevice1::SetPrivateDataInterface", set_private_interface<4>},
    {"IDXGIDevice1::GetPrivateData", get_private_data<5>}, {"IDXGIDevice1::GetParent", bridge_DXGI_GetParent},
    {"IDXGIDevice1::GetAdapter", bridge_Device_GetAdapter}, {"IDXGIDevice1::CreateSurface", nullptr},
    {"IDXGIDevice1::QueryResourceResidency", nullptr}, {"IDXGIDevice1::SetGPUThreadPriority", bridge_Device_SetGPUThreadPriority},
    {"IDXGIDevice1::GetGPUThreadPriority", bridge_Device_GetGPUThreadPriority},
    {"IDXGIDevice1::SetMaximumFrameLatency", bridge_Device_SetMaximumFrameLatency},
    {"IDXGIDevice1::GetMaximumFrameLatency", bridge_Device_GetMaximumFrameLatency},
    {"IDXGISurface::QueryInterface", com_query}, {"IDXGISurface::AddRef", com_addref}, {"IDXGISurface::Release", com_release},
    {"IDXGISurface::SetPrivateData", bridge_DXGI_SetPrivateData}, {"IDXGISurface::SetPrivateDataInterface", set_private_interface<4>},
    {"IDXGISurface::GetPrivateData", get_private_data<5>}, {"IDXGISurface::GetParent", bridge_DXGI_GetParent},
    {"IDXGISurface::GetDevice", bridge_DXGI_GetDevice}, {"IDXGISurface::GetDesc", bridge_Surface_GetDesc},
    {"IDXGISurface::Map", nullptr}, {"IDXGISurface::Unmap", nullptr},
    {"IDXGIResource::QueryInterface", com_query}, {"IDXGIResource::AddRef", com_addref}, {"IDXGIResource::Release", com_release},
    {"IDXGIResource::SetPrivateData", bridge_DXGI_SetPrivateData}, {"IDXGIResource::SetPrivateDataInterface", set_private_interface<4>},
    {"IDXGIResource::GetPrivateData", get_private_data<5>}, {"IDXGIResource::GetParent", bridge_DXGI_GetParent},
    {"IDXGIResource::GetDevice", bridge_DXGI_GetDevice}, {"IDXGIResource::GetSharedHandle", bridge_Resource_GetSharedHandle},
    {"IDXGIResource::GetUsage", method<9, HRESULT, Place>}, {"IDXGIResource::SetEvictionPriority", method<10, HRESULT, uint32_t>},
    {"IDXGIResource::GetEvictionPriority", method<11, HRESULT, Place>},
    {"IDXGIKeyedMutex::QueryInterface", com_query}, {"IDXGIKeyedMutex::AddRef", com_addref}, {"IDXGIKeyedMutex::Release", com_release},
    {"IDXGIKeyedMutex::SetPrivateData", bridge_DXGI_SetPrivateData}, {"IDXGIKeyedMutex::SetPrivateDataInterface", set_private_interface<4>},
    {"IDXGIKeyedMutex::GetPrivateData", get_private_data<5>}, {"IDXGIKeyedMutex::GetParent", bridge_DXGI_GetParent},
    {"IDXGIKeyedMutex::GetDevice", bridge_DXGI_GetDevice}, {"IDXGIKeyedMutex::AcquireSync", bridge_KeyedMutex_AcquireSync},
    {"IDXGIKeyedMutex::ReleaseSync", bridge_KeyedMutex_ReleaseSync},
    {nullptr, nullptr}
};
