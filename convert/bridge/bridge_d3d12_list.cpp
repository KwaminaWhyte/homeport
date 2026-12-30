// The methods of Direct3D 12 command lists, allocators and pipeline states, and ID3DBlob for what the kit gives back in one.
#include "bridge_private_data.h"
#include "bridge_d3d12.h"

namespace bridge12 {

// -- Blobs --------------------------------------------------------------------

namespace {
struct Blob final : IUnknown {
    uint32_t place, size;
    ULONG references = 1;
    Blob(uint32_t at, uint32_t bytes) : place(at), size(bytes) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override
    {
        static const GUID own = {0x8ba5fb08, 0x5195, 0x40e2, {0xac, 0x58, 0x0d, 0x98, 0x9c, 0x3a, 0x01, 0x02}}; // ID3DBlob
        bool known = com_iid_is_iunknown(iid) || !std::memcmp(&iid, &own, sizeof own);
        *out = known ? this : nullptr;
        if (known) AddRef();
        return known ? S_OK : E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        ULONG left = --references;
        if (!left) guest_free(place), delete this;
        return left;
    }
};
void bridge_BlobQuery(Cpu *c) // com_query knows this interface as the one of the Direct3D 9 bridge, whose objects differ
{
    void *same = nullptr;
    HRESULT hr = com_object(argument(c, 0))->QueryInterface(*pointer<const GUID>(argument(c, 1)), &same);
    M32(argument(c, 2)) = same ? argument(c, 0) : 0;
    finish(c, static_cast<uint32_t>(hr), 3);
}
void bridge_GetBufferPointer(Cpu *c) { finish(c, static_cast<Blob *>(com_object(argument(c, 0)))->place, 1); }
void bridge_GetBufferSize(Cpu *c) { finish(c, static_cast<Blob *>(com_object(argument(c, 0)))->size, 1); }
} // namespace

uint32_t make_blob(const void *data, uint32_t size)
{
    uint32_t place = guest_alloc(size ? size : 1);
    if (!place) return 0;
    std::memcpy(&M8(place), data, size);
    return wrap(new Blob(place, size), "KitBlob");
}

uint32_t take_blob(void *blob)
{
    if (!blob) return 0;
    uint32_t made = make_blob(call_slot<3, void *>(blob), static_cast<uint32_t>(call_slot<4, size_t>(blob)));
    static_cast<IUnknown *>(blob)->Release();
    return made;
}

// -- Command lists ------------------------------------------------------------

namespace {

void bridge_GetCachedBlob(Cpu *c)
{
    uint32_t out = argument(c, 1);
    void *blob = nullptr;
    HRESULT hr = call_slot<8, HRESULT, void **>(com_object(argument(c, 0)), out ? &blob : nullptr);
    if (out) M32(out) = take_blob(blob);
    finish(c, static_cast<uint32_t>(hr), 2);
}

struct HostLocation {
    CopyLocation<uint64_t> place = {};
    bool given;
    explicit HostLocation(uint32_t address) : given(address != 0)
    {
        if (!given) return;
        auto *from = pointer<const CopyLocation<uint32_t>>(address);
        place.resource = host_object(from->resource), place.type = from->type;
        if (from->type == 1) std::memcpy(&place.footprint, &from->footprint, sizeof place.footprint); // PLACED_FOOTPRINT
        else place.subresource = from->subresource;
    }
    const void *get() const { return given ? &place : nullptr; }
};

void bridge_CopyTextureRegion(Cpu *c)
{
    HostLocation to(argument(c, 1)), from(argument(c, 5));
    call_slot<16, void, const void *, uint32_t, uint32_t, uint32_t, const void *, const void *>(com_object(argument(c, 0)), to.get(), argument(c, 2), argument(c, 3),
        argument(c, 4), from.get(), argument(c, 6) ? pointer(argument(c, 6)) : nullptr);
    finish(c, 0, 7);
}

void bridge_ResourceBarrier(Cpu *c)
{
    auto *from = pointer<const Barrier<uint32_t>>(argument(c, 2));
    std::vector<Barrier<uint64_t>> all;
    for (uint32_t i = 0; i < argument(c, 1) && argument(c, 2); ++i) {
        Barrier<uint64_t> one = {};
        one.type = from[i].type, one.flags = from[i].flags;
        if (one.type == 0) {
            const auto &t = from[i].transition;
            one.transition = {host_object(t.resource), t.subresource, t.before, t.after};
        } else if (one.type == 1) one.aliasing = {host_object(from[i].aliasing.before), host_object(from[i].aliasing.after)};
        else one.resource = host_object(from[i].resource);
        all.push_back(one);
    }
    call_slot<26, void, uint32_t, const void *>(com_object(argument(c, 0)), static_cast<uint32_t>(all.size()), all.data());
    finish(c, 0, 3);
}

void bridge_OMSetRenderTargets(Cpu *c)
{
    uint32_t count = argument(c, 1), list = argument(c, 2), one_range = argument(c, 3), depth = argument(c, 4);
    std::vector<uint64_t> targets;
    for (uint32_t i = 0; i < (one_range && count ? 1 : count) && list; ++i) targets.push_back(M32(list + i * 4));
    uint64_t depth_view = depth ? M32(depth) : 0;
    call_slot<46, void, uint32_t, const uint64_t *, int32_t, const uint64_t *>(com_object(argument(c, 0)), count, list ? targets.data() : nullptr,
        static_cast<int32_t>(one_range), depth ? &depth_view : nullptr);
    finish(c, 0, 5);
}

void bridge_DiscardResource(Cpu *c)
{
    DiscardRegion<uint64_t> region = {};
    uint32_t given = argument(c, 2);
    if (given) {
        auto *from = pointer<const DiscardRegion<uint32_t>>(given);
        region = {from->rect_count, host_pointer(from->rects), from->first, from->count};
    }
    call_slot<51, void, void *, const void *>(com_object(argument(c, 0)), object_at(argument(c, 1)), given ? &region : nullptr);
    finish(c, 0, 3);
}

} // namespace

#define CHILD(T) {#T "::QueryInterface", com_query}, {#T "::AddRef", com_addref}, {#T "::Release", com_release}, \
    {#T "::GetPrivateData", get_private_data<3>}, {#T "::SetPrivateData", method<4, HRESULT, Place, uint32_t, Place>}, \
    {#T "::SetPrivateDataInterface", set_private_interface<5>}, {#T "::SetName", method<6, HRESULT, Place>}, \
    {#T "::GetDevice", method<7, HRESULT, Place, Out<ID3D12Device4_>>}
#define M(name, ...) {"ID3D12GraphicsCommandList::" #name, method<__VA_ARGS__>}
using GpuHandle = uint64_t; // and an address of the GPU's: two words in both programs

extern "C" const Bridge guest_bridge_d3d12_list[];
extern "C" const Bridge guest_bridge_d3d12_list[] = {
    {"KitBlob::QueryInterface", bridge_BlobQuery}, {"KitBlob::AddRef", com_addref}, {"KitBlob::Release", com_release},
    {"KitBlob::GetBufferPointer", bridge_GetBufferPointer}, {"KitBlob::GetBufferSize", bridge_GetBufferSize},
    CHILD(ID3D12CommandAllocator), {"ID3D12CommandAllocator::Reset", method<8, HRESULT>},
    CHILD(ID3D12PipelineState), {"ID3D12PipelineState::GetCachedBlob", bridge_GetCachedBlob},

    CHILD(ID3D12GraphicsCommandList), M(GetType, 8, uint32_t), M(Close, 9, HRESULT), M(Reset, 10, HRESULT, Object, Object), M(ClearState, 11, void, Object),
    M(DrawInstanced, 12, void, uint32_t, uint32_t, uint32_t, uint32_t), M(DrawIndexedInstanced, 13, void, uint32_t, uint32_t, uint32_t, int32_t, uint32_t),
    M(Dispatch, 14, void, uint32_t, uint32_t, uint32_t), M(CopyBufferRegion, 15, void, Object, uint64_t, Object, uint64_t, uint64_t),
    {"ID3D12GraphicsCommandList::CopyTextureRegion", bridge_CopyTextureRegion}, M(CopyResource, 17, void, Object, Object),
    M(CopyTiles, 18, void, Object, Place, Place, Object, uint64_t, uint32_t), M(ResolveSubresource, 19, void, Object, uint32_t, Object, uint32_t, uint32_t),
    M(IASetPrimitiveTopology, 20, void, uint32_t), M(RSSetViewports, 21, void, uint32_t, Place), M(RSSetScissorRects, 22, void, uint32_t, Place),
    M(OMSetBlendFactor, 23, void, Place), M(OMSetStencilRef, 24, void, uint32_t), M(SetPipelineState, 25, void, Object),
    {"ID3D12GraphicsCommandList::ResourceBarrier", bridge_ResourceBarrier}, M(ExecuteBundle, 27, void, Object), M(SetDescriptorHeaps, 28, void, uint32_t, Objects),
    M(SetComputeRootSignature, 29, void, Object), M(SetGraphicsRootSignature, 30, void, Object),
    M(SetComputeRootDescriptorTable, 31, void, uint32_t, GpuHandle), M(SetGraphicsRootDescriptorTable, 32, void, uint32_t, GpuHandle),
    M(SetComputeRoot32BitConstant, 33, void, uint32_t, uint32_t, uint32_t), M(SetGraphicsRoot32BitConstant, 34, void, uint32_t, uint32_t, uint32_t),
    M(SetComputeRoot32BitConstants, 35, void, uint32_t, uint32_t, Place, uint32_t), M(SetGraphicsRoot32BitConstants, 36, void, uint32_t, uint32_t, Place, uint32_t),
    M(SetComputeRootConstantBufferView, 37, void, uint32_t, GpuHandle), M(SetGraphicsRootConstantBufferView, 38, void, uint32_t, GpuHandle),
    M(SetComputeRootShaderResourceView, 39, void, uint32_t, GpuHandle), M(SetGraphicsRootShaderResourceView, 40, void, uint32_t, GpuHandle),
    M(SetComputeRootUnorderedAccessView, 41, void, uint32_t, GpuHandle), M(SetGraphicsRootUnorderedAccessView, 42, void, uint32_t, GpuHandle),
    M(IASetIndexBuffer, 43, void, Place), M(IASetVertexBuffers, 44, void, uint32_t, uint32_t, Place), M(SOSetTargets, 45, void, uint32_t, uint32_t, Place),
    {"ID3D12GraphicsCommandList::OMSetRenderTargets", bridge_OMSetRenderTargets},
    M(ClearDepthStencilView, 47, void, Size, uint32_t, float, uint8_t, uint32_t, Place), M(ClearRenderTargetView, 48, void, Size, Place, uint32_t, Place),
    M(ClearUnorderedAccessViewUint, 49, void, GpuHandle, Size, Object, Place, uint32_t, Place),
    M(ClearUnorderedAccessViewFloat, 50, void, GpuHandle, Size, Object, Place, uint32_t, Place),
    {"ID3D12GraphicsCommandList::DiscardResource", bridge_DiscardResource}, M(BeginQuery, 52, void, Object, uint32_t, uint32_t), M(EndQuery, 53, void, Object, uint32_t, uint32_t),
    M(ResolveQueryData, 54, void, Object, uint32_t, uint32_t, uint32_t, Object, uint64_t), M(SetPredication, 55, void, Object, uint64_t, uint32_t),
    M(SetMarker, 56, void, uint32_t, Place, uint32_t), M(BeginEvent, 57, void, uint32_t, Place, uint32_t), M(EndEvent, 58, void),
    M(ExecuteIndirect, 59, void, Object, uint32_t, Object, uint64_t, Object, uint64_t),
    {nullptr, nullptr},
};

} // namespace bridge12
