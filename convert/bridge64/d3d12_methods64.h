// The interfaces of Direct3D 12 as Microsoft documents them, as far as the kit's layer has them: which methods there are, in what
// order, and which arguments are objects or numbers with a point. What a structure holds does not matter here, only its size when
// it is a result. The methods whose names begin with Kit have a few lines of their own in bridge64_d3d12.cpp.
#ifndef CONVERT_D3D12_METHODS64_H
#define CONVERT_D3D12_METHODS64_H

#include "dxgi_methods64.h"

typedef void Struct12; // one of Direct3D's structures, or a list of them
struct CpuPlace12 { SIZE_T at; };
struct GpuPlace12 { UINT64 at; };
struct Desc12 { UINT word[4]; }; // of a queue, or of a heap of descriptors
struct HeapKind12 { UINT word[5]; };
struct Allocation12 { UINT64 word[2]; };
struct HeapDesc12 { UINT64 word[6]; };
struct ResourceDesc12 { UINT64 word[7]; };

struct ID3D12Heap;
struct ID3D12Device;

struct ID3D10Blob : IUnknown { // Direct3D 12 calls it ID3DBlob
    STDMETHOD_(void *, GetBufferPointer)() PURE;
    STDMETHOD_(SIZE_T, GetBufferSize)() PURE;
};
struct ID3D12Debug : IUnknown { STDMETHOD_(void, EnableDebugLayer)() PURE; };
struct ID3D12RootSignatureDeserializer : IUnknown { STDMETHOD_(const Struct12 *, GetRootSignatureDesc)() PURE; };
struct ID3D12VersionedRootSignatureDeserializer : IUnknown {
    STDMETHOD(GetRootSignatureDescAtVersion)(UINT version, const Struct12 **desc) PURE;
    STDMETHOD_(const Struct12 *, GetUnconvertedRootSignatureDesc)() PURE;
};

struct ID3D12Object : IUnknown {
    STDMETHOD(GetPrivateData)(REFGUID name, UINT *size, void *data) PURE;
    STDMETHOD(SetPrivateData)(REFGUID name, UINT size, const void *data) PURE;
    STDMETHOD(SetPrivateDataInterface)(REFGUID name, const IUnknown *object) PURE;
    STDMETHOD(SetName)(const WCHAR *name) PURE;
};
struct ID3D12DeviceChild : ID3D12Object { STDMETHOD(GetDevice)(REFIID iid, void **device) PURE; };
struct ID3D12Pageable : ID3D12DeviceChild {};
struct ID3D12RootSignature : ID3D12DeviceChild {};
struct ID3D12QueryHeap : ID3D12Pageable {};
struct ID3D12CommandSignature : ID3D12Pageable {};
struct ID3D12Heap : ID3D12Pageable { STDMETHOD_(HeapDesc12, GetDesc)() PURE; };
struct ID3D12Resource : ID3D12Pageable {
    STDMETHOD(Map)(UINT part, const Struct12 *read, void **data) PURE;
    STDMETHOD_(void, Unmap)(UINT part, const Struct12 *written) PURE;
    STDMETHOD_(ResourceDesc12, GetDesc)() PURE;
    STDMETHOD_(UINT64, GetGPUVirtualAddress)() PURE;
    STDMETHOD(WriteToSubresource)(UINT part, const Struct12 *box, const void *from, UINT row, UINT slice) PURE;
    STDMETHOD(ReadFromSubresource)(void *to, UINT row, UINT slice, UINT part, const Struct12 *box) PURE;
    STDMETHOD(GetHeapProperties)(Struct12 *properties, UINT *flags) PURE;
};
struct ID3D12CommandAllocator : ID3D12Pageable { STDMETHOD(Reset)() PURE; };
struct ID3D12Fence : ID3D12Pageable {
    STDMETHOD_(UINT64, GetCompletedValue)() PURE;
    STDMETHOD(KitSetEventOnCompletion)(UINT64 value, HANDLE event) PURE;
    STDMETHOD(Signal)(UINT64 value) PURE;
};
struct ID3D12PipelineState : ID3D12Pageable { STDMETHOD(GetCachedBlob)(ID3D10Blob **blob) PURE; };
struct ID3D12DescriptorHeap : ID3D12Pageable {
    STDMETHOD_(Desc12, GetDesc)() PURE;
    STDMETHOD_(CpuPlace12, GetCPUDescriptorHandleForHeapStart)() PURE;
    STDMETHOD_(GpuPlace12, GetGPUDescriptorHandleForHeapStart)() PURE;
};

struct ID3D12CommandList : ID3D12DeviceChild { STDMETHOD_(UINT, GetType)() PURE; };
struct ID3D12GraphicsCommandList : ID3D12CommandList {
    STDMETHOD(Close)() PURE;
    STDMETHOD(Reset)(ID3D12CommandAllocator *allocator, ID3D12PipelineState *state) PURE;
    STDMETHOD_(void, ClearState)(ID3D12PipelineState *state) PURE;
    STDMETHOD_(void, DrawInstanced)(UINT corners, UINT instances, UINT first, UINT first_instance) PURE;
    STDMETHOD_(void, DrawIndexedInstanced)(UINT indices, UINT instances, UINT first, INT base, UINT first_instance) PURE;
    STDMETHOD_(void, Dispatch)(UINT x, UINT y, UINT z) PURE;
    STDMETHOD_(void, CopyBufferRegion)(ID3D12Resource *to, UINT64 to_offset, ID3D12Resource *from, UINT64 from_offset, UINT64 size) PURE;
    STDMETHOD_(void, CopyTextureRegion)(const Struct12 *to, UINT x, UINT y, UINT z, const Struct12 *from, const Struct12 *box) PURE;
    STDMETHOD_(void, CopyResource)(ID3D12Resource *to, ID3D12Resource *from) PURE;
    STDMETHOD_(void, CopyTiles)(ID3D12Resource *tiled, const Struct12 *start, const Struct12 *size, ID3D12Resource *buffer, UINT64 offset, UINT flags) PURE;
    STDMETHOD_(void, ResolveSubresource)(ID3D12Resource *to, UINT to_part, ID3D12Resource *from, UINT from_part, UINT format) PURE;
    STDMETHOD_(void, IASetPrimitiveTopology)(UINT topology) PURE;
    STDMETHOD_(void, RSSetViewports)(UINT count, const Struct12 *viewports) PURE;
    STDMETHOD_(void, RSSetScissorRects)(UINT count, const Struct12 *rects) PURE;
    STDMETHOD_(void, OMSetBlendFactor)(const FLOAT *factor) PURE;
    STDMETHOD_(void, OMSetStencilRef)(UINT reference) PURE;
    STDMETHOD_(void, SetPipelineState)(ID3D12PipelineState *state) PURE;
    STDMETHOD_(void, ResourceBarrier)(UINT count, const Struct12 *barriers) PURE;
    STDMETHOD_(void, ExecuteBundle)(ID3D12GraphicsCommandList *list) PURE;
    STDMETHOD_(void, SetDescriptorHeaps)(UINT count, ID3D12DescriptorHeap *const *heaps) PURE;
    STDMETHOD_(void, SetComputeRootSignature)(ID3D12RootSignature *root) PURE;
    STDMETHOD_(void, SetGraphicsRootSignature)(ID3D12RootSignature *root) PURE;
    STDMETHOD_(void, SetComputeRootDescriptorTable)(UINT parameter, GpuPlace12 first) PURE;
    STDMETHOD_(void, SetGraphicsRootDescriptorTable)(UINT parameter, GpuPlace12 first) PURE;
    STDMETHOD_(void, SetComputeRoot32BitConstant)(UINT parameter, UINT value, UINT at) PURE;
    STDMETHOD_(void, SetGraphicsRoot32BitConstant)(UINT parameter, UINT value, UINT at) PURE;
    STDMETHOD_(void, SetComputeRoot32BitConstants)(UINT parameter, UINT count, const void *values, UINT at) PURE;
    STDMETHOD_(void, SetGraphicsRoot32BitConstants)(UINT parameter, UINT count, const void *values, UINT at) PURE;
    STDMETHOD_(void, SetComputeRootConstantBufferView)(UINT parameter, UINT64 address) PURE;
    STDMETHOD_(void, SetGraphicsRootConstantBufferView)(UINT parameter, UINT64 address) PURE;
    STDMETHOD_(void, SetComputeRootShaderResourceView)(UINT parameter, UINT64 address) PURE;
    STDMETHOD_(void, SetGraphicsRootShaderResourceView)(UINT parameter, UINT64 address) PURE;
    STDMETHOD_(void, SetComputeRootUnorderedAccessView)(UINT parameter, UINT64 address) PURE;
    STDMETHOD_(void, SetGraphicsRootUnorderedAccessView)(UINT parameter, UINT64 address) PURE;
    STDMETHOD_(void, IASetIndexBuffer)(const Struct12 *view) PURE;
    STDMETHOD_(void, IASetVertexBuffers)(UINT first, UINT count, const Struct12 *views) PURE;
    STDMETHOD_(void, SOSetTargets)(UINT first, UINT count, const Struct12 *views) PURE;
    STDMETHOD_(void, OMSetRenderTargets)(UINT count, const CpuPlace12 *targets, BOOL one_range, const CpuPlace12 *depth) PURE;
    STDMETHOD_(void, ClearDepthStencilView)(CpuPlace12 view, UINT flags, FLOAT depth, UINT8 stencil, UINT count, const Struct12 *rects) PURE;
    STDMETHOD_(void, ClearRenderTargetView)(CpuPlace12 view, const FLOAT *colour, UINT count, const Struct12 *rects) PURE;
    STDMETHOD_(void, ClearUnorderedAccessViewUint)(GpuPlace12 view, CpuPlace12 same, ID3D12Resource *resource, const UINT *values, UINT count, const Struct12 *rects) PURE;
    STDMETHOD_(void, ClearUnorderedAccessViewFloat)(GpuPlace12 view, CpuPlace12 same, ID3D12Resource *resource, const FLOAT *values, UINT count, const Struct12 *rects) PURE;
    STDMETHOD_(void, DiscardResource)(ID3D12Resource *resource, const Struct12 *region) PURE;
    STDMETHOD_(void, BeginQuery)(ID3D12QueryHeap *heap, UINT type, UINT index) PURE;
    STDMETHOD_(void, EndQuery)(ID3D12QueryHeap *heap, UINT type, UINT index) PURE;
    STDMETHOD_(void, ResolveQueryData)(ID3D12QueryHeap *heap, UINT type, UINT first, UINT count, ID3D12Resource *to, UINT64 offset) PURE;
    STDMETHOD_(void, SetPredication)(ID3D12Resource *buffer, UINT64 offset, UINT operation) PURE;
    STDMETHOD_(void, SetMarker)(UINT kind, const void *data, UINT size) PURE;
    STDMETHOD_(void, BeginEvent)(UINT kind, const void *data, UINT size) PURE;
    STDMETHOD_(void, EndEvent)() PURE;
    STDMETHOD_(void, ExecuteIndirect)(ID3D12CommandSignature *signature, UINT most, ID3D12Resource *arguments, UINT64 offset, ID3D12Resource *count, UINT64 count_offset) PURE;
};
struct ID3D12CommandQueue : ID3D12Pageable {
    STDMETHOD_(void, UpdateTileMappings)(ID3D12Resource *resource, UINT regions, const Struct12 *starts, const Struct12 *sizes, ID3D12Heap *heap, UINT ranges,
        const UINT *range_flags, const UINT *offsets, const UINT *counts, UINT flags) PURE;
    STDMETHOD_(void, CopyTileMappings)(ID3D12Resource *to, const Struct12 *to_start, ID3D12Resource *from, const Struct12 *from_start, const Struct12 *size, UINT flags) PURE;
    STDMETHOD_(void, ExecuteCommandLists)(UINT count, ID3D12CommandList *const *lists) PURE;
    STDMETHOD_(void, SetMarker)(UINT kind, const void *data, UINT size) PURE;
    STDMETHOD_(void, BeginEvent)(UINT kind, const void *data, UINT size) PURE;
    STDMETHOD_(void, EndEvent)() PURE;
    STDMETHOD(KitSignal)(ID3D12Fence *fence, UINT64 value) PURE;
    STDMETHOD(Wait)(ID3D12Fence *fence, UINT64 value) PURE;
    STDMETHOD(GetTimestampFrequency)(UINT64 *frequency) PURE;
    STDMETHOD(GetClockCalibration)(UINT64 *gpu, UINT64 *cpu) PURE;
    STDMETHOD_(Desc12, GetDesc)() PURE;
};

struct ID3D12Device : ID3D12Object {
    STDMETHOD_(UINT, GetNodeCount)() PURE;
    STDMETHOD(CreateCommandQueue)(const Struct12 *desc, REFIID iid, void **queue) PURE;
    STDMETHOD(CreateCommandAllocator)(UINT type, REFIID iid, void **allocator) PURE;
    STDMETHOD(CreateGraphicsPipelineState)(const Struct12 *desc, REFIID iid, void **state) PURE;
    STDMETHOD(CreateComputePipelineState)(const Struct12 *desc, REFIID iid, void **state) PURE;
    STDMETHOD(CreateCommandList)(UINT node, UINT type, ID3D12CommandAllocator *allocator, ID3D12PipelineState *state, REFIID iid, void **list) PURE;
    STDMETHOD(CheckFeatureSupport)(UINT feature, void *data, UINT size) PURE;
    STDMETHOD(CreateDescriptorHeap)(const Struct12 *desc, REFIID iid, void **heap) PURE;
    STDMETHOD_(UINT, GetDescriptorHandleIncrementSize)(UINT type) PURE;
    STDMETHOD(CreateRootSignature)(UINT node, const void *data, SIZE_T size, REFIID iid, void **root) PURE;
    STDMETHOD_(void, CreateConstantBufferView)(const Struct12 *desc, CpuPlace12 to) PURE;
    STDMETHOD_(void, CreateShaderResourceView)(ID3D12Resource *resource, const Struct12 *desc, CpuPlace12 to) PURE;
    STDMETHOD_(void, CreateUnorderedAccessView)(ID3D12Resource *resource, ID3D12Resource *counter, const Struct12 *desc, CpuPlace12 to) PURE;
    STDMETHOD_(void, CreateRenderTargetView)(ID3D12Resource *resource, const Struct12 *desc, CpuPlace12 to) PURE;
    STDMETHOD_(void, CreateDepthStencilView)(ID3D12Resource *resource, const Struct12 *desc, CpuPlace12 to) PURE;
    STDMETHOD_(void, CreateSampler)(const Struct12 *desc, CpuPlace12 to) PURE;
    STDMETHOD_(void, CopyDescriptors)(UINT to_count, const CpuPlace12 *to, const UINT *to_sizes, UINT from_count, const CpuPlace12 *from, const UINT *from_sizes, UINT type) PURE;
    STDMETHOD_(void, CopyDescriptorsSimple)(UINT count, CpuPlace12 to, CpuPlace12 from, UINT type) PURE;
    STDMETHOD_(Allocation12, GetResourceAllocationInfo)(UINT nodes, UINT count, const Struct12 *descs) PURE;
    STDMETHOD_(HeapKind12, GetCustomHeapProperties)(UINT node, UINT type) PURE;
    STDMETHOD(CreateCommittedResource)(const Struct12 *heap, UINT flags, const Struct12 *desc, UINT state, const Struct12 *clear, REFIID iid, void **resource) PURE;
    STDMETHOD(CreateHeap)(const Struct12 *desc, REFIID iid, void **heap) PURE;
    STDMETHOD(CreatePlacedResource)(ID3D12Heap *heap, UINT64 offset, const Struct12 *desc, UINT state, const Struct12 *clear, REFIID iid, void **resource) PURE;
    STDMETHOD(CreateReservedResource)(const Struct12 *desc, UINT state, const Struct12 *clear, REFIID iid, void **resource) PURE;
    STDMETHOD(CreateSharedHandle)(ID3D12DeviceChild *object, const Struct12 *security, DWORD access, const WCHAR *name, HANDLE *handle) PURE;
    STDMETHOD(OpenSharedHandle)(HANDLE handle, REFIID iid, void **object) PURE;
    STDMETHOD(OpenSharedHandleByName)(const WCHAR *name, DWORD access, HANDLE *handle) PURE;
    STDMETHOD(MakeResident)(UINT count, ID3D12Pageable *const *objects) PURE;
    STDMETHOD(Evict)(UINT count, ID3D12Pageable *const *objects) PURE;
    STDMETHOD(CreateFence)(UINT64 value, UINT flags, REFIID iid, void **fence) PURE;
    STDMETHOD(GetDeviceRemovedReason)() PURE;
    STDMETHOD_(void, GetCopyableFootprints)(const Struct12 *desc, UINT first, UINT count, UINT64 offset, Struct12 *layouts, UINT *rows, UINT64 *row_sizes, UINT64 *total) PURE;
    STDMETHOD(CreateQueryHeap)(const Struct12 *desc, REFIID iid, void **heap) PURE;
    STDMETHOD(SetStablePowerState)(BOOL on) PURE;
    STDMETHOD(CreateCommandSignature)(const Struct12 *desc, ID3D12RootSignature *root, REFIID iid, void **signature) PURE;
    STDMETHOD_(void, GetResourceTiling)(ID3D12Resource *resource, UINT *tiles, Struct12 *packed, Struct12 *shape, UINT *count, UINT first, Struct12 *tilings) PURE;
    STDMETHOD_(LUID, GetAdapterLuid)() PURE;
};
struct ID3D12Device1 : ID3D12Device {
    STDMETHOD(CreatePipelineLibrary)(const void *data, SIZE_T size, REFIID iid, void **library) PURE;
    STDMETHOD(KitSetEventOnMultipleFenceCompletion)(ID3D12Fence *const *fences, const UINT64 *values, UINT count, UINT flags, HANDLE event) PURE;
    STDMETHOD(SetResidencyPriority)(UINT count, ID3D12Pageable *const *objects, const UINT *priorities) PURE;
};
struct ID3D12Device2 : ID3D12Device1 { STDMETHOD(CreatePipelineState)(const Struct12 *stream, REFIID iid, void **state) PURE; };
struct ID3D12Device3 : ID3D12Device2 {
    STDMETHOD(OpenExistingHeapFromAddress)(const void *address, REFIID iid, void **heap) PURE;
    STDMETHOD(OpenExistingHeapFromFileMapping)(HANDLE mapping, REFIID iid, void **heap) PURE;
    STDMETHOD(EnqueueMakeResident)(UINT flags, UINT count, ID3D12Pageable *const *objects, ID3D12Fence *fence, UINT64 value) PURE;
};
struct ID3D12Device4 : ID3D12Device3 {
    STDMETHOD(CreateCommandList1)(UINT node, UINT type, UINT flags, REFIID iid, void **list) PURE;
    STDMETHOD(CreateProtectedResourceSession)(const Struct12 *desc, REFIID iid, void **session) PURE;
    STDMETHOD(CreateCommittedResource1)(const Struct12 *heap, UINT flags, const Struct12 *desc, UINT state, const Struct12 *clear, IUnknown *session, REFIID iid, void **resource) PURE;
    STDMETHOD(CreateHeap1)(const Struct12 *desc, IUnknown *session, REFIID iid, void **heap) PURE;
    STDMETHOD(CreateReservedResource1)(const Struct12 *desc, UINT state, const Struct12 *clear, IUnknown *session, REFIID iid, void **resource) PURE;
    STDMETHOD_(Allocation12, GetResourceAllocationInfo1)(UINT nodes, UINT count, const Struct12 *descs, Struct12 *each) PURE;
};

#define DXGI_ID(...) // interfaces64.py reads them
DXGI_ID(ID3D10Blob, 0x8ba5fb08, 0x5195, 0x40e2, 0xac, 0x58, 0xd, 0x98, 0x9c, 0x3a, 0x1, 0x2)
DXGI_ID(ID3D12Debug, 0x344488b7, 0x6846, 0x474b, 0xb9, 0x89, 0xf0, 0x27, 0x44, 0x82, 0x45, 0xe0)
DXGI_ID(ID3D12RootSignatureDeserializer, 0x34AB647B, 0x3CC8, 0x46AC, 0x84, 0x1B, 0xC0, 0x96, 0x56, 0x45, 0xC0, 0x46)
DXGI_ID(ID3D12VersionedRootSignatureDeserializer, 0x7F91CE67, 0x090C, 0x4BB7, 0xB7, 0x8E, 0xED, 0x8F, 0xF2, 0xE3, 0x1D, 0xA0)
DXGI_ID(ID3D12Object, 0xc4fec28f, 0x7966, 0x4e95, 0x9f, 0x94, 0xf4, 0x31, 0xcb, 0x56, 0xc3, 0xb8)
DXGI_ID(ID3D12DeviceChild, 0x905db94b, 0xa00c, 0x4140, 0x9d, 0xf5, 0x2b, 0x64, 0xca, 0x9e, 0xa3, 0x57)
DXGI_ID(ID3D12Pageable, 0x63ee58fb, 0x1268, 0x4835, 0x86, 0xda, 0xf0, 0x08, 0xce, 0x62, 0xf0, 0xd6)
DXGI_ID(ID3D12RootSignature, 0xc54a6b66, 0x72df, 0x4ee8, 0x8b, 0xe5, 0xa9, 0x46, 0xa1, 0x42, 0x92, 0x14)
DXGI_ID(ID3D12QueryHeap, 0x0d9658ae, 0xed45, 0x469e, 0xa6, 0x1d, 0x97, 0x0e, 0xc5, 0x83, 0xca, 0xb4)
DXGI_ID(ID3D12CommandSignature, 0xc36a797c, 0xec80, 0x4f0a, 0x89, 0x85, 0xa7, 0xb2, 0x47, 0x50, 0x82, 0xd1)
DXGI_ID(ID3D12Heap, 0x6b3b2502, 0x6e51, 0x45b3, 0x90, 0xee, 0x98, 0x84, 0x26, 0x5e, 0x8d, 0xf3)
DXGI_ID(ID3D12Resource, 0x696442be, 0xa72e, 0x4059, 0xbc, 0x79, 0x5b, 0x5c, 0x98, 0x04, 0x0f, 0xad)
DXGI_ID(ID3D12CommandAllocator, 0x6102dee4, 0xaf59, 0x4b09, 0xb9, 0x99, 0xb4, 0x4d, 0x73, 0xf0, 0x9b, 0x24)
DXGI_ID(ID3D12Fence, 0x0a753dcf, 0xc4d8, 0x4b91, 0xad, 0xf6, 0xbe, 0x5a, 0x60, 0xd9, 0x5a, 0x76)
DXGI_ID(ID3D12PipelineState, 0x765a30f3, 0xf624, 0x4c6f, 0xa8, 0x28, 0xac, 0xe9, 0x48, 0x62, 0x24, 0x45)
DXGI_ID(ID3D12DescriptorHeap, 0x8efb471d, 0x616c, 0x4f49, 0x90, 0xf7, 0x12, 0x7b, 0xb7, 0x63, 0xfa, 0x51)
DXGI_ID(ID3D12CommandList, 0x7116d91c, 0xe7e4, 0x47ce, 0xb8, 0xc6, 0xec, 0x81, 0x68, 0xf4, 0x37, 0xe5)
DXGI_ID(ID3D12GraphicsCommandList, 0x5b160d0f, 0xac1b, 0x4185, 0x8b, 0xa8, 0xb3, 0xae, 0x42, 0xa5, 0xa4, 0x55)
DXGI_ID(ID3D12CommandQueue, 0x0ec870a6, 0x5d7e, 0x4c22, 0x8c, 0xfc, 0x5b, 0xaa, 0xe0, 0x76, 0x16, 0xed)
DXGI_ID(ID3D12Device, 0x189819f1, 0x1db6, 0x4b57, 0xbe, 0x54, 0x18, 0x21, 0x33, 0x9b, 0x85, 0xf7)
DXGI_ID(ID3D12Device1, 0x77acce80, 0x638e, 0x4e65, 0x88, 0x95, 0xc1, 0xf2, 0x33, 0x86, 0x86, 0x3e)
DXGI_ID(ID3D12Device2, 0x30baa41e, 0xb15b, 0x475c, 0xa0, 0xbb, 0x1a, 0xf5, 0xc5, 0xb6, 0x43, 0x28)
DXGI_ID(ID3D12Device3, 0x81dadc15, 0x2bad, 0x4392, 0x93, 0xc5, 0x10, 0x13, 0x45, 0xc4, 0xaa, 0x98)
DXGI_ID(ID3D12Device4, 0xe865df17, 0xa9ee, 0x46f9, 0xa4, 0x63, 0x30, 0x98, 0x31, 0x5a, 0xa2, 0xe5)
#undef DXGI_ID

#endif
