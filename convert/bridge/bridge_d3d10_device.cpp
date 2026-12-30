// Direct3D 10 and 10.1 for converted games: making a device, and ID3D10Device1, whose start is ID3D10Device.
#include "bridge_private_data.h"
#include "bridge_d3d11.h"
#include "../../kit/src/d3d10/kit_d3d10_host.h"

#include <vector>

struct Byte {}; // a UINT8, of which the program passes 32 bits
template <> struct Pass<Byte> {
    using Host = uint8_t;
    uint32_t raw;
    uint8_t get() { return static_cast<uint8_t>(raw); }
    void done() {}
};

namespace {

D3D_NAME(ID3D10Buffer);
D3D_NAME(ID3D10Texture1D);
D3D_NAME(ID3D10Texture2D);
D3D_NAME(ID3D10Texture3D);
D3D_NAME(ID3D10DepthStencilView);
D3D_NAME(ID3D10RenderTargetView);
D3D_NAME(ID3D10ShaderResourceView1);
D3D_NAME(ID3D10InputLayout);
D3D_NAME(ID3D10VertexShader);
D3D_NAME(ID3D10GeometryShader);
D3D_NAME(ID3D10PixelShader);
D3D_NAME(ID3D10BlendState1);
D3D_NAME(ID3D10DepthStencilState);
D3D_NAME(ID3D10RasterizerState);
D3D_NAME(ID3D10SamplerState);
D3D_NAME(ID3D10Query);
D3D_NAME(ID3D10Predicate);
D3D_NAME(ID3D10Counter);

enum : uint32_t { BUFFERS = 14, SAMPLERS = 16, VERTEX_BUFFERS = 16, VIEWS = 128, TARGETS = 8, STREAMS = 4 }; // slots there are

// -- Making a device ----------------------------------------------------------

void create_device(Cpu *c, bool version_1, bool with_swap_chain)
{
    const uint32_t level = version_1 ? argument(c, 4) : 0xa000; // D3D10_FEATURE_LEVEL_10_0
    size_t at = version_1 ? 6 : 5; // after the SDK's version
    const uint32_t desc_at = with_swap_chain ? argument(c, at++) : 0, chain_at = with_swap_chain ? argument(c, at++) : 0;
    const uint32_t device_at = argument(c, at++);
    if (chain_at) M32(chain_at) = 0;
    if (device_at) M32(device_at) = 0;
    kit_d3d11_swap_chain_desc desc = {};
    if (desc_at) desc = convert_swap_chain_desc(pointer<const GuestSwapChainDesc>(desc_at));
    void *chain = nullptr, *device = nullptr;
    int32_t result = kit_d3d10_create_device(native_object(argument(c, 0)), argument(c, 1), argument(c, 2) ? object_of(argument(c, 2)) : nullptr,
        argument(c, 3), level, desc_at ? &desc : nullptr, chain_at ? &chain : nullptr, device_at ? &device : nullptr);
    if (chain) M32(chain_at) = wrap_com(chain, "IDXGISwapChain");
    if (device) M32(device_at) = wrap_com(device, "ID3D10Device1");
    finish(c, static_cast<uint32_t>(result), at);
}
void bridge_D3D10CreateDevice(Cpu *c) { create_device(c, false, false); }
void bridge_D3D10CreateDeviceAndSwapChain(Cpu *c) { create_device(c, false, true); }
void bridge_D3D10CreateDevice1(Cpu *c) { create_device(c, true, false); }
void bridge_D3D10CreateDeviceAndSwapChain1(Cpu *c) { create_device(c, true, true); }

// -- Lists of objects ---------------------------------------------------------

std::vector<void *> objects_at(uint32_t list, uint32_t count)
{
    std::vector<void *> out(count + 1); // never empty, so there is always an address to give
    for (uint32_t i = 0; list && i < count; ++i) out[i] = native_object(M32(list + 4 * i));
    return out;
}
std::vector<uint32_t> numbers_at(uint32_t list, uint32_t count)
{
    std::vector<uint32_t> out(count + 1);
    for (uint32_t i = 0; list && i < count; ++i) out[i] = M32(list + 4 * i);
    return out;
}
void wrap_objects(uint32_t list, uint32_t count, const std::vector<void *> &objects, const char *type)
{
    for (uint32_t i = 0; list && i < count; ++i) M32(list + 4 * i) = wrap_com(objects[i], type);
}
bool fits(uint32_t start, uint32_t count, uint32_t slots) { return start < slots && count <= slots - start; }

// (start, count, list): more than there are slots does nothing, as in Direct3D.
template <int Slot, uint32_t Slots> void set_objects(Cpu *c)
{
    void *device = native_object(argument(c, 0));
    uint32_t start = argument(c, 1), count = argument(c, 2);
    if (fits(start, count, Slots)) {
        auto objects = objects_at(argument(c, 3), count);
        vtable_slot<void (STDMETHODCALLTYPE *)(void *, uint32_t, uint32_t, void *const *)>(device, Slot)(device, start, count, objects.data());
    }
    finish_method(c, 0, 3);
}
template <int Slot, uint32_t Slots, class Name> void get_objects(Cpu *c)
{
    void *device = native_object(argument(c, 0));
    uint32_t start = argument(c, 1), count = argument(c, 2), list = argument(c, 3);
    if (list && fits(start, count, Slots)) {
        auto objects = objects_at(0, count);
        vtable_slot<void (STDMETHODCALLTYPE *)(void *, uint32_t, uint32_t, void **)>(device, Slot)(device, start, count, objects.data());
        wrap_objects(list, count, objects, Name::text);
    }
    finish_method(c, 0, 3);
}

void IASetVertexBuffers(Cpu *c)
{
    void *device = native_object(argument(c, 0));
    uint32_t start = argument(c, 1), count = argument(c, 2);
    if (fits(start, count, VERTEX_BUFFERS)) {
        auto buffers = objects_at(argument(c, 3), count);
        auto strides = numbers_at(argument(c, 4), count), offsets = numbers_at(argument(c, 5), count);
        using Set = void (STDMETHODCALLTYPE *)(void *, uint32_t, uint32_t, void *const *, const uint32_t *, const uint32_t *);
        vtable_slot<Set>(device, 12)(device, start, count, buffers.data(), strides.data(), offsets.data());
    }
    finish_method(c, 0, 5);
}
void IAGetVertexBuffers(Cpu *c)
{
    void *device = native_object(argument(c, 0));
    uint32_t start = argument(c, 1), count = argument(c, 2), list = argument(c, 3);
    if (fits(start, count, VERTEX_BUFFERS)) {
        auto buffers = objects_at(0, count);
        using Get = void (STDMETHODCALLTYPE *)(void *, uint32_t, uint32_t, void **, uint32_t *, uint32_t *);
        vtable_slot<Get>(device, 46)(device, start, count, list ? buffers.data() : nullptr, argument(c, 4) ? pointer<uint32_t>(argument(c, 4)) : nullptr,
            argument(c, 5) ? pointer<uint32_t>(argument(c, 5)) : nullptr);
        wrap_objects(list, count, buffers, "ID3D10Buffer");
    }
    finish_method(c, 0, 5);
}

void OMSetRenderTargets(Cpu *c)
{
    void *device = native_object(argument(c, 0));
    uint32_t count = argument(c, 1);
    if (count <= TARGETS) {
        auto views = objects_at(argument(c, 2), count);
        vtable_slot<void (STDMETHODCALLTYPE *)(void *, uint32_t, void *const *, void *)>(device, 24)(device, count, views.data(), native_object(argument(c, 3)));
    }
    finish_method(c, 0, 3);
}
void OMGetRenderTargets(Cpu *c)
{
    void *device = native_object(argument(c, 0)), *depth = nullptr;
    uint32_t count = argument(c, 1), list = argument(c, 2), depth_at = argument(c, 3);
    if (count <= TARGETS) {
        auto views = objects_at(0, count);
        using Get = void (STDMETHODCALLTYPE *)(void *, uint32_t, void **, void **);
        vtable_slot<Get>(device, 56)(device, count, list ? views.data() : nullptr, depth_at ? &depth : nullptr);
        wrap_objects(list, count, views, "ID3D10RenderTargetView");
        if (depth_at) M32(depth_at) = wrap_com(depth, "ID3D10DepthStencilView");
    }
    finish_method(c, 0, 3);
}

void SOSetTargets(Cpu *c)
{
    void *device = native_object(argument(c, 0));
    uint32_t count = argument(c, 1);
    if (count <= STREAMS) {
        auto buffers = objects_at(argument(c, 2), count);
        auto offsets = numbers_at(argument(c, 3), count);
        vtable_slot<void (STDMETHODCALLTYPE *)(void *, uint32_t, void *const *, const uint32_t *)>(device, 27)(device, count, buffers.data(), offsets.data());
    }
    finish_method(c, 0, 3);
}
void SOGetTargets(Cpu *c)
{
    void *device = native_object(argument(c, 0));
    uint32_t count = argument(c, 1), list = argument(c, 2), offsets_at = argument(c, 3);
    if (count <= STREAMS) {
        auto buffers = objects_at(0, count);
        auto offsets = numbers_at(0, count);
        vtable_slot<void (STDMETHODCALLTYPE *)(void *, uint32_t, void **, uint32_t *)>(device, 59)(device, count, buffers.data(), offsets.data());
        for (uint32_t i = 0; !list && i < count; ++i) {
            if (buffers[i]) static_cast<IUnknown *>(buffers[i])->Release();
        }
        wrap_objects(list, count, buffers, "ID3D10Buffer");
        for (uint32_t i = 0; offsets_at && i < count; ++i) M32(offsets_at + 4 * i) = offsets[i];
    }
    finish_method(c, 0, 3);
}

// -- Making things ------------------------------------------------------------

// A buffer has one part, and a texture one for each size of each of its pictures.
uint32_t part_count(int kind, const uint32_t *desc)
{
    if (kind == 0) return 1;
    uint32_t largest = desc[0], mips = desc[kind];
    for (int i = 1; i < kind; ++i) largest = desc[i] > largest ? desc[i] : largest;
    if (!mips) while (largest >> mips) ++mips;
    uint32_t pictures = kind == 3 ? 1 : desc[kind + 1];
    return mips <= 32 && pictures <= 2048 ? mips * pictures : 0; // more than there can be: Direct3D says no
}

// Kind: 0 for a buffer, or how many dimensions the texture has.
template <int Slot, int Kind, class Name> void create_resource(Cpu *c)
{
    void *device = native_object(argument(c, 0)), *resource = nullptr;
    uint32_t desc_at = argument(c, 1), initial = argument(c, 2), out = argument(c, 3);
    if (out) M32(out) = 0;
    HRESULT result = E_INVALIDARG;
    if (desc_at) {
        const uint32_t *desc = pointer<const uint32_t>(desc_at);
        std::vector<HostSubresourceData> parts(initial ? part_count(Kind, desc) : 0);
        for (uint32_t i = 0; i < parts.size(); ++i) {
            const GuestSubresourceData &from = pointer<const GuestSubresourceData>(initial)[i];
            parts[i] = {from.data ? pointer<const void>(from.data) : nullptr, from.pitch, from.slice_pitch};
        }
        using Create = HRESULT (STDMETHODCALLTYPE *)(void *, const void *, const HostSubresourceData *, void **);
        result = vtable_slot<Create>(device, Slot)(device, desc, parts.empty() ? nullptr : parts.data(), out ? &resource : nullptr);
        if (out) M32(out) = wrap_com(resource, Name::text);
    }
    finish_method(c, static_cast<uint32_t>(result), 3);
}

// DXVK looks into the resource or the description without asking whether there is one.
template <int Slot, class Name> void create_view(Cpu *c)
{
    if (argument(c, 1)) method<Slot, HRESULT, Object, Place, Out<Name>>(c);
    else {
        if (argument(c, 3)) M32(argument(c, 3)) = 0;
        finish_method(c, static_cast<uint32_t>(E_INVALIDARG), 3);
    }
}
template <int Slot, class Name> void create_described(Cpu *c)
{
    if (argument(c, 1)) method<Slot, HRESULT, Place, Out<Name>>(c);
    else {
        if (argument(c, 2)) M32(argument(c, 2)) = 0;
        finish_method(c, static_cast<uint32_t>(E_INVALIDARG), 2);
    }
}

void CreateInputLayout(Cpu *c)
{
    void *device = native_object(argument(c, 0)), *layout = nullptr;
    uint32_t count = argument(c, 1) ? argument(c, 2) : 0, out = argument(c, 5);
    if (count > 32) count = 33; // Direct3D takes 32 and says no to more
    std::vector<HostInputElementDesc> elements(count);
    for (uint32_t i = 0; i < count; ++i) {
        const GuestInputElementDesc &from = pointer<const GuestInputElementDesc>(argument(c, 1))[i];
        elements[i] = {from.semantic_name ? pointer<const char>(from.semantic_name) : nullptr, from.semantic_index, from.format, from.input_slot,
            from.aligned_byte_offset, from.input_slot_class, from.instance_data_step_rate};
    }
    using Create = HRESULT (STDMETHODCALLTYPE *)(void *, const HostInputElementDesc *, uint32_t, const void *, uint64_t, void **);
    HRESULT result = vtable_slot<Create>(device, 78)(device, elements.data(), count, argument(c, 3) ? pointer(argument(c, 3)) : nullptr,
        argument(c, 4), out ? &layout : nullptr);
    if (out) M32(out) = wrap_com(layout, "ID3D10InputLayout");
    finish_method(c, static_cast<uint32_t>(result), 5);
}

// Macs have no stream output. DXVK says so, and the program hears it.
void CreateGeometryShaderWithStreamOutput(Cpu *c)
{
    struct HostEntry { const char *name; uint32_t index; uint8_t first, count, slot; };
    void *device = native_object(argument(c, 0)), *shader = nullptr;
    uint32_t count = argument(c, 3) ? argument(c, 4) : 0, out = argument(c, 6);
    if (count > 64) count = 65; // the same: 64 is the most
    std::vector<HostEntry> entries(count);
    for (uint32_t i = 0, at = argument(c, 3); i < count; ++i, at += 12)
        entries[i] = {M32(at) ? pointer<const char>(M32(at)) : nullptr, M32(at + 4), M8(at + 8), M8(at + 9), M8(at + 10)};
    using Create = HRESULT (STDMETHODCALLTYPE *)(void *, const void *, uint64_t, const HostEntry *, uint32_t, uint32_t, void **);
    HRESULT result = vtable_slot<Create>(device, 81)(device, argument(c, 1) ? pointer(argument(c, 1)) : nullptr, argument(c, 2), entries.data(), count,
        argument(c, 5), out ? &shader : nullptr);
    if (out) M32(out) = wrap_com(shader, "ID3D10GeometryShader");
    finish_method(c, static_cast<uint32_t>(result), 6);
}

// No counters: DXVK has none, and leaves the answer as it was.
void CheckCounterInfo(Cpu *c)
{
    if (argument(c, 1)) memset(&M8(argument(c, 1)), 0, 12);
    finish_method(c, 0, 1);
}

} // anonymous namespace

// The methods must be here in their order: this is what the table is made from.
BRIDGE_TABLE(guest_bridge_d3d10_device) {
    {"D3D10CreateDevice", bridge_D3D10CreateDevice}, {"D3D10CreateDeviceAndSwapChain", bridge_D3D10CreateDeviceAndSwapChain},
    {"D3D10CreateDevice1", bridge_D3D10CreateDevice1}, {"D3D10CreateDeviceAndSwapChain1", bridge_D3D10CreateDeviceAndSwapChain1},
    {"ID3D10Device1::QueryInterface", com_query}, {"ID3D10Device1::AddRef", com_addref}, {"ID3D10Device1::Release", com_release},
    {"ID3D10Device1::VSSetConstantBuffers", set_objects<3, BUFFERS>},
    {"ID3D10Device1::PSSetShaderResources", set_objects<4, VIEWS>},
    {"ID3D10Device1::PSSetShader", method<5, void, Object>},
    {"ID3D10Device1::PSSetSamplers", set_objects<6, SAMPLERS>},
    {"ID3D10Device1::VSSetShader", method<7, void, Object>},
    {"ID3D10Device1::DrawIndexed", method<8, void, uint32_t, uint32_t, int32_t>},
    {"ID3D10Device1::Draw", method<9, void, uint32_t, uint32_t>},
    {"ID3D10Device1::PSSetConstantBuffers", set_objects<10, BUFFERS>},
    {"ID3D10Device1::IASetInputLayout", method<11, void, Object>},
    {"ID3D10Device1::IASetVertexBuffers", IASetVertexBuffers},
    {"ID3D10Device1::IASetIndexBuffer", method<13, void, Object, uint32_t, uint32_t>},
    {"ID3D10Device1::DrawIndexedInstanced", method<14, void, uint32_t, uint32_t, uint32_t, int32_t, uint32_t>},
    {"ID3D10Device1::DrawInstanced", method<15, void, uint32_t, uint32_t, uint32_t, uint32_t>},
    {"ID3D10Device1::GSSetConstantBuffers", set_objects<16, BUFFERS>},
    {"ID3D10Device1::GSSetShader", method<17, void, Object>},
    {"ID3D10Device1::IASetPrimitiveTopology", method<18, void, uint32_t>},
    {"ID3D10Device1::VSSetShaderResources", set_objects<19, VIEWS>},
    {"ID3D10Device1::VSSetSamplers", set_objects<20, SAMPLERS>},
    {"ID3D10Device1::SetPredication", method<21, void, Object, uint32_t>},
    {"ID3D10Device1::GSSetShaderResources", set_objects<22, VIEWS>},
    {"ID3D10Device1::GSSetSamplers", set_objects<23, SAMPLERS>},
    {"ID3D10Device1::OMSetRenderTargets", OMSetRenderTargets},
    {"ID3D10Device1::OMSetBlendState", method<25, void, Object, Place, uint32_t>},
    {"ID3D10Device1::OMSetDepthStencilState", method<26, void, Object, uint32_t>},
    {"ID3D10Device1::SOSetTargets", SOSetTargets},
    {"ID3D10Device1::DrawAuto", method<28, void>},
    {"ID3D10Device1::RSSetState", method<29, void, Object>},
    {"ID3D10Device1::RSSetViewports", method<30, void, uint32_t, Place>},
    {"ID3D10Device1::RSSetScissorRects", method<31, void, uint32_t, Place>},
    {"ID3D10Device1::CopySubresourceRegion", method<32, void, Object, uint32_t, uint32_t, uint32_t, uint32_t, Object, uint32_t, Place>},
    {"ID3D10Device1::CopyResource", method<33, void, Object, Object>},
    {"ID3D10Device1::UpdateSubresource", method<34, void, Object, uint32_t, Place, Place, uint32_t, uint32_t>},
    {"ID3D10Device1::ClearRenderTargetView", method<35, void, Object, Place>},
    {"ID3D10Device1::ClearDepthStencilView", method<36, void, Object, uint32_t, float, Byte>},
    {"ID3D10Device1::GenerateMips", method<37, void, Object>},
    {"ID3D10Device1::ResolveSubresource", method<38, void, Object, uint32_t, Object, uint32_t, uint32_t>},
    {"ID3D10Device1::VSGetConstantBuffers", get_objects<39, BUFFERS, Name_ID3D10Buffer>},
    {"ID3D10Device1::PSGetShaderResources", get_objects<40, VIEWS, Name_ID3D10ShaderResourceView1>},
    {"ID3D10Device1::PSGetShader", method<41, void, Out<Name_ID3D10PixelShader>>},
    {"ID3D10Device1::PSGetSamplers", get_objects<42, SAMPLERS, Name_ID3D10SamplerState>},
    {"ID3D10Device1::VSGetShader", method<43, void, Out<Name_ID3D10VertexShader>>},
    {"ID3D10Device1::PSGetConstantBuffers", get_objects<44, BUFFERS, Name_ID3D10Buffer>},
    {"ID3D10Device1::IAGetInputLayout", method<45, void, Out<Name_ID3D10InputLayout>>},
    {"ID3D10Device1::IAGetVertexBuffers", IAGetVertexBuffers},
    {"ID3D10Device1::IAGetIndexBuffer", method<47, void, Out<Name_ID3D10Buffer>, Place, Place>},
    {"ID3D10Device1::GSGetConstantBuffers", get_objects<48, BUFFERS, Name_ID3D10Buffer>},
    {"ID3D10Device1::GSGetShader", method<49, void, Out<Name_ID3D10GeometryShader>>},
    {"ID3D10Device1::IAGetPrimitiveTopology", method<50, void, Place>},
    {"ID3D10Device1::VSGetShaderResources", get_objects<51, VIEWS, Name_ID3D10ShaderResourceView1>},
    {"ID3D10Device1::VSGetSamplers", get_objects<52, SAMPLERS, Name_ID3D10SamplerState>},
    {"ID3D10Device1::GetPredication", method<53, void, Out<Name_ID3D10Predicate>, Place>},
    {"ID3D10Device1::GSGetShaderResources", get_objects<54, VIEWS, Name_ID3D10ShaderResourceView1>},
    {"ID3D10Device1::GSGetSamplers", get_objects<55, SAMPLERS, Name_ID3D10SamplerState>},
    {"ID3D10Device1::OMGetRenderTargets", OMGetRenderTargets},
    {"ID3D10Device1::OMGetBlendState", method<57, void, Out<Name_ID3D10BlendState1>, Place, Place>},
    {"ID3D10Device1::OMGetDepthStencilState", method<58, void, Out<Name_ID3D10DepthStencilState>, Place>},
    {"ID3D10Device1::SOGetTargets", SOGetTargets},
    {"ID3D10Device1::RSGetState", method<60, void, Out<Name_ID3D10RasterizerState>>},
    {"ID3D10Device1::RSGetViewports", method<61, void, Place, Place>},
    {"ID3D10Device1::RSGetScissorRects", method<62, void, Place, Place>},
    {"ID3D10Device1::GetDeviceRemovedReason", method<63, HRESULT>},
    {"ID3D10Device1::SetExceptionMode", method<64, HRESULT, uint32_t>},
    {"ID3D10Device1::GetExceptionMode", method<65, uint32_t>},
    {"ID3D10Device1::GetPrivateData", get_private_data<66>},
    {"ID3D10Device1::SetPrivateData", method<67, HRESULT, Place, uint32_t, Place>},
    {"ID3D10Device1::SetPrivateDataInterface", set_private_interface<68>},
    {"ID3D10Device1::ClearState", method<69, void>},
    {"ID3D10Device1::Flush", method<70, void>},
    {"ID3D10Device1::CreateBuffer", create_resource<71, 0, Name_ID3D10Buffer>},
    {"ID3D10Device1::CreateTexture1D", create_resource<72, 1, Name_ID3D10Texture1D>},
    {"ID3D10Device1::CreateTexture2D", create_resource<73, 2, Name_ID3D10Texture2D>},
    {"ID3D10Device1::CreateTexture3D", create_resource<74, 3, Name_ID3D10Texture3D>},
    {"ID3D10Device1::CreateShaderResourceView", create_view<75, Name_ID3D10ShaderResourceView1>},
    {"ID3D10Device1::CreateRenderTargetView", create_view<76, Name_ID3D10RenderTargetView>},
    {"ID3D10Device1::CreateDepthStencilView", create_view<77, Name_ID3D10DepthStencilView>},
    {"ID3D10Device1::CreateInputLayout", CreateInputLayout},
    {"ID3D10Device1::CreateVertexShader", method<79, HRESULT, Place, Size, Out<Name_ID3D10VertexShader>>},
    {"ID3D10Device1::CreateGeometryShader", method<80, HRESULT, Place, Size, Out<Name_ID3D10GeometryShader>>},
    {"ID3D10Device1::CreateGeometryShaderWithStreamOutput", CreateGeometryShaderWithStreamOutput},
    {"ID3D10Device1::CreatePixelShader", method<82, HRESULT, Place, Size, Out<Name_ID3D10PixelShader>>},
    {"ID3D10Device1::CreateBlendState", create_described<83, Name_ID3D10BlendState1>},
    {"ID3D10Device1::CreateDepthStencilState", create_described<84, Name_ID3D10DepthStencilState>},
    {"ID3D10Device1::CreateRasterizerState", create_described<85, Name_ID3D10RasterizerState>},
    {"ID3D10Device1::CreateSamplerState", create_described<86, Name_ID3D10SamplerState>},
    {"ID3D10Device1::CreateQuery", create_described<87, Name_ID3D10Query>},
    {"ID3D10Device1::CreatePredicate", create_described<88, Name_ID3D10Predicate>},
    {"ID3D10Device1::CreateCounter", create_described<89, Name_ID3D10Counter>},
    {"ID3D10Device1::CheckFormatSupport", method<90, HRESULT, uint32_t, Place>},
    {"ID3D10Device1::CheckMultisampleQualityLevels", method<91, HRESULT, uint32_t, uint32_t, Place>},
    {"ID3D10Device1::CheckCounterInfo", CheckCounterInfo},
    {"ID3D10Device1::CheckCounter", method<93, HRESULT, Place, Place, Place, Place, Place, Place, Place, Place, Place>},
    {"ID3D10Device1::GetCreationFlags", method<94, uint32_t>},
    {"ID3D10Device1::OpenSharedResource", refuse<0x80070057u, 3>} /* no other program shares any */,
    {"ID3D10Device1::SetTextFilterSize", method<96, void, uint32_t, uint32_t>},
    {"ID3D10Device1::GetTextFilterSize", method<97, void, Place, Place>},
    {"ID3D10Device1::CreateShaderResourceView1", create_view<98, Name_ID3D10ShaderResourceView1>},
    {"ID3D10Device1::CreateBlendState1", create_described<99, Name_ID3D10BlendState1>},
    {"ID3D10Device1::GetFeatureLevel", method<100, uint32_t>},
    {nullptr, nullptr}
};
