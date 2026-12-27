// ID3D11Device methods and the bookkeeping Map needs for the resources a game creates.
#include "bridge_d3d11.h"

#include <map>
#include <tuple>
#include <vector>

namespace {

enum ResourceKind : uint32_t { BUFFER = 1, TEXTURE1D = 2, TEXTURE2D = 3, TEXTURE3D = 4 };

struct ResourceInfo {
    uint32_t kind;
    uint32_t width, height, depth, mips, array;
};

struct MapEntry {
    uint32_t block, size;
    void *host_data;
    uint32_t row_pitch, depth_pitch;
    uint32_t map_type;
};

std::map<void *, ResourceInfo> resources;
std::map<std::tuple<void *, void *, uint32_t>, MapEntry> maps; // by context, resource and part: each deferred context has its own

void remember_resource(void *object, uint32_t kind, uint32_t width, uint32_t height, uint32_t depth, uint32_t mips, uint32_t array)
{
    if (object) resources[object] = {kind, width, height, depth, mips ? mips : 1u, array ? array : 1u};
}

uint64_t mapped_size(void *object, uint32_t subresource, uint32_t row_pitch, uint32_t depth_pitch)
{
    // DXVK's depth pitch is the size of one depth slice (one row for buffers and 1D
    // textures, the whole image for 2D textures and array slices). Height in pixels
    // is not the number of rows for block-compressed formats.
    uint64_t size = depth_pitch ? depth_pitch : (row_pitch ? row_pitch : 1);
    auto found = resources.find(object);
    if (found != resources.end() && found->second.kind == TEXTURE3D) {
        const ResourceInfo &r = found->second;
        uint32_t mip_count = r.mips ? r.mips : 1;
        uint32_t mip = subresource % mip_count;
        uint32_t depth = r.depth > mip ? r.depth >> mip : 1;
        size *= depth ? depth : 1;
    }
    return size;
}

struct HostSubresource { const void *data; uint32_t pitch, slice_pitch; };

template <class Fn, class... A> auto device_call(void *object, int slot, A... args)
{
    using Ret = decltype(std::declval<Fn>()(object, args...));
    Fn fn = vtable_slot<Fn>(object, slot);
    if constexpr (std::is_void_v<Ret>) { fn(object, args...); }
    else return fn(object, args...);
}

void bridge_d3d11_CreateBuffer(Cpu *c)
{
    void *device = native_object(argument(c, 0));
    const void *desc = pointer<const void>(argument(c, 1));
    uint32_t initial = argument(c, 2), out = argument(c, 3);
    HostSubresource sub = {};
    const HostSubresource *pSub = nullptr;
    if (initial) {
        const GuestSubresourceData *g = pointer<GuestSubresourceData>(initial);
        sub.data = g->data ? pointer<const void>(g->data) : nullptr;
        sub.pitch = g->pitch;
        sub.slice_pitch = g->slice_pitch;
        pSub = &sub;
    }
    void *buffer = nullptr;
    uint32_t width = 0;
    if (desc) {
        const uint32_t *d = pointer<const uint32_t>(argument(c, 1));
        width = d[0];
    }
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, const void *, const HostSubresource *, void **);
    HRESULT hr = device_call<Fn>(device, 3, desc, pSub, &buffer);
    if (SUCCEEDED(hr) && buffer) {
        remember_resource(buffer, BUFFER, width, 1, 1, 1, 1);
        if (out) M32(out) = wrap_com(buffer, "ID3D11Buffer");
    } else if (out) M32(out) = 0;
    finish_method(c, (uint32_t)hr, 3);
}

void bridge_d3d11_CreateTexture(Cpu *c, int kind)
{
    void *device = native_object(argument(c, 0));
    uint32_t desc_addr = argument(c, 1), initial = argument(c, 2), out = argument(c, 3);
    const uint32_t *d = pointer<const uint32_t>(desc_addr);
    uint32_t width = d[0], height = 1, depth = 1, mips = 1, array = 1;
    if (kind == 1) { // Texture1D: Width, MipLevels, ArraySize, Format, ...
        mips = d[1]; array = d[2];
    } else if (kind == 2) { // Texture2D: Width, Height, MipLevels, ArraySize, Format, ...
        height = d[1]; mips = d[2]; array = d[3];
    } else { // Texture3D: Width, Height, Depth, MipLevels, Format, ...
        height = d[1]; depth = d[2]; mips = d[3];
    }
    if (!mips) {
        uint32_t m = 1, x = width > height ? width : height;
        while (x > 1) { x >>= 1; m++; }
        mips = m;
    }
    if (!array) array = 1;
    uint32_t count = mips * array;
    if (kind == 3) count = mips;
    std::vector<HostSubresource> subs;
    const HostSubresource *pSub = nullptr;
    if (initial) {
        const GuestSubresourceData *g = pointer<const GuestSubresourceData>(initial);
        subs.resize(count ? count : 1);
        for (uint32_t i = 0; i < subs.size(); i++) {
            subs[i].data = g[i].data ? pointer<const void>(g[i].data) : nullptr;
            subs[i].pitch = g[i].pitch;
            subs[i].slice_pitch = g[i].slice_pitch;
        }
        pSub = subs.data();
    }
    void *texture = nullptr;
    HRESULT hr = E_FAIL;
    const char *type = kind == 1 ? "ID3D11Texture1D" : kind == 2 ? "ID3D11Texture2D" : "ID3D11Texture3D";
    if (kind == 1) {
        using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, const void *, const HostSubresource *, void **);
        hr = device_call<Fn>(device, 4, d, pSub, &texture);
    } else if (kind == 2) {
        using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, const void *, const HostSubresource *, void **);
        hr = device_call<Fn>(device, 5, d, pSub, &texture);
    } else {
        using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, const void *, const HostSubresource *, void **);
        hr = device_call<Fn>(device, 6, d, pSub, &texture);
    }
    if (SUCCEEDED(hr) && texture) {
        remember_resource(texture, kind == 1 ? TEXTURE1D : kind == 2 ? TEXTURE2D : TEXTURE3D, width, height, depth, mips, array);
        if (out) M32(out) = wrap_com(texture, type);
    } else if (out) M32(out) = 0;
    finish_method(c, (uint32_t)hr, 3);
}

void bridge_d3d11_CreateTexture1D(Cpu *c) { bridge_d3d11_CreateTexture(c, 1); }
void bridge_d3d11_CreateTexture2D(Cpu *c) { bridge_d3d11_CreateTexture(c, 2); }
void bridge_d3d11_CreateTexture3D(Cpu *c) { bridge_d3d11_CreateTexture(c, 3); }

void bridge_d3d11_CreateView(Cpu *c, int slot, const char *type)
{
    void *device = native_object(argument(c, 0));
    uint32_t resource_addr = argument(c, 1), desc_addr = argument(c, 2), out = argument(c, 3);
    void *resource = resource_addr ? native_object(resource_addr) : nullptr;
    const void *desc = desc_addr ? pointer<const void>(desc_addr) : nullptr;
    void *view = nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, void *, const void *, void **);
    HRESULT hr = device_call<Fn>(device, slot, resource, desc, &view);
    if (SUCCEEDED(hr) && view) {
        if (out) M32(out) = wrap_com(view, type);
    } else if (out) M32(out) = 0;
    finish_method(c, (uint32_t)hr, 3);
}

void bridge_d3d11_CreateShaderResourceView(Cpu *c) { bridge_d3d11_CreateView(c, 7, "ID3D11ShaderResourceView"); }
void bridge_d3d11_CreateUnorderedAccessView(Cpu *c) { bridge_d3d11_CreateView(c, 8, "ID3D11UnorderedAccessView"); }
void bridge_d3d11_CreateRenderTargetView(Cpu *c) { bridge_d3d11_CreateView(c, 9, "ID3D11RenderTargetView"); }
void bridge_d3d11_CreateDepthStencilView(Cpu *c) { bridge_d3d11_CreateView(c, 10, "ID3D11DepthStencilView"); }

void bridge_d3d11_CreateInputLayout(Cpu *c)
{
    void *device = native_object(argument(c, 0));
    uint32_t elements_addr = argument(c, 1);
    uint32_t count = argument(c, 2);
    const void *bytecode = pointer<const void>(argument(c, 3));
    uint32_t bytecode_length = argument(c, 4), out = argument(c, 5);
    std::vector<HostInputElementDesc> host;
    if (elements_addr && count) {
        const GuestInputElementDesc *g = pointer<const GuestInputElementDesc>(elements_addr);
        host.resize(count);
        for (uint32_t i = 0; i < count; i++) {
            host[i].semantic_name = g[i].semantic_name ? pointer<const char>(g[i].semantic_name) : nullptr;
            host[i].semantic_index = g[i].semantic_index;
            host[i].format = g[i].format;
            host[i].input_slot = g[i].input_slot;
            host[i].aligned_byte_offset = g[i].aligned_byte_offset;
            host[i].input_slot_class = g[i].input_slot_class;
            host[i].instance_data_step_rate = g[i].instance_data_step_rate;
        }
    }
    void *layout = nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, const HostInputElementDesc *, uint32_t, const void *, uint64_t, void **);
    HRESULT hr = device_call<Fn>(device, 11, host.empty() ? nullptr : host.data(), count, bytecode, uint64_t{bytecode_length}, &layout);
    if (SUCCEEDED(hr) && layout) {
        if (out) M32(out) = wrap_com(layout, "ID3D11InputLayout");
    } else if (out) M32(out) = 0;
    finish_method(c, (uint32_t)hr, 5);
}

void bridge_d3d11_CreateShader(Cpu *c, int slot, const char *type)
{
    void *device = native_object(argument(c, 0));
    const void *bytecode = pointer<const void>(argument(c, 1));
    uint32_t length = argument(c, 2);
    void *linkage = argument(c, 3) ? native_object(argument(c, 3)) : nullptr;
    uint32_t out = argument(c, 4);
    void *shader = nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, const void *, uint64_t, void *, void **);
    HRESULT hr = device_call<Fn>(device, slot, bytecode, uint64_t{length}, linkage, &shader);
    if (SUCCEEDED(hr) && shader) {
        if (out) M32(out) = wrap_com(shader, type);
    } else if (out) M32(out) = 0;
    finish_method(c, (uint32_t)hr, 4);
}

void bridge_d3d11_CreateVertexShader(Cpu *c) { bridge_d3d11_CreateShader(c, 12, "ID3D11VertexShader"); }
void bridge_d3d11_CreateGeometryShader(Cpu *c) { bridge_d3d11_CreateShader(c, 13, "ID3D11GeometryShader"); }
void bridge_d3d11_CreatePixelShader(Cpu *c) { bridge_d3d11_CreateShader(c, 15, "ID3D11PixelShader"); }
void bridge_d3d11_CreateHullShader(Cpu *c) { bridge_d3d11_CreateShader(c, 16, "ID3D11HullShader"); }
void bridge_d3d11_CreateDomainShader(Cpu *c) { bridge_d3d11_CreateShader(c, 17, "ID3D11DomainShader"); }
void bridge_d3d11_CreateComputeShader(Cpu *c) { bridge_d3d11_CreateShader(c, 18, "ID3D11ComputeShader"); }

// A geometry shader whose vertices also go to buffers. Macs have neither, so DXVK says no and the program hears it.
void bridge_d3d11_CreateGeometryShaderWithStreamOutput(Cpu *c)
{
    struct HostEntry { uint32_t stream; const char *name; uint32_t index; uint8_t first, count, slot; };
    static_assert(sizeof(HostEntry) == 32 || sizeof(HostEntry) == 24);
    void *device = native_object(argument(c, 0));
    std::vector<HostEntry> entries(argument(c, 3) ? argument(c, 4) : 0);
    for (uint32_t i = 0, at = argument(c, 3); i < entries.size(); ++i, at += 16)
        entries[i] = {M32(at), M32(at + 4) ? pointer<const char>(M32(at + 4)) : nullptr, M32(at + 8), M8(at + 12), M8(at + 13), M8(at + 14)};
    const void *strides = argument(c, 5) ? pointer(argument(c, 5)) : nullptr;
    void *shader = nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, const void *, uint64_t, const HostEntry *, uint32_t, const void *, uint32_t, uint32_t, void *, void **);
    HRESULT hr = device_call<Fn>(device, 14, static_cast<const void *>(pointer(argument(c, 1))), uint64_t{argument(c, 2)}, entries.data(),
        static_cast<uint32_t>(entries.size()), strides, argument(c, 6), argument(c, 7), native_object(argument(c, 8)), argument(c, 9) ? &shader : nullptr);
    if (argument(c, 9)) M32(argument(c, 9)) = wrap_com(shader, "ID3D11GeometryShader");
    finish_method(c, (uint32_t)hr, 9);
}

void bridge_d3d11_CreateState(Cpu *c, int slot, const char *type)
{
    void *device = native_object(argument(c, 0));
    const void *desc = pointer<const void>(argument(c, 1));
    uint32_t out = argument(c, 2);
    void *state = nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, const void *, void **);
    HRESULT hr = device_call<Fn>(device, slot, desc, &state);
    if (SUCCEEDED(hr) && state) {
        if (out) M32(out) = wrap_com(state, type);
    } else if (out) M32(out) = 0;
    finish_method(c, (uint32_t)hr, 2);
}

void bridge_d3d11_CreateBlendState(Cpu *c) { bridge_d3d11_CreateState(c, 20, "ID3D11BlendState"); }
void bridge_d3d11_CreateDepthStencilState(Cpu *c) { bridge_d3d11_CreateState(c, 21, "ID3D11DepthStencilState"); }
void bridge_d3d11_CreateRasterizerState(Cpu *c) { bridge_d3d11_CreateState(c, 22, "ID3D11RasterizerState"); }
void bridge_d3d11_CreateSamplerState(Cpu *c) { bridge_d3d11_CreateState(c, 23, "ID3D11SamplerState"); }

void bridge_d3d11_MakeQuery(Cpu *c, int slot, const char *type)
{
    void *device = native_object(argument(c, 0));
    const void *desc = pointer<const void>(argument(c, 1));
    uint32_t out = argument(c, 2);
    void *query = nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, const void *, void **);
    HRESULT hr = device_call<Fn>(device, slot, desc, &query);
    if (SUCCEEDED(hr) && query) {
        if (out) M32(out) = wrap_com(query, type);
    } else if (out) M32(out) = 0;
    finish_method(c, (uint32_t)hr, 2);
}
void bridge_d3d11_CreateQueryImpl(Cpu *c) { bridge_d3d11_MakeQuery(c, 24, "ID3D11Query"); }
void bridge_d3d11_CreatePredicateImpl(Cpu *c) { bridge_d3d11_MakeQuery(c, 25, "ID3D11Predicate"); }

void bridge_d3d11_CheckFormatSupport(Cpu *c)
{
    void *device = native_object(argument(c, 0));
    uint32_t format = argument(c, 1), out = argument(c, 2);
    UINT support = 0;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, uint32_t, UINT *);
    HRESULT hr = device_call<Fn>(device, 29, format, &support);
    if (out) M32(out) = support;
    finish_method(c, (uint32_t)hr, 2);
}

void bridge_d3d11_CheckMultisampleQualityLevels(Cpu *c)
{
    void *device = native_object(argument(c, 0));
    uint32_t format = argument(c, 1), samples = argument(c, 2), out = argument(c, 3);
    UINT levels = 0;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, uint32_t, uint32_t, UINT *);
    HRESULT hr = device_call<Fn>(device, 30, format, samples, &levels);
    if (out) M32(out) = levels;
    finish_method(c, (uint32_t)hr, 3);
}

void bridge_d3d11_CheckFeatureSupport(Cpu *c)
{
    void *device = native_object(argument(c, 0));
    uint32_t feature = argument(c, 1), data = argument(c, 2), size = argument(c, 3);
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, uint32_t, void *, uint32_t);
    HRESULT hr = device_call<Fn>(device, 33, feature, data ? pointer<void>(data) : nullptr, size);
    finish_method(c, (uint32_t)hr, 3);
}

void bridge_d3d11_GetFeatureLevel(Cpu *c)
{
    void *device = native_object(argument(c, 0));
    using Fn = uint32_t (STDMETHODCALLTYPE *)(void *);
    uint32_t level = device_call<Fn>(device, 37);
    finish_method(c, level, 0);
}

void bridge_d3d11_GetDeviceRemovedReason(Cpu *c)
{
    void *device = native_object(argument(c, 0));
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *);
    HRESULT hr = device_call<Fn>(device, 39);
    finish_method(c, (uint32_t)hr, 0);
}

void bridge_d3d11_GetImmediateContext(Cpu *c)
{
    void *device = native_object(argument(c, 0));
    uint32_t out = argument(c, 1);
    void *context = nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void **);
    device_call<Fn>(device, 40, &context);
    if (out) M32(out) = wrap_com(context, "ID3D11DeviceContext");
    finish_method(c, 0, 1);
}

void bridge_d3d11_GetPrivateData(Cpu *c)
{
    void *object = native_object(argument(c, 0));
    const GUID *guid = pointer<const GUID>(argument(c, 1));
    uint32_t size_addr = argument(c, 2), data_addr = argument(c, 3);
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, const GUID &, UINT *, void *);
    HRESULT hr = device_call<Fn>(object, 34, *guid, size_addr ? pointer<UINT>(size_addr) : nullptr,
        data_addr ? pointer<void>(data_addr) : nullptr);
    finish_method(c, (uint32_t)hr, 3);
}

void bridge_d3d11_SetPrivateData(Cpu *c)
{
    void *object = native_object(argument(c, 0));
    const GUID *guid = pointer<const GUID>(argument(c, 1));
    uint32_t size = argument(c, 2), data = argument(c, 3);
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, const GUID &, UINT, const void *);
    HRESULT hr = device_call<Fn>(object, 35, *guid, size, data ? pointer<const void>(data) : nullptr);
    finish_method(c, (uint32_t)hr, 3);
}

void bridge_d3d11_SetPrivateDataInterface(Cpu *c)
{
    void *object = native_object(argument(c, 0));
    const GUID *guid = pointer<const GUID>(argument(c, 1));
    void *unknown = argument(c, 2) ? native_object(argument(c, 2)) : nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, const GUID &, void *);
    HRESULT hr = device_call<Fn>(object, 36, *guid, unknown);
    finish_method(c, (uint32_t)hr, 2);
}

} // anonymous namespace

// Map and Unmap helpers, called from the context bridge.
HRESULT d3d11_map_resource(void *context, uint32_t resource_addr, uint32_t subresource, uint32_t map_type, uint32_t map_flags, uint32_t out_addr)
{
    void *resource = native_object(resource_addr);
    struct HostMapped { void *data; uint32_t row_pitch, depth_pitch; };
    HostMapped mapped = {};
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, void *, uint32_t, uint32_t, uint32_t, HostMapped *);
    Fn fn = vtable_slot<Fn>(context, 14);
    HRESULT hr = fn(context, resource, subresource, map_type, map_flags, &mapped);
    if (FAILED(hr) || !mapped.data) { // D3D11_MAP_FLAG_DO_NOT_WAIT, or no place to put the answer
        if (out_addr) *pointer<GuestMappedSubresource>(out_addr) = {};
        return hr;
    }
    uint64_t size64 = mapped_size(resource, subresource, mapped.row_pitch, mapped.depth_pitch);
    if (size64 > 0x7fffffff) size64 = 0x7fffffff;
    uint32_t size = (uint32_t)(size64 ? size64 : 1);
    uint32_t block = guest_alloc(size);
    if (!block) {
        using UnmapFn = void (STDMETHODCALLTYPE *)(void *, void *, uint32_t);
        vtable_slot<UnmapFn>(context, 15)(context, resource, subresource);
        return E_OUTOFMEMORY;
    }
    // D3D11 keeps existing contents for READ, WRITE, READ_WRITE and NO_OVERWRITE;
    // only WRITE_DISCARD (4) may start from undefined data.
    if (map_type != 4) memcpy(&M8(block), mapped.data, size);
    if (out_addr) {
        GuestMappedSubresource *g = pointer<GuestMappedSubresource>(out_addr);
        g->data = block;
        g->row_pitch = mapped.row_pitch;
        g->depth_pitch = mapped.depth_pitch;
    }
    maps[{context, resource, subresource}] = {block, size, mapped.data, mapped.row_pitch, mapped.depth_pitch, map_type};
    return S_OK;
}

void d3d11_unmap_resource(void *context, uint32_t resource_addr, uint32_t subresource)
{
    void *resource = native_object(resource_addr);
    auto it = maps.find({context, resource, subresource});
    if (it != maps.end()) {
        const MapEntry &entry = it->second;
        if (entry.map_type != 1) // all but D3D11_MAP_READ may have been written
            memcpy(entry.host_data, &M8(entry.block), entry.size);
        guest_free(entry.block);
        maps.erase(it);
    }
    using Fn = void (STDMETHODCALLTYPE *)(void *, void *, uint32_t);
    Fn fn = vtable_slot<Fn>(context, 15);
    fn(context, resource, subresource);
}

BRIDGE_TABLE(guest_bridge_d3d11_device) {
    {"ID3D11Device::QueryInterface", com_query}, {"ID3D11Device::AddRef", com_addref}, {"ID3D11Device::Release", com_release},
    {"ID3D11Device::CreateBuffer", bridge_d3d11_CreateBuffer},
    {"ID3D11Device::CreateTexture1D", bridge_d3d11_CreateTexture1D},
    {"ID3D11Device::CreateTexture2D", bridge_d3d11_CreateTexture2D},
    {"ID3D11Device::CreateTexture3D", bridge_d3d11_CreateTexture3D},
    {"ID3D11Device::CreateShaderResourceView", bridge_d3d11_CreateShaderResourceView},
    {"ID3D11Device::CreateUnorderedAccessView", bridge_d3d11_CreateUnorderedAccessView},
    {"ID3D11Device::CreateRenderTargetView", bridge_d3d11_CreateRenderTargetView},
    {"ID3D11Device::CreateDepthStencilView", bridge_d3d11_CreateDepthStencilView},
    {"ID3D11Device::CreateInputLayout", bridge_d3d11_CreateInputLayout},
    {"ID3D11Device::CreateVertexShader", bridge_d3d11_CreateVertexShader},
    {"ID3D11Device::CreateGeometryShader", bridge_d3d11_CreateGeometryShader},
    {"ID3D11Device::CreateGeometryShaderWithStreamOutput", bridge_d3d11_CreateGeometryShaderWithStreamOutput},
    {"ID3D11Device::CreatePixelShader", bridge_d3d11_CreatePixelShader},
    {"ID3D11Device::CreateHullShader", bridge_d3d11_CreateHullShader},
    {"ID3D11Device::CreateDomainShader", bridge_d3d11_CreateDomainShader},
    {"ID3D11Device::CreateComputeShader", bridge_d3d11_CreateComputeShader},
    {"ID3D11Device::CreateClassLinkage", method<19, HRESULT, Out<Name_ID3D11ClassLinkage>>},
    {"ID3D11Device::CreateBlendState", bridge_d3d11_CreateBlendState},
    {"ID3D11Device::CreateDepthStencilState", bridge_d3d11_CreateDepthStencilState},
    {"ID3D11Device::CreateRasterizerState", bridge_d3d11_CreateRasterizerState},
    {"ID3D11Device::CreateSamplerState", bridge_d3d11_CreateSamplerState},
    {"ID3D11Device::CreateQuery", bridge_d3d11_CreateQueryImpl},
    {"ID3D11Device::CreatePredicate", bridge_d3d11_CreatePredicateImpl},
    {"ID3D11Device::CreateCounter", method<26, HRESULT, Place, Out<Name_ID3D11Counter>>},
    {"ID3D11Device::CreateDeferredContext", method<27, HRESULT, uint32_t, Out<Name_ID3D11DeviceContext>>},
    {"ID3D11Device::OpenSharedResource", refuse<0x80070057u, 3>} /* no other program shares any */,
    {"ID3D11Device::CheckFormatSupport", bridge_d3d11_CheckFormatSupport},
    {"ID3D11Device::CheckMultisampleQualityLevels", bridge_d3d11_CheckMultisampleQualityLevels},
    {"ID3D11Device::CheckCounterInfo", method<31, void, Place>},
    {"ID3D11Device::CheckCounter", method<32, HRESULT, Place, Place, Place, Place, Place, Place, Place, Place, Place>},
    {"ID3D11Device::CheckFeatureSupport", bridge_d3d11_CheckFeatureSupport},
    {"ID3D11Device::GetPrivateData", bridge_d3d11_GetPrivateData},
    {"ID3D11Device::SetPrivateData", bridge_d3d11_SetPrivateData},
    {"ID3D11Device::SetPrivateDataInterface", bridge_d3d11_SetPrivateDataInterface},
    {"ID3D11Device::GetFeatureLevel", bridge_d3d11_GetFeatureLevel},
    {"ID3D11Device::GetCreationFlags", method<38, uint32_t>},
    {"ID3D11Device::GetDeviceRemovedReason", bridge_d3d11_GetDeviceRemovedReason},
    {"ID3D11Device::GetImmediateContext", bridge_d3d11_GetImmediateContext},
    {"ID3D11Device::SetExceptionMode", method<41, HRESULT, uint32_t>},
    {"ID3D11Device::GetExceptionMode", method<42, uint32_t>},
    {nullptr, nullptr}
};
