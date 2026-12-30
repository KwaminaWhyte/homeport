// Written by interfaces64.py.
namespace {
template <> const Interface64 *interface64<ID3D10Blob>();
template <> const Interface64 *interface64<ID3D12Debug>();
template <> const Interface64 *interface64<ID3D12RootSignatureDeserializer>();
template <> const Interface64 *interface64<ID3D12VersionedRootSignatureDeserializer>();
template <> const Interface64 *interface64<ID3D12Object>();
template <> const Interface64 *interface64<ID3D12DeviceChild>();
template <> const Interface64 *interface64<ID3D12Pageable>();
template <> const Interface64 *interface64<ID3D12RootSignature>();
template <> const Interface64 *interface64<ID3D12QueryHeap>();
template <> const Interface64 *interface64<ID3D12CommandSignature>();
template <> const Interface64 *interface64<ID3D12Heap>();
template <> const Interface64 *interface64<ID3D12Resource>();
template <> const Interface64 *interface64<ID3D12CommandAllocator>();
template <> const Interface64 *interface64<ID3D12Fence>();
template <> const Interface64 *interface64<ID3D12PipelineState>();
template <> const Interface64 *interface64<ID3D12DescriptorHeap>();
template <> const Interface64 *interface64<ID3D12CommandList>();
template <> const Interface64 *interface64<ID3D12GraphicsCommandList>();
template <> const Interface64 *interface64<ID3D12CommandQueue>();
template <> const Interface64 *interface64<ID3D12Device>();
template <> const Interface64 *interface64<ID3D12Device1>();
template <> const Interface64 *interface64<ID3D12Device2>();
template <> const Interface64 *interface64<ID3D12Device3>();
template <> const Interface64 *interface64<ID3D12Device4>();
const GUID id64_ID3D10Blob = {0x8ba5fb08, 0x5195, 0x40e2, {0xac, 0x58, 0x0d, 0x98, 0x9c, 0x3a, 0x01, 0x02}};
INTERFACE64(ID3D10Blob, &id64_ID3D10Blob,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10Blob, GetBufferPointer),
    METHOD64(ID3D10Blob, GetBufferSize))
const GUID id64_ID3D12Debug = {0x344488b7, 0x6846, 0x474b, {0xb9, 0x89, 0xf0, 0x27, 0x44, 0x82, 0x45, 0xe0}};
INTERFACE64(ID3D12Debug, &id64_ID3D12Debug,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D12Debug, EnableDebugLayer))
const GUID id64_ID3D12RootSignatureDeserializer = {0x34ab647b, 0x3cc8, 0x46ac, {0x84, 0x1b, 0xc0, 0x96, 0x56, 0x45, 0xc0, 0x46}};
INTERFACE64(ID3D12RootSignatureDeserializer, &id64_ID3D12RootSignatureDeserializer,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release),
    METHOD64(ID3D12RootSignatureDeserializer, GetRootSignatureDesc))
const GUID id64_ID3D12VersionedRootSignatureDeserializer = {0x7f91ce67, 0x090c, 0x4bb7, {0xb7, 0x8e, 0xed, 0x8f, 0xf2, 0xe3, 0x1d, 0xa0}};
INTERFACE64(ID3D12VersionedRootSignatureDeserializer, &id64_ID3D12VersionedRootSignatureDeserializer,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release),
    METHOD64(ID3D12VersionedRootSignatureDeserializer, GetRootSignatureDescAtVersion),
    METHOD64(ID3D12VersionedRootSignatureDeserializer, GetUnconvertedRootSignatureDesc))
const GUID id64_ID3D12Object = {0xc4fec28f, 0x7966, 0x4e95, {0x9f, 0x94, 0xf4, 0x31, 0xcb, 0x56, 0xc3, 0xb8}};
INTERFACE64(ID3D12Object, &id64_ID3D12Object,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D12Object, GetPrivateData),
    METHOD64(ID3D12Object, SetPrivateData), METHOD64(ID3D12Object, SetPrivateDataInterface), METHOD64(ID3D12Object, SetName))
const GUID id64_ID3D12DeviceChild = {0x905db94b, 0xa00c, 0x4140, {0x9d, 0xf5, 0x2b, 0x64, 0xca, 0x9e, 0xa3, 0x57}};
INTERFACE64(ID3D12DeviceChild, &id64_ID3D12DeviceChild,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D12Object, GetPrivateData),
    METHOD64(ID3D12Object, SetPrivateData), METHOD64(ID3D12Object, SetPrivateDataInterface), METHOD64(ID3D12Object, SetName),
    METHOD64(ID3D12DeviceChild, GetDevice))
const GUID id64_ID3D12Pageable = {0x63ee58fb, 0x1268, 0x4835, {0x86, 0xda, 0xf0, 0x08, 0xce, 0x62, 0xf0, 0xd6}};
INTERFACE64(ID3D12Pageable, &id64_ID3D12Pageable,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D12Object, GetPrivateData),
    METHOD64(ID3D12Object, SetPrivateData), METHOD64(ID3D12Object, SetPrivateDataInterface), METHOD64(ID3D12Object, SetName),
    METHOD64(ID3D12DeviceChild, GetDevice))
const GUID id64_ID3D12RootSignature = {0xc54a6b66, 0x72df, 0x4ee8, {0x8b, 0xe5, 0xa9, 0x46, 0xa1, 0x42, 0x92, 0x14}};
INTERFACE64(ID3D12RootSignature, &id64_ID3D12RootSignature,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D12Object, GetPrivateData),
    METHOD64(ID3D12Object, SetPrivateData), METHOD64(ID3D12Object, SetPrivateDataInterface), METHOD64(ID3D12Object, SetName),
    METHOD64(ID3D12DeviceChild, GetDevice))
const GUID id64_ID3D12QueryHeap = {0x0d9658ae, 0xed45, 0x469e, {0xa6, 0x1d, 0x97, 0x0e, 0xc5, 0x83, 0xca, 0xb4}};
INTERFACE64(ID3D12QueryHeap, &id64_ID3D12QueryHeap,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D12Object, GetPrivateData),
    METHOD64(ID3D12Object, SetPrivateData), METHOD64(ID3D12Object, SetPrivateDataInterface), METHOD64(ID3D12Object, SetName),
    METHOD64(ID3D12DeviceChild, GetDevice))
const GUID id64_ID3D12CommandSignature = {0xc36a797c, 0xec80, 0x4f0a, {0x89, 0x85, 0xa7, 0xb2, 0x47, 0x50, 0x82, 0xd1}};
INTERFACE64(ID3D12CommandSignature, &id64_ID3D12CommandSignature,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D12Object, GetPrivateData),
    METHOD64(ID3D12Object, SetPrivateData), METHOD64(ID3D12Object, SetPrivateDataInterface), METHOD64(ID3D12Object, SetName),
    METHOD64(ID3D12DeviceChild, GetDevice))
const GUID id64_ID3D12Heap = {0x6b3b2502, 0x6e51, 0x45b3, {0x90, 0xee, 0x98, 0x84, 0x26, 0x5e, 0x8d, 0xf3}};
INTERFACE64(ID3D12Heap, &id64_ID3D12Heap,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D12Object, GetPrivateData),
    METHOD64(ID3D12Object, SetPrivateData), METHOD64(ID3D12Object, SetPrivateDataInterface), METHOD64(ID3D12Object, SetName),
    METHOD64(ID3D12DeviceChild, GetDevice), METHOD64(ID3D12Heap, GetDesc))
const GUID id64_ID3D12Resource = {0x696442be, 0xa72e, 0x4059, {0xbc, 0x79, 0x5b, 0x5c, 0x98, 0x04, 0x0f, 0xad}};
INTERFACE64(ID3D12Resource, &id64_ID3D12Resource,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D12Object, GetPrivateData),
    METHOD64(ID3D12Object, SetPrivateData), METHOD64(ID3D12Object, SetPrivateDataInterface), METHOD64(ID3D12Object, SetName),
    METHOD64(ID3D12DeviceChild, GetDevice), METHOD64(ID3D12Resource, Map), METHOD64(ID3D12Resource, Unmap), METHOD64(ID3D12Resource, GetDesc),
    METHOD64(ID3D12Resource, GetGPUVirtualAddress), METHOD64(ID3D12Resource, WriteToSubresource), METHOD64(ID3D12Resource, ReadFromSubresource),
    METHOD64(ID3D12Resource, GetHeapProperties))
const GUID id64_ID3D12CommandAllocator = {0x6102dee4, 0xaf59, 0x4b09, {0xb9, 0x99, 0xb4, 0x4d, 0x73, 0xf0, 0x9b, 0x24}};
INTERFACE64(ID3D12CommandAllocator, &id64_ID3D12CommandAllocator,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D12Object, GetPrivateData),
    METHOD64(ID3D12Object, SetPrivateData), METHOD64(ID3D12Object, SetPrivateDataInterface), METHOD64(ID3D12Object, SetName),
    METHOD64(ID3D12DeviceChild, GetDevice), METHOD64(ID3D12CommandAllocator, Reset))
const GUID id64_ID3D12Fence = {0x0a753dcf, 0xc4d8, 0x4b91, {0xad, 0xf6, 0xbe, 0x5a, 0x60, 0xd9, 0x5a, 0x76}};
INTERFACE64(ID3D12Fence, &id64_ID3D12Fence,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D12Object, GetPrivateData),
    METHOD64(ID3D12Object, SetPrivateData), METHOD64(ID3D12Object, SetPrivateDataInterface), METHOD64(ID3D12Object, SetName),
    METHOD64(ID3D12DeviceChild, GetDevice), METHOD64(ID3D12Fence, GetCompletedValue), WIDE64(ID3D12Fence, KitSetEventOnCompletion),
    METHOD64(ID3D12Fence, Signal))
const GUID id64_ID3D12PipelineState = {0x765a30f3, 0xf624, 0x4c6f, {0xa8, 0x28, 0xac, 0xe9, 0x48, 0x62, 0x24, 0x45}};
INTERFACE64(ID3D12PipelineState, &id64_ID3D12PipelineState,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D12Object, GetPrivateData),
    METHOD64(ID3D12Object, SetPrivateData), METHOD64(ID3D12Object, SetPrivateDataInterface), METHOD64(ID3D12Object, SetName),
    METHOD64(ID3D12DeviceChild, GetDevice), METHOD64(ID3D12PipelineState, GetCachedBlob))
const GUID id64_ID3D12DescriptorHeap = {0x8efb471d, 0x616c, 0x4f49, {0x90, 0xf7, 0x12, 0x7b, 0xb7, 0x63, 0xfa, 0x51}};
INTERFACE64(ID3D12DescriptorHeap, &id64_ID3D12DescriptorHeap,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D12Object, GetPrivateData),
    METHOD64(ID3D12Object, SetPrivateData), METHOD64(ID3D12Object, SetPrivateDataInterface), METHOD64(ID3D12Object, SetName),
    METHOD64(ID3D12DeviceChild, GetDevice), METHOD64(ID3D12DescriptorHeap, GetDesc), METHOD64(ID3D12DescriptorHeap, GetCPUDescriptorHandleForHeapStart),
    METHOD64(ID3D12DescriptorHeap, GetGPUDescriptorHandleForHeapStart))
const GUID id64_ID3D12CommandList = {0x7116d91c, 0xe7e4, 0x47ce, {0xb8, 0xc6, 0xec, 0x81, 0x68, 0xf4, 0x37, 0xe5}};
INTERFACE64(ID3D12CommandList, &id64_ID3D12CommandList,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D12Object, GetPrivateData),
    METHOD64(ID3D12Object, SetPrivateData), METHOD64(ID3D12Object, SetPrivateDataInterface), METHOD64(ID3D12Object, SetName),
    METHOD64(ID3D12DeviceChild, GetDevice), METHOD64(ID3D12CommandList, GetType))
const GUID id64_ID3D12GraphicsCommandList = {0x5b160d0f, 0xac1b, 0x4185, {0x8b, 0xa8, 0xb3, 0xae, 0x42, 0xa5, 0xa4, 0x55}};
INTERFACE64(ID3D12GraphicsCommandList, &id64_ID3D12GraphicsCommandList,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D12Object, GetPrivateData),
    METHOD64(ID3D12Object, SetPrivateData), METHOD64(ID3D12Object, SetPrivateDataInterface), METHOD64(ID3D12Object, SetName),
    METHOD64(ID3D12DeviceChild, GetDevice), METHOD64(ID3D12CommandList, GetType), METHOD64(ID3D12GraphicsCommandList, Close),
    METHOD64(ID3D12GraphicsCommandList, Reset), METHOD64(ID3D12GraphicsCommandList, ClearState), METHOD64(ID3D12GraphicsCommandList, DrawInstanced),
    METHOD64(ID3D12GraphicsCommandList, DrawIndexedInstanced), METHOD64(ID3D12GraphicsCommandList, Dispatch),
    METHOD64(ID3D12GraphicsCommandList, CopyBufferRegion), METHOD64(ID3D12GraphicsCommandList, CopyTextureRegion),
    METHOD64(ID3D12GraphicsCommandList, CopyResource), METHOD64(ID3D12GraphicsCommandList, CopyTiles), METHOD64(ID3D12GraphicsCommandList, ResolveSubresource),
    METHOD64(ID3D12GraphicsCommandList, IASetPrimitiveTopology), METHOD64(ID3D12GraphicsCommandList, RSSetViewports),
    METHOD64(ID3D12GraphicsCommandList, RSSetScissorRects), METHOD64(ID3D12GraphicsCommandList, OMSetBlendFactor),
    METHOD64(ID3D12GraphicsCommandList, OMSetStencilRef), METHOD64(ID3D12GraphicsCommandList, SetPipelineState),
    METHOD64(ID3D12GraphicsCommandList, ResourceBarrier), METHOD64(ID3D12GraphicsCommandList, ExecuteBundle),
    METHOD64(ID3D12GraphicsCommandList, SetDescriptorHeaps), METHOD64(ID3D12GraphicsCommandList, SetComputeRootSignature),
    METHOD64(ID3D12GraphicsCommandList, SetGraphicsRootSignature), METHOD64(ID3D12GraphicsCommandList, SetComputeRootDescriptorTable),
    METHOD64(ID3D12GraphicsCommandList, SetGraphicsRootDescriptorTable), METHOD64(ID3D12GraphicsCommandList, SetComputeRoot32BitConstant),
    METHOD64(ID3D12GraphicsCommandList, SetGraphicsRoot32BitConstant), METHOD64(ID3D12GraphicsCommandList, SetComputeRoot32BitConstants),
    METHOD64(ID3D12GraphicsCommandList, SetGraphicsRoot32BitConstants), METHOD64(ID3D12GraphicsCommandList, SetComputeRootConstantBufferView),
    METHOD64(ID3D12GraphicsCommandList, SetGraphicsRootConstantBufferView), METHOD64(ID3D12GraphicsCommandList, SetComputeRootShaderResourceView),
    METHOD64(ID3D12GraphicsCommandList, SetGraphicsRootShaderResourceView), METHOD64(ID3D12GraphicsCommandList, SetComputeRootUnorderedAccessView),
    METHOD64(ID3D12GraphicsCommandList, SetGraphicsRootUnorderedAccessView), METHOD64(ID3D12GraphicsCommandList, IASetIndexBuffer),
    METHOD64(ID3D12GraphicsCommandList, IASetVertexBuffers), METHOD64(ID3D12GraphicsCommandList, SOSetTargets),
    METHOD64(ID3D12GraphicsCommandList, OMSetRenderTargets), METHOD64(ID3D12GraphicsCommandList, ClearDepthStencilView),
    METHOD64(ID3D12GraphicsCommandList, ClearRenderTargetView), METHOD64(ID3D12GraphicsCommandList, ClearUnorderedAccessViewUint),
    METHOD64(ID3D12GraphicsCommandList, ClearUnorderedAccessViewFloat), METHOD64(ID3D12GraphicsCommandList, DiscardResource),
    METHOD64(ID3D12GraphicsCommandList, BeginQuery), METHOD64(ID3D12GraphicsCommandList, EndQuery), METHOD64(ID3D12GraphicsCommandList, ResolveQueryData),
    METHOD64(ID3D12GraphicsCommandList, SetPredication), METHOD64(ID3D12GraphicsCommandList, SetMarker), METHOD64(ID3D12GraphicsCommandList, BeginEvent),
    METHOD64(ID3D12GraphicsCommandList, EndEvent), METHOD64(ID3D12GraphicsCommandList, ExecuteIndirect))
const GUID id64_ID3D12CommandQueue = {0x0ec870a6, 0x5d7e, 0x4c22, {0x8c, 0xfc, 0x5b, 0xaa, 0xe0, 0x76, 0x16, 0xed}};
INTERFACE64(ID3D12CommandQueue, &id64_ID3D12CommandQueue,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D12Object, GetPrivateData),
    METHOD64(ID3D12Object, SetPrivateData), METHOD64(ID3D12Object, SetPrivateDataInterface), METHOD64(ID3D12Object, SetName),
    METHOD64(ID3D12DeviceChild, GetDevice), METHOD64(ID3D12CommandQueue, UpdateTileMappings), METHOD64(ID3D12CommandQueue, CopyTileMappings),
    METHOD64(ID3D12CommandQueue, ExecuteCommandLists), METHOD64(ID3D12CommandQueue, SetMarker), METHOD64(ID3D12CommandQueue, BeginEvent),
    METHOD64(ID3D12CommandQueue, EndEvent), WIDE64(ID3D12CommandQueue, KitSignal), METHOD64(ID3D12CommandQueue, Wait),
    METHOD64(ID3D12CommandQueue, GetTimestampFrequency), METHOD64(ID3D12CommandQueue, GetClockCalibration), METHOD64(ID3D12CommandQueue, GetDesc))
const GUID id64_ID3D12Device = {0x189819f1, 0x1db6, 0x4b57, {0xbe, 0x54, 0x18, 0x21, 0x33, 0x9b, 0x85, 0xf7}};
INTERFACE64(ID3D12Device, &id64_ID3D12Device,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D12Object, GetPrivateData),
    METHOD64(ID3D12Object, SetPrivateData), METHOD64(ID3D12Object, SetPrivateDataInterface), METHOD64(ID3D12Object, SetName),
    METHOD64(ID3D12Device, GetNodeCount), METHOD64(ID3D12Device, CreateCommandQueue), METHOD64(ID3D12Device, CreateCommandAllocator),
    METHOD64(ID3D12Device, CreateGraphicsPipelineState), METHOD64(ID3D12Device, CreateComputePipelineState), METHOD64(ID3D12Device, CreateCommandList),
    METHOD64(ID3D12Device, CheckFeatureSupport), METHOD64(ID3D12Device, CreateDescriptorHeap), METHOD64(ID3D12Device, GetDescriptorHandleIncrementSize),
    METHOD64(ID3D12Device, CreateRootSignature), METHOD64(ID3D12Device, CreateConstantBufferView), METHOD64(ID3D12Device, CreateShaderResourceView),
    METHOD64(ID3D12Device, CreateUnorderedAccessView), METHOD64(ID3D12Device, CreateRenderTargetView), METHOD64(ID3D12Device, CreateDepthStencilView),
    METHOD64(ID3D12Device, CreateSampler), METHOD64(ID3D12Device, CopyDescriptors), METHOD64(ID3D12Device, CopyDescriptorsSimple),
    METHOD64(ID3D12Device, GetResourceAllocationInfo), METHOD64(ID3D12Device, GetCustomHeapProperties), METHOD64(ID3D12Device, CreateCommittedResource),
    METHOD64(ID3D12Device, CreateHeap), METHOD64(ID3D12Device, CreatePlacedResource), METHOD64(ID3D12Device, CreateReservedResource),
    METHOD64(ID3D12Device, CreateSharedHandle), METHOD64(ID3D12Device, OpenSharedHandle), METHOD64(ID3D12Device, OpenSharedHandleByName),
    METHOD64(ID3D12Device, MakeResident), METHOD64(ID3D12Device, Evict), METHOD64(ID3D12Device, CreateFence), METHOD64(ID3D12Device, GetDeviceRemovedReason),
    METHOD64(ID3D12Device, GetCopyableFootprints), METHOD64(ID3D12Device, CreateQueryHeap), METHOD64(ID3D12Device, SetStablePowerState),
    METHOD64(ID3D12Device, CreateCommandSignature), METHOD64(ID3D12Device, GetResourceTiling), METHOD64(ID3D12Device, GetAdapterLuid))
const GUID id64_ID3D12Device1 = {0x77acce80, 0x638e, 0x4e65, {0x88, 0x95, 0xc1, 0xf2, 0x33, 0x86, 0x86, 0x3e}};
INTERFACE64(ID3D12Device1, &id64_ID3D12Device1,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D12Object, GetPrivateData),
    METHOD64(ID3D12Object, SetPrivateData), METHOD64(ID3D12Object, SetPrivateDataInterface), METHOD64(ID3D12Object, SetName),
    METHOD64(ID3D12Device, GetNodeCount), METHOD64(ID3D12Device, CreateCommandQueue), METHOD64(ID3D12Device, CreateCommandAllocator),
    METHOD64(ID3D12Device, CreateGraphicsPipelineState), METHOD64(ID3D12Device, CreateComputePipelineState), METHOD64(ID3D12Device, CreateCommandList),
    METHOD64(ID3D12Device, CheckFeatureSupport), METHOD64(ID3D12Device, CreateDescriptorHeap), METHOD64(ID3D12Device, GetDescriptorHandleIncrementSize),
    METHOD64(ID3D12Device, CreateRootSignature), METHOD64(ID3D12Device, CreateConstantBufferView), METHOD64(ID3D12Device, CreateShaderResourceView),
    METHOD64(ID3D12Device, CreateUnorderedAccessView), METHOD64(ID3D12Device, CreateRenderTargetView), METHOD64(ID3D12Device, CreateDepthStencilView),
    METHOD64(ID3D12Device, CreateSampler), METHOD64(ID3D12Device, CopyDescriptors), METHOD64(ID3D12Device, CopyDescriptorsSimple),
    METHOD64(ID3D12Device, GetResourceAllocationInfo), METHOD64(ID3D12Device, GetCustomHeapProperties), METHOD64(ID3D12Device, CreateCommittedResource),
    METHOD64(ID3D12Device, CreateHeap), METHOD64(ID3D12Device, CreatePlacedResource), METHOD64(ID3D12Device, CreateReservedResource),
    METHOD64(ID3D12Device, CreateSharedHandle), METHOD64(ID3D12Device, OpenSharedHandle), METHOD64(ID3D12Device, OpenSharedHandleByName),
    METHOD64(ID3D12Device, MakeResident), METHOD64(ID3D12Device, Evict), METHOD64(ID3D12Device, CreateFence), METHOD64(ID3D12Device, GetDeviceRemovedReason),
    METHOD64(ID3D12Device, GetCopyableFootprints), METHOD64(ID3D12Device, CreateQueryHeap), METHOD64(ID3D12Device, SetStablePowerState),
    METHOD64(ID3D12Device, CreateCommandSignature), METHOD64(ID3D12Device, GetResourceTiling), METHOD64(ID3D12Device, GetAdapterLuid),
    METHOD64(ID3D12Device1, CreatePipelineLibrary), WIDE64(ID3D12Device1, KitSetEventOnMultipleFenceCompletion), METHOD64(ID3D12Device1, SetResidencyPriority))
const GUID id64_ID3D12Device2 = {0x30baa41e, 0xb15b, 0x475c, {0xa0, 0xbb, 0x1a, 0xf5, 0xc5, 0xb6, 0x43, 0x28}};
INTERFACE64(ID3D12Device2, &id64_ID3D12Device2,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D12Object, GetPrivateData),
    METHOD64(ID3D12Object, SetPrivateData), METHOD64(ID3D12Object, SetPrivateDataInterface), METHOD64(ID3D12Object, SetName),
    METHOD64(ID3D12Device, GetNodeCount), METHOD64(ID3D12Device, CreateCommandQueue), METHOD64(ID3D12Device, CreateCommandAllocator),
    METHOD64(ID3D12Device, CreateGraphicsPipelineState), METHOD64(ID3D12Device, CreateComputePipelineState), METHOD64(ID3D12Device, CreateCommandList),
    METHOD64(ID3D12Device, CheckFeatureSupport), METHOD64(ID3D12Device, CreateDescriptorHeap), METHOD64(ID3D12Device, GetDescriptorHandleIncrementSize),
    METHOD64(ID3D12Device, CreateRootSignature), METHOD64(ID3D12Device, CreateConstantBufferView), METHOD64(ID3D12Device, CreateShaderResourceView),
    METHOD64(ID3D12Device, CreateUnorderedAccessView), METHOD64(ID3D12Device, CreateRenderTargetView), METHOD64(ID3D12Device, CreateDepthStencilView),
    METHOD64(ID3D12Device, CreateSampler), METHOD64(ID3D12Device, CopyDescriptors), METHOD64(ID3D12Device, CopyDescriptorsSimple),
    METHOD64(ID3D12Device, GetResourceAllocationInfo), METHOD64(ID3D12Device, GetCustomHeapProperties), METHOD64(ID3D12Device, CreateCommittedResource),
    METHOD64(ID3D12Device, CreateHeap), METHOD64(ID3D12Device, CreatePlacedResource), METHOD64(ID3D12Device, CreateReservedResource),
    METHOD64(ID3D12Device, CreateSharedHandle), METHOD64(ID3D12Device, OpenSharedHandle), METHOD64(ID3D12Device, OpenSharedHandleByName),
    METHOD64(ID3D12Device, MakeResident), METHOD64(ID3D12Device, Evict), METHOD64(ID3D12Device, CreateFence), METHOD64(ID3D12Device, GetDeviceRemovedReason),
    METHOD64(ID3D12Device, GetCopyableFootprints), METHOD64(ID3D12Device, CreateQueryHeap), METHOD64(ID3D12Device, SetStablePowerState),
    METHOD64(ID3D12Device, CreateCommandSignature), METHOD64(ID3D12Device, GetResourceTiling), METHOD64(ID3D12Device, GetAdapterLuid),
    METHOD64(ID3D12Device1, CreatePipelineLibrary), WIDE64(ID3D12Device1, KitSetEventOnMultipleFenceCompletion), METHOD64(ID3D12Device1, SetResidencyPriority),
    METHOD64(ID3D12Device2, CreatePipelineState))
const GUID id64_ID3D12Device3 = {0x81dadc15, 0x2bad, 0x4392, {0x93, 0xc5, 0x10, 0x13, 0x45, 0xc4, 0xaa, 0x98}};
INTERFACE64(ID3D12Device3, &id64_ID3D12Device3,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D12Object, GetPrivateData),
    METHOD64(ID3D12Object, SetPrivateData), METHOD64(ID3D12Object, SetPrivateDataInterface), METHOD64(ID3D12Object, SetName),
    METHOD64(ID3D12Device, GetNodeCount), METHOD64(ID3D12Device, CreateCommandQueue), METHOD64(ID3D12Device, CreateCommandAllocator),
    METHOD64(ID3D12Device, CreateGraphicsPipelineState), METHOD64(ID3D12Device, CreateComputePipelineState), METHOD64(ID3D12Device, CreateCommandList),
    METHOD64(ID3D12Device, CheckFeatureSupport), METHOD64(ID3D12Device, CreateDescriptorHeap), METHOD64(ID3D12Device, GetDescriptorHandleIncrementSize),
    METHOD64(ID3D12Device, CreateRootSignature), METHOD64(ID3D12Device, CreateConstantBufferView), METHOD64(ID3D12Device, CreateShaderResourceView),
    METHOD64(ID3D12Device, CreateUnorderedAccessView), METHOD64(ID3D12Device, CreateRenderTargetView), METHOD64(ID3D12Device, CreateDepthStencilView),
    METHOD64(ID3D12Device, CreateSampler), METHOD64(ID3D12Device, CopyDescriptors), METHOD64(ID3D12Device, CopyDescriptorsSimple),
    METHOD64(ID3D12Device, GetResourceAllocationInfo), METHOD64(ID3D12Device, GetCustomHeapProperties), METHOD64(ID3D12Device, CreateCommittedResource),
    METHOD64(ID3D12Device, CreateHeap), METHOD64(ID3D12Device, CreatePlacedResource), METHOD64(ID3D12Device, CreateReservedResource),
    METHOD64(ID3D12Device, CreateSharedHandle), METHOD64(ID3D12Device, OpenSharedHandle), METHOD64(ID3D12Device, OpenSharedHandleByName),
    METHOD64(ID3D12Device, MakeResident), METHOD64(ID3D12Device, Evict), METHOD64(ID3D12Device, CreateFence), METHOD64(ID3D12Device, GetDeviceRemovedReason),
    METHOD64(ID3D12Device, GetCopyableFootprints), METHOD64(ID3D12Device, CreateQueryHeap), METHOD64(ID3D12Device, SetStablePowerState),
    METHOD64(ID3D12Device, CreateCommandSignature), METHOD64(ID3D12Device, GetResourceTiling), METHOD64(ID3D12Device, GetAdapterLuid),
    METHOD64(ID3D12Device1, CreatePipelineLibrary), WIDE64(ID3D12Device1, KitSetEventOnMultipleFenceCompletion), METHOD64(ID3D12Device1, SetResidencyPriority),
    METHOD64(ID3D12Device2, CreatePipelineState), METHOD64(ID3D12Device3, OpenExistingHeapFromAddress),
    METHOD64(ID3D12Device3, OpenExistingHeapFromFileMapping), METHOD64(ID3D12Device3, EnqueueMakeResident))
const GUID id64_ID3D12Device4 = {0xe865df17, 0xa9ee, 0x46f9, {0xa4, 0x63, 0x30, 0x98, 0x31, 0x5a, 0xa2, 0xe5}};
INTERFACE64(ID3D12Device4, &id64_ID3D12Device4,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D12Object, GetPrivateData),
    METHOD64(ID3D12Object, SetPrivateData), METHOD64(ID3D12Object, SetPrivateDataInterface), METHOD64(ID3D12Object, SetName),
    METHOD64(ID3D12Device, GetNodeCount), METHOD64(ID3D12Device, CreateCommandQueue), METHOD64(ID3D12Device, CreateCommandAllocator),
    METHOD64(ID3D12Device, CreateGraphicsPipelineState), METHOD64(ID3D12Device, CreateComputePipelineState), METHOD64(ID3D12Device, CreateCommandList),
    METHOD64(ID3D12Device, CheckFeatureSupport), METHOD64(ID3D12Device, CreateDescriptorHeap), METHOD64(ID3D12Device, GetDescriptorHandleIncrementSize),
    METHOD64(ID3D12Device, CreateRootSignature), METHOD64(ID3D12Device, CreateConstantBufferView), METHOD64(ID3D12Device, CreateShaderResourceView),
    METHOD64(ID3D12Device, CreateUnorderedAccessView), METHOD64(ID3D12Device, CreateRenderTargetView), METHOD64(ID3D12Device, CreateDepthStencilView),
    METHOD64(ID3D12Device, CreateSampler), METHOD64(ID3D12Device, CopyDescriptors), METHOD64(ID3D12Device, CopyDescriptorsSimple),
    METHOD64(ID3D12Device, GetResourceAllocationInfo), METHOD64(ID3D12Device, GetCustomHeapProperties), METHOD64(ID3D12Device, CreateCommittedResource),
    METHOD64(ID3D12Device, CreateHeap), METHOD64(ID3D12Device, CreatePlacedResource), METHOD64(ID3D12Device, CreateReservedResource),
    METHOD64(ID3D12Device, CreateSharedHandle), METHOD64(ID3D12Device, OpenSharedHandle), METHOD64(ID3D12Device, OpenSharedHandleByName),
    METHOD64(ID3D12Device, MakeResident), METHOD64(ID3D12Device, Evict), METHOD64(ID3D12Device, CreateFence), METHOD64(ID3D12Device, GetDeviceRemovedReason),
    METHOD64(ID3D12Device, GetCopyableFootprints), METHOD64(ID3D12Device, CreateQueryHeap), METHOD64(ID3D12Device, SetStablePowerState),
    METHOD64(ID3D12Device, CreateCommandSignature), METHOD64(ID3D12Device, GetResourceTiling), METHOD64(ID3D12Device, GetAdapterLuid),
    METHOD64(ID3D12Device1, CreatePipelineLibrary), WIDE64(ID3D12Device1, KitSetEventOnMultipleFenceCompletion), METHOD64(ID3D12Device1, SetResidencyPriority),
    METHOD64(ID3D12Device2, CreatePipelineState), METHOD64(ID3D12Device3, OpenExistingHeapFromAddress),
    METHOD64(ID3D12Device3, OpenExistingHeapFromFileMapping), METHOD64(ID3D12Device3, EnqueueMakeResident), METHOD64(ID3D12Device4, CreateCommandList1),
    METHOD64(ID3D12Device4, CreateProtectedResourceSession), METHOD64(ID3D12Device4, CreateCommittedResource1), METHOD64(ID3D12Device4, CreateHeap1),
    METHOD64(ID3D12Device4, CreateReservedResource1), METHOD64(ID3D12Device4, GetResourceAllocationInfo1))
void know_interfaces64_d3d12()
{
    static const Interface64 *const all[] = {
        interface64<ID3D10Blob>(),
        interface64<ID3D12Debug>(),
        interface64<ID3D12RootSignatureDeserializer>(),
        interface64<ID3D12VersionedRootSignatureDeserializer>(),
        interface64<ID3D12Object>(),
        interface64<ID3D12DeviceChild>(),
        interface64<ID3D12Pageable>(),
        interface64<ID3D12RootSignature>(),
        interface64<ID3D12QueryHeap>(),
        interface64<ID3D12CommandSignature>(),
        interface64<ID3D12Heap>(),
        interface64<ID3D12Resource>(),
        interface64<ID3D12CommandAllocator>(),
        interface64<ID3D12Fence>(),
        interface64<ID3D12PipelineState>(),
        interface64<ID3D12DescriptorHeap>(),
        interface64<ID3D12CommandList>(),
        interface64<ID3D12GraphicsCommandList>(),
        interface64<ID3D12CommandQueue>(),
        interface64<ID3D12Device>(),
        interface64<ID3D12Device1>(),
        interface64<ID3D12Device2>(),
        interface64<ID3D12Device3>(),
        interface64<ID3D12Device4>(),
    };
    com_interfaces64(all, static_cast<int>(sizeof all / sizeof *all));
}
}
