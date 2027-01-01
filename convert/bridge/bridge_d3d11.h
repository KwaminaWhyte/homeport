// Shared pieces of the bridge from converted Direct3D 11 and DXGI calls to the kit's DXVK.
#ifndef BRIDGE_D3D11_H
#define BRIDGE_D3D11_H

#include "bridge.h"
#include "../../kit/src/d3d11/kit_d3d11_host.h"

// Host-side layouts of the Direct3D 11 and DXGI structures without pointers, or with 64-bit pointers.
// Guest copies use 32-bit pointers and are converted in the call that needs them.
struct HostAdapterDesc {
    uint16_t description[128];
    uint32_t vendor_id, device_id, sub_sys_id, revision;
    uint64_t dedicated_video_memory, dedicated_system_memory, shared_system_memory;
    uint32_t luid_low;
    int32_t luid_high;
};

struct HostSubresourceData { const void *data; uint32_t pitch, slice_pitch; };
struct HostInputElementDesc {
    const char *semantic_name;
    uint32_t semantic_index, format, input_slot, aligned_byte_offset, input_slot_class, instance_data_step_rate;
};
struct GuestInputElementDesc {
    uint32_t semantic_name, semantic_index, format, input_slot, aligned_byte_offset, input_slot_class, instance_data_step_rate;
};
struct GuestSubresourceData { uint32_t data, pitch, slice_pitch; };
struct GuestMappedSubresource { uint32_t data, row_pitch, depth_pitch; };
struct GuestSwapChainDesc {
    uint32_t width, height, refresh_num, refresh_den, format, scanline, scaling;
    uint32_t sample_count, sample_quality, buffer_usage, buffer_count;
    uint32_t output_window;
    int32_t windowed;
    uint32_t swap_effect, flags;
};

static_assert(sizeof(GuestInputElementDesc) == 28, "guest D3D11_INPUT_ELEMENT_DESC");
static_assert(sizeof(GuestSubresourceData) == 12, "guest D3D11_SUBRESOURCE_DATA");
static_assert(sizeof(GuestMappedSubresource) == 12, "guest D3D11_MAPPED_SUBRESOURCE");
static_assert(sizeof(GuestSwapChainDesc) == 60, "guest DXGI_SWAP_CHAIN_DESC");
static_assert(sizeof(kit_d3d11_swap_chain_desc) == 72, "host DXGI_SWAP_CHAIN_DESC");

template <class Fn> Fn vtable_slot(void *object, int slot)
{
    return reinterpret_cast<Fn>((*reinterpret_cast<void ***>(object))[slot]);
}

inline void *native_object(uint32_t guest_address)
{
    return reinterpret_cast<void *>(com_object(guest_address));
}

inline uint32_t wrap_com(void *object, const char *type)
{
    return object ? com_number(reinterpret_cast<IUnknown *>(object), type) : 0;
}

inline void finish_method(Cpu *c, uint64_t result, size_t explicit_arguments)
{
    finish(c, result, 1 + explicit_arguments);
}

// A method whose arguments need no more than their size changed: method<slot, result, kind of each argument...>.
// Object is an object of the program's, Place its memory (for structures that are the same on both sides), Size a SIZE_T,
// and Out<Name> a place for a new object. Any of them may be empty.
struct Object {};
struct Place {};
struct Size {};
template <class Name> struct Out {};
#define D3D_NAME(T) struct Name_##T { static constexpr const char *text = #T; }
D3D_NAME(ID3D11Device);
D3D_NAME(ID3D11DeviceContext);
D3D_NAME(ID3D11Resource);
D3D_NAME(ID3D11Counter);
D3D_NAME(ID3D11ClassLinkage);
D3D_NAME(ID3D11ClassInstance);

template <class T> struct Pass { // numbers
    using Host = T;
    uint32_t raw;
    T get() { T value; static_assert(sizeof(T) == 4); std::memcpy(&value, &raw, 4); return value; }
    void done() {}
};
template <> struct Pass<Object> {
    using Host = void *;
    uint32_t raw;
    void *get() { return native_object(raw); }
    void done() {}
};
template <> struct Pass<Place> {
    using Host = void *;
    uint32_t raw;
    void *get() { return raw ? pointer(raw) : nullptr; }
    void done() {}
};
template <> struct Pass<Size> {
    using Host = uint64_t;
    uint32_t raw;
    uint64_t get() { return raw; }
    void done() {}
};
template <class Name> struct Pass<Out<Name>> {
    using Host = void **;
    uint32_t raw;
    void *object = nullptr;
    void **get() { return raw ? &object : nullptr; }
    void done() { if (raw) M32(raw) = wrap_com(object, Name::text); }
};

template <int Slot, class R, class... A, size_t... I> void call_method(Cpu *c, std::index_sequence<I...>)
{
    void *object = native_object(argument(c, 0));
    std::tuple<Pass<A>...> all{Pass<A>{argument(c, 1 + I)}...};
    auto call = vtable_slot<R (STDMETHODCALLTYPE *)(void *, typename Pass<A>::Host...)>(object, Slot);
    if constexpr (std::is_void_v<R>) {
        call(object, std::get<I>(all).get()...);
        (std::get<I>(all).done(), ...);
        finish_method(c, 0, sizeof...(A));
    } else {
        R result = call(object, std::get<I>(all).get()...);
        (std::get<I>(all).done(), ...);
        finish_method(c, static_cast<uint32_t>(result), sizeof...(A));
    }
}
template <int Slot, class R, class... A> void method(Cpu *c) { call_method<Slot, R, A...>(c, std::index_sequence_for<A...>()); }
template <uint32_t Result, int Arguments> void refuse(Cpu *c) { finish_method(c, Result, Arguments); }
// OpenSharedResource of a device: the texture that another device of this program made, by the number it gave for it.
template <int Slot> void open_shared(Cpu *c)
{
    const uint32_t out = argument(c, 3);
    const GUID &iid = *pointer<const GUID>(argument(c, 2));
    const char *type = com_iid_type(iid);
    if (out) M32(out) = 0;
    if (!type) return finish_method(c, static_cast<uint32_t>(E_NOINTERFACE), 3);
    void *device = native_object(argument(c, 0)), *found = nullptr;
    auto open = vtable_slot<HRESULT (STDMETHODCALLTYPE *)(void *, void *, const GUID &, void **)>(device, Slot);
    const HRESULT result = open(device, reinterpret_cast<void *>(static_cast<uintptr_t>(argument(c, 1))), iid, out ? &found : nullptr);
    if (found) M32(out) = wrap_com(found, type);
    finish_method(c, static_cast<uint32_t>(result), 3);
}

inline kit_d3d11_swap_chain_desc convert_swap_chain_desc(const GuestSwapChainDesc *guest)
{
    kit_d3d11_swap_chain_desc host = {};
    host.width = guest->width, host.height = guest->height;
    host.refresh_num = guest->refresh_num, host.refresh_den = guest->refresh_den;
    host.format = guest->format, host.scanline = guest->scanline, host.scaling = guest->scaling;
    host.sample_count = guest->sample_count, host.sample_quality = guest->sample_quality;
    host.buffer_usage = guest->buffer_usage, host.buffer_count = guest->buffer_count;
    host.output_window = guest->output_window ? object_of(guest->output_window) : nullptr;
    host.windowed = guest->windowed, host.swap_effect = guest->swap_effect, host.flags = guest->flags;
    return host;
}


HRESULT d3d11_map_resource(void *context, uint32_t resource_addr, uint32_t subresource, uint32_t map_type, uint32_t map_flags, uint32_t out_addr);
void d3d11_unmap_resource(void *context, uint32_t resource_addr, uint32_t subresource);
#endif
