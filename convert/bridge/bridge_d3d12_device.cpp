// What d3d12.dll exports, and the methods of the device, its queues, fences, heaps and resources.
#include "bridge_private_data.h"
#include "bridge_d3d12.h"
#include "bridge_lent_memory.h"
#include "threads.h"
#include "found_dll.h"
#include "../../kit/src/d3d12/kit_d3d12_host.h"

#include <cstdio>
#include <map>
#include <unistd.h>

extern "C" int kit_clock_advance(uint64_t ticks); // the kit's clock.h
extern "C" uint64_t kit_ticks(void);

namespace bridge12 {

void refused(const char *what) { std::fprintf(stderr, "d3d12: the converter's bridge does not have %s\n", what); }

namespace {

// -- Exports ------------------------------------------------------------------

void bridge_D3D12CreateDevice(Cpu *c)
{
    kit_d3d12_set_mapped_memory(lent_take, lent_give); // buffers in upload and readback heaps
    uint32_t out = argument(c, 3);
    void *device = nullptr;
    int32_t hr = kit_d3d12_create_device(object_at(argument(c, 0)), argument(c, 1), pointer(argument(c, 2)), out ? &device : nullptr);
    if (out) M32(out) = wrap(device, "ID3D12Device4");
    guest_level_asked(argument(c, 1), static_cast<uint32_t>(hr) == 0x887a0004u, device); // DXGI_ERROR_UNSUPPORTED
    finish(c, static_cast<uint32_t>(hr), 4);
}

void bridge_D3D12GetDebugInterface(Cpu *c)
{
    uint32_t out = argument(c, 1);
    void *debug = nullptr;
    int32_t hr = kit_d3d12_get_debug_interface(pointer(argument(c, 0)), out ? &debug : nullptr);
    if (out) M32(out) = wrap(debug, "ID3D12Debug");
    finish(c, static_cast<uint32_t>(hr), 2);
}

struct HostRoot {
    RootSignature<uint64_t> desc;
    std::vector<RootParameter<uint64_t>> parameters;
    explicit HostRoot(uint32_t address)
    {
        auto *from = pointer<const RootSignature<uint32_t>>(address);
        auto *theirs = pointer<const RootParameter<uint32_t>>(from->parameters);
        for (uint32_t i = 0; i < from->parameter_count && from->parameters; ++i) {
            RootParameter<uint64_t> one = {};
            one.type = theirs[i].type, one.visibility = theirs[i].visibility;
            if (one.type == 0) one.table = {theirs[i].table.range_count, host_pointer(theirs[i].table.ranges)};
            else std::memcpy(one.values, theirs[i].values, sizeof one.values);
            parameters.push_back(one);
        }
        desc = {from->parameter_count, parameters.empty() ? 0 : reinterpret_cast<uint64_t>(parameters.data()), from->sampler_count, host_pointer(from->samplers), from->flags};
    }
};

void give_blobs(Cpu *c, int32_t hr, void *blob, void *error, uint32_t blob_out, uint32_t error_out, size_t arguments)
{
    if (blob_out) M32(blob_out) = take_blob(blob);
    if (error_out) M32(error_out) = take_blob(error);
    finish(c, static_cast<uint32_t>(hr), arguments);
}
void bridge_D3D12SerializeRootSignature(Cpu *c)
{
    if (!argument(c, 0)) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 4);
    HostRoot root(argument(c, 0));
    void *blob = nullptr, *error = nullptr;
    int32_t hr = kit_d3d12_serialize_root_signature(&root.desc, argument(c, 1), argument(c, 2) ? &blob : nullptr, argument(c, 3) ? &error : nullptr);
    give_blobs(c, hr, blob, error, argument(c, 2), argument(c, 3), 4);
}
void bridge_D3D12SerializeVersionedRootSignature(Cpu *c)
{
    if (!argument(c, 0)) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 3);
    HostRoot root(argument(c, 0) + 4);
    VersionedRootSignature<uint64_t> desc = {M32(argument(c, 0)), root.desc};
    void *blob = nullptr, *error = nullptr;
    int32_t hr = kit_d3d12_serialize_versioned_root_signature(&desc, argument(c, 1) ? &blob : nullptr, argument(c, 2) ? &error : nullptr);
    give_blobs(c, hr, blob, error, argument(c, 1), argument(c, 2), 3);
}

template <class Name, int Arguments, int Place> void refuse_export(Cpu *c)
{
    refused(Name::text);
    if (Place >= 0 && argument(c, Place)) M32(argument(c, Place)) = 0;
    finish(c, static_cast<uint32_t>(E_NOTIMPL), Arguments);
}
D3D12_NAME(D3D12CreateRootSignatureDeserializer);
D3D12_NAME(D3D12CreateVersionedRootSignatureDeserializer);
D3D12_NAME(D3D12EnableExperimentalFeatures);
D3D12_NAME(D3D12GetInterface);

// -- The device ---------------------------------------------------------------

void bridge_CreateGraphicsPipelineState(Cpu *c)
{
    uint32_t out = argument(c, 3);
    if (!argument(c, 1)) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 4);
    const auto &from = *pointer<const GraphicsPipeline<uint32_t>>(argument(c, 1));
    GraphicsPipeline<uint64_t> to = {};
    auto code = [](const Code<uint32_t> &theirs) { return Code<uint64_t>{host_pointer(theirs.data), theirs.size}; };
    to.root = host_object(from.root);
    to.vertex = code(from.vertex), to.pixel = code(from.pixel), to.domain = code(from.domain), to.hull = code(from.hull), to.geometry = code(from.geometry);
    to.stream_output.entry_count = from.stream_output.entry_count; // the kit refuses any, without looking at them
    std::memcpy(to.blend, from.blend, sizeof to.blend), std::memcpy(to.rasterizer, from.rasterizer, sizeof to.rasterizer);
    std::memcpy(to.depth_stencil, from.depth_stencil, sizeof to.depth_stencil), std::memcpy(to.target_formats, from.target_formats, sizeof to.target_formats);
    std::vector<InputElement<uint64_t>> elements = host_elements(from.input.elements, from.input.count);
    to.input = {elements.empty() ? 0 : reinterpret_cast<uint64_t>(elements.data()), static_cast<uint32_t>(elements.size())};
    to.sample_mask = from.sample_mask, to.strip_cut = from.strip_cut, to.topology = from.topology, to.target_count = from.target_count;
    to.depth_format = from.depth_format, to.samples = from.samples, to.quality = from.quality, to.node_mask = from.node_mask;
    to.cached = code(from.cached), to.flags = from.flags;
    void *state = nullptr;
    HRESULT hr = call_slot<10, HRESULT, const void *, const void *, void **>(com_object(argument(c, 0)), &to, pointer(argument(c, 2)), out ? &state : nullptr);
    if (out) M32(out) = wrap(state, "ID3D12PipelineState");
    finish(c, static_cast<uint32_t>(hr), 4);
}

void bridge_CreateComputePipelineState(Cpu *c)
{
    uint32_t out = argument(c, 3);
    if (!argument(c, 1)) return finish(c, static_cast<uint32_t>(E_INVALIDARG), 4);
    const auto &from = *pointer<const ComputePipeline<uint32_t>>(argument(c, 1));
    ComputePipeline<uint64_t> to = {host_object(from.root), {host_pointer(from.compute.data), from.compute.size}, from.node_mask,
        {host_pointer(from.cached.data), from.cached.size}, from.flags};
    void *state = nullptr;
    HRESULT hr = call_slot<11, HRESULT, const void *, const void *, void **>(com_object(argument(c, 0)), &to, pointer(argument(c, 2)), out ? &state : nullptr);
    if (out) M32(out) = wrap(state, "ID3D12PipelineState");
    finish(c, static_cast<uint32_t>(hr), 4);
}

void bridge_CreateCommandSignature(Cpu *c)
{
    struct Shape { uint32_t stride, count; uint64_t arguments; uint32_t node_mask; }; // D3D12_COMMAND_SIGNATURE_DESC
    Shape to = {};
    const uint32_t from = argument(c, 1), out = argument(c, 4);
    if (from) to = Shape{M32(from), M32(from + 4), host_pointer(M32(from + 8)), M32(from + 12)};
    void *made = nullptr;
    const HRESULT hr = call_slot<41, HRESULT, const void *, uint64_t, const void *, void **>(com_object(argument(c, 0)), from ? &to : nullptr,
        host_object(argument(c, 2)), pointer(argument(c, 3)), out ? &made : nullptr);
    if (out) M32(out) = wrap(made, "ID3D12CommandSignature");
    finish(c, static_cast<uint32_t>(hr), 5);
}

void bridge_CheckFeatureSupport(Cpu *c)
{
    void *device = com_object(argument(c, 0));
    uint32_t feature = argument(c, 1), data = argument(c, 2), size = argument(c, 3);
    HRESULT hr;
    if (feature == 2 && data) { // D3D12_FEATURE_FEATURE_LEVELS
        auto *theirs = pointer<FeatureLevels<uint32_t>>(data);
        FeatureLevels<uint64_t> levels = {theirs->count, host_pointer(theirs->asked), 0};
        hr = size == sizeof *theirs ? call_slot<13, HRESULT, uint32_t, void *, uint32_t>(device, feature, &levels, sizeof levels) : E_INVALIDARG;
        if (SUCCEEDED(hr)) theirs->best = levels.best;
    } else hr = call_slot<13, HRESULT, uint32_t, void *, uint32_t>(device, feature, data ? pointer(data) : nullptr, size);
    finish(c, static_cast<uint32_t>(hr), 4);
}

void bridge_CopyDescriptors(Cpu *c)
{
    std::vector<uint64_t> starts[2];
    for (int side = 0; side < 2; ++side)
        for (uint32_t i = 0; i < argument(c, 1 + 3 * side); ++i) starts[side].push_back(M32(argument(c, 2 + 3 * side) + 4 * i));
    auto sizes = [&](int at) { return argument(c, at) ? pointer<const uint32_t>(argument(c, at)) : nullptr; };
    call_slot<23, void, uint32_t, const uint64_t *, const uint32_t *, uint32_t, const uint64_t *, const uint32_t *, uint32_t>(com_object(argument(c, 0)),
        argument(c, 1), starts[0].data(), sizes(3), argument(c, 4), starts[1].data(), sizes(6), argument(c, 7));
    finish(c, 0, 8);
}

// -- Resources and fences -----------------------------------------------------

void bridge_Map(Cpu *c)
{
    Pass<Range<uint64_t>> range(c, 2);
    uint32_t out = argument(c, 3);
    void *data = nullptr;
    HRESULT hr = call_slot<8, HRESULT, uint32_t, const void *, void **>(com_object(argument(c, 0)), argument(c, 1), range.get(), out ? &data : nullptr);
    if (data && !in_guest(data)) guest_stop("Direct3D 12 mapped a resource outside the program's memory");
    if (out) M32(out) = data ? guest_address(data) : 0;
    finish(c, static_cast<uint32_t>(hr), 4);
}

void bridge_SetEventOnCompletion(Cpu *c)
{
    void *fence = com_object(argument(c, 0));
    uint64_t value = argument(c, 1) | static_cast<uint64_t>(argument(c, 2)) << 32;
    void *event = argument(c, 3) ? object_of(argument(c, 3)) : nullptr;
    auto reached = [=] { return call_slot<8, uint64_t>(fence) >= value; };
    HRESULT hr = S_OK;
    if (event) hr = call_slot<9, HRESULT, uint64_t, void *>(fence, value, event);
    else { // it returns when the value is reached, and another thread of the program's may have to do that
        guest_waits_outside(true);
        guest_wait(reached, INFINITE);
        guest_waits_outside(false);
    }
    finish(c, static_cast<uint32_t>(hr), 4);
}

// The GPU works in real time, which a virtual clock would run ahead of, to the end of the program's next wait. So with one
// the GPU's work takes no time: the call returns once the fence has its value.
void bridge_Signal(Cpu *c)
{
    void *fence = object_at(argument(c, 1));
    uint64_t value = argument(c, 2) | static_cast<uint64_t>(argument(c, 3)) << 32;
    HRESULT hr = call_slot<14, HRESULT, void *, uint64_t>(com_object(argument(c, 0)), fence, value);
    if (SUCCEEDED(hr) && kit_clock_advance(kit_ticks())) {
        auto reached = [=] { return call_slot<8, uint64_t>(fence) >= value; };
        for (int i = 0; i < 20000 && !reached(); ++i) usleep(100);
        if (!reached()) guest_waits_outside(true); // the queue itself waits, perhaps for this program
    }
    finish(c, static_cast<uint32_t>(hr), 4);
}

using HeapDesc = Words64<6>;     // D3D12_HEAP_DESC, 48 bytes
using ResourceDesc = Words64<7>; // D3D12_RESOURCE_DESC, 56 bytes

} // namespace

#define UNKNOWN(T) {#T "::QueryInterface", com_query}, {#T "::AddRef", com_addref}, {#T "::Release", com_release}
#define OBJECT(T) UNKNOWN(T), {#T "::GetPrivateData", get_private_data<3>}, {#T "::SetPrivateData", method<4, HRESULT, Place, uint32_t, Place>}, \
    {#T "::SetPrivateDataInterface", set_private_interface<5>}, {#T "::SetName", method<6, HRESULT, Place>}
#define CHILD(T) OBJECT(T), {#T "::GetDevice", method<7, HRESULT, Place, Out<ID3D12Device4_>>}
#define M(T, name, ...) {#T "::" #name, method<__VA_ARGS__>}

// The methods of each interface are here in their order: this is what its table is made from.
extern "C" const Bridge guest_bridge_d3d12_device[];
extern "C" const Bridge guest_bridge_d3d12_device[] = {
    OWN(D3D12CreateDevice), OWN(D3D12GetDebugInterface), OWN(D3D12SerializeRootSignature), OWN(D3D12SerializeVersionedRootSignature),
    {"D3D12CreateRootSignatureDeserializer", refuse_export<D3D12CreateRootSignatureDeserializer_, 4, 3>},
    {"D3D12CreateVersionedRootSignatureDeserializer", refuse_export<D3D12CreateVersionedRootSignatureDeserializer_, 4, 3>},
    {"D3D12EnableExperimentalFeatures", refuse_export<D3D12EnableExperimentalFeatures_, 4, -1>}, {"D3D12GetInterface", refuse_export<D3D12GetInterface_, 3, 2>},

    UNKNOWN(ID3D12Debug), M(ID3D12Debug, EnableDebugLayer, 3, void),

    OBJECT(ID3D12Device4), M(ID3D12Device4, GetNodeCount, 7, uint32_t),
    M(ID3D12Device4, CreateCommandQueue, 8, HRESULT, Place, Place, Out<ID3D12CommandQueue_>),
    M(ID3D12Device4, CreateCommandAllocator, 9, HRESULT, uint32_t, Place, Out<ID3D12CommandAllocator_>),
    {"ID3D12Device4::CreateGraphicsPipelineState", bridge_CreateGraphicsPipelineState}, {"ID3D12Device4::CreateComputePipelineState", bridge_CreateComputePipelineState},
    M(ID3D12Device4, CreateCommandList, 12, HRESULT, uint32_t, uint32_t, Object, Object, Place, Out<ID3D12GraphicsCommandList_>),
    {"ID3D12Device4::CheckFeatureSupport", bridge_CheckFeatureSupport},
    M(ID3D12Device4, CreateDescriptorHeap, 14, HRESULT, Place, Place, Out<ID3D12DescriptorHeap_>),
    M(ID3D12Device4, GetDescriptorHandleIncrementSize, 15, uint32_t, uint32_t),
    M(ID3D12Device4, CreateRootSignature, 16, HRESULT, uint32_t, Place, Size, Place, Out<ID3D12RootSignature_>),
    M(ID3D12Device4, CreateConstantBufferView, 17, void, Place, Size), M(ID3D12Device4, CreateShaderResourceView, 18, void, Object, Place, Size),
    M(ID3D12Device4, CreateUnorderedAccessView, 19, void, Object, Object, Place, Size), M(ID3D12Device4, CreateRenderTargetView, 20, void, Object, Place, Size),
    M(ID3D12Device4, CreateDepthStencilView, 21, void, Object, Place, Size), M(ID3D12Device4, CreateSampler, 22, void, Place, Size),
    {"ID3D12Device4::CopyDescriptors", bridge_CopyDescriptors}, M(ID3D12Device4, CopyDescriptorsSimple, 24, void, uint32_t, Size, Size, uint32_t),
    M(ID3D12Device4, GetResourceAllocationInfo, 25, Words64<2>, uint32_t, uint32_t, Place), M(ID3D12Device4, GetCustomHeapProperties, 26, Words32<5>, uint32_t, uint32_t),
    M(ID3D12Device4, CreateCommittedResource, 27, HRESULT, Place, uint32_t, Place, uint32_t, Place, Place, Out<ID3D12Resource_>),
    M(ID3D12Device4, CreateHeap, 28, HRESULT, Place, Place, Out<ID3D12Heap_>),
    M(ID3D12Device4, CreatePlacedResource, 29, HRESULT, Object, uint64_t, Place, uint32_t, Place, Place, Out<ID3D12Resource_>),
    M(ID3D12Device4, CreateReservedResource, 30, HRESULT, Place, uint32_t, Place, Place, Out<ID3D12Resource_>),
    M(ID3D12Device4, CreateSharedHandle, 31, HRESULT, Object, Place, uint32_t, Place, HandleOut), M(ID3D12Device4, OpenSharedHandle, 32, HRESULT, Place, Place, HandleOut),
    M(ID3D12Device4, OpenSharedHandleByName, 33, HRESULT, Place, uint32_t, HandleOut), M(ID3D12Device4, MakeResident, 34, HRESULT, uint32_t, Objects),
    M(ID3D12Device4, Evict, 35, HRESULT, uint32_t, Objects), M(ID3D12Device4, CreateFence, 36, HRESULT, uint64_t, uint32_t, Place, Out<ID3D12Fence_>),
    M(ID3D12Device4, GetDeviceRemovedReason, 37, HRESULT),
    M(ID3D12Device4, GetCopyableFootprints, 38, void, Place, uint32_t, uint32_t, uint64_t, Place, Place, Place, Place),
    M(ID3D12Device4, CreateQueryHeap, 39, HRESULT, Place, Place, Out<ID3D12QueryHeap_>), M(ID3D12Device4, SetStablePowerState, 40, HRESULT, uint32_t),
    {"ID3D12Device4::CreateCommandSignature", bridge_CreateCommandSignature},
    M(ID3D12Device4, GetResourceTiling, 42, void, Object, Place, Place, Place, Place, uint32_t, Place), M(ID3D12Device4, GetAdapterLuid, 43, Words32<2>),
    // One table serves every version: the kit has one object with all of them, and the older ones are the start of it.
    M(ID3D12Device4, CreatePipelineLibrary, 44, HRESULT, Place, Size, Place, HandleOut), {"ID3D12Device4::SetEventOnMultipleFenceCompletion", bridge_SetEventOnMultipleFenceCompletion},
    M(ID3D12Device4, SetResidencyPriority, 46, HRESULT, uint32_t, Objects, Place), {"ID3D12Device4::CreatePipelineState", bridge_CreatePipelineState},
    M(ID3D12Device4, OpenExistingHeapFromAddress, 48, HRESULT, Place, Place, Out<ID3D12Heap_>), M(ID3D12Device4, OpenExistingHeapFromFileMapping, 49, HRESULT, Handle, Place, Out<ID3D12Heap_>),
    M(ID3D12Device4, EnqueueMakeResident, 50, HRESULT, uint32_t, uint32_t, Objects, Object, uint64_t),
    M(ID3D12Device4, CreateCommandList1, 51, HRESULT, uint32_t, uint32_t, uint32_t, Place, Out<ID3D12GraphicsCommandList_>),
    M(ID3D12Device4, CreateProtectedResourceSession, 52, HRESULT, Place, Place, HandleOut),
    M(ID3D12Device4, CreateCommittedResource1, 53, HRESULT, Place, uint32_t, Place, uint32_t, Place, Object, Place, Out<ID3D12Resource_>),
    M(ID3D12Device4, CreateHeap1, 54, HRESULT, Place, Object, Place, Out<ID3D12Heap_>), M(ID3D12Device4, CreateReservedResource1, 55, HRESULT, Place, uint32_t, Place, Object, Place, Out<ID3D12Resource_>),
    M(ID3D12Device4, GetResourceAllocationInfo1, 56, Words64<2>, uint32_t, uint32_t, Place, Place),

    CHILD(ID3D12CommandQueue), M(ID3D12CommandQueue, UpdateTileMappings, 8, void, Object, uint32_t, Place, Place, Object, uint32_t, Place, Place, Place, uint32_t),
    M(ID3D12CommandQueue, CopyTileMappings, 9, void, Object, Place, Object, Place, Place, uint32_t), M(ID3D12CommandQueue, ExecuteCommandLists, 10, void, uint32_t, Objects),
    M(ID3D12CommandQueue, SetMarker, 11, void, uint32_t, Place, uint32_t), M(ID3D12CommandQueue, BeginEvent, 12, void, uint32_t, Place, uint32_t),
    M(ID3D12CommandQueue, EndEvent, 13, void), {"ID3D12CommandQueue::Signal", bridge_Signal}, M(ID3D12CommandQueue, Wait, 15, HRESULT, Object, uint64_t),
    M(ID3D12CommandQueue, GetTimestampFrequency, 16, HRESULT, Place), M(ID3D12CommandQueue, GetClockCalibration, 17, HRESULT, Place, Place),
    M(ID3D12CommandQueue, GetDesc, 18, Words32<4>),

    CHILD(ID3D12Fence), M(ID3D12Fence, GetCompletedValue, 8, uint64_t), {"ID3D12Fence::SetEventOnCompletion", bridge_SetEventOnCompletion},
    M(ID3D12Fence, Signal, 10, HRESULT, uint64_t),

    CHILD(ID3D12Resource), {"ID3D12Resource::Map", bridge_Map}, M(ID3D12Resource, Unmap, 9, void, uint32_t, Range<uint64_t>),
    M(ID3D12Resource, GetDesc, 10, ResourceDesc), M(ID3D12Resource, GetGPUVirtualAddress, 11, uint64_t),
    M(ID3D12Resource, WriteToSubresource, 12, HRESULT, uint32_t, Place, Place, uint32_t, uint32_t),
    M(ID3D12Resource, ReadFromSubresource, 13, HRESULT, Place, uint32_t, uint32_t, uint32_t, Place), M(ID3D12Resource, GetHeapProperties, 14, HRESULT, Place, Place),

    CHILD(ID3D12Heap), M(ID3D12Heap, GetDesc, 8, HeapDesc),
    CHILD(ID3D12DescriptorHeap), M(ID3D12DescriptorHeap, GetDesc, 8, Words32<4>), M(ID3D12DescriptorHeap, GetCPUDescriptorHandleForHeapStart, 9, HandleResult),
    M(ID3D12DescriptorHeap, GetGPUDescriptorHandleForHeapStart, 10, Words64<1>),
    CHILD(ID3D12QueryHeap), CHILD(ID3D12CommandSignature), CHILD(ID3D12RootSignature),
    {nullptr, nullptr},
};

} // namespace bridge12
