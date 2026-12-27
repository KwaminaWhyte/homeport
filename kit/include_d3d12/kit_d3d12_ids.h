/* The identifiers of Direct3D 12's interfaces by type, for __uuidof and IID_PPV_ARGS. */
#ifndef KIT_D3D12_IDS_H
#define KIT_D3D12_IDS_H
extern "C++" {
template <class T> const IID &kit_uuid_of();
template <class T> void **kit_place_of(T **place) { return reinterpret_cast<void **>(place); }
#define KIT_UUID(name) template <> inline const IID &kit_uuid_of<name>() { return IID_##name; }
KIT_UUID(IUnknown)
KIT_UUID(ID3D10Blob) KIT_UUID(ID3D12Debug) KIT_UUID(ID3D12Debug1) KIT_UUID(ID3D12Debug2) KIT_UUID(ID3D12Debug3)
KIT_UUID(ID3D12Debug4) KIT_UUID(ID3D12Debug5) KIT_UUID(ID3D12Debug6) KIT_UUID(ID3D12DebugDevice1)
KIT_UUID(ID3D12DebugDevice) KIT_UUID(ID3D12DebugDevice2) KIT_UUID(ID3D12DebugCommandQueue)
KIT_UUID(ID3D12DebugCommandQueue1) KIT_UUID(ID3D12DebugCommandList1) KIT_UUID(ID3D12DebugCommandList)
KIT_UUID(ID3D12DebugCommandList2) KIT_UUID(ID3D12DebugCommandList3) KIT_UUID(ID3D12SharingContract)
KIT_UUID(ID3D12ManualWriteTrackingResource) KIT_UUID(ID3D12InfoQueue) KIT_UUID(ID3D12InfoQueue1) KIT_UUID(ID3D12Object)
KIT_UUID(ID3D12DeviceChild) KIT_UUID(ID3D12RootSignature) KIT_UUID(ID3D12RootSignature1)
KIT_UUID(ID3D12RootSignatureDeserializer) KIT_UUID(ID3D12VersionedRootSignatureDeserializer) KIT_UUID(ID3D12Pageable)
KIT_UUID(ID3D12Heap) KIT_UUID(ID3D12Resource) KIT_UUID(ID3D12CommandAllocator) KIT_UUID(ID3D12Fence)
KIT_UUID(ID3D12Fence1) KIT_UUID(ID3D12PipelineState) KIT_UUID(ID3D12PipelineState1) KIT_UUID(ID3D12DescriptorHeap)
KIT_UUID(ID3D12QueryHeap) KIT_UUID(ID3D12CommandSignature) KIT_UUID(ID3D12CommandList)
KIT_UUID(ID3D12GraphicsCommandList) KIT_UUID(ID3D12GraphicsCommandList1) KIT_UUID(ID3D12GraphicsCommandList2)
KIT_UUID(ID3D12CommandQueue) KIT_UUID(ID3D12CommandQueue1) KIT_UUID(ID3D12Device) KIT_UUID(ID3D12PipelineLibrary)
KIT_UUID(ID3D12PipelineLibrary1) KIT_UUID(ID3D12Device1) KIT_UUID(ID3D12Device2) KIT_UUID(ID3D12Device3)
KIT_UUID(ID3D12ProtectedSession) KIT_UUID(ID3D12ProtectedResourceSession) KIT_UUID(ID3D12Device4)
KIT_UUID(ID3D12LifetimeOwner) KIT_UUID(ID3D12SwapChainAssistant) KIT_UUID(ID3D12LifetimeTracker)
KIT_UUID(ID3D12StateObject) KIT_UUID(ID3D12StateObjectProperties) KIT_UUID(ID3D12StateObjectProperties1)
KIT_UUID(ID3D12StateObjectProperties2) KIT_UUID(ID3D12WorkGraphProperties) KIT_UUID(ID3D12WorkGraphProperties1)
KIT_UUID(ID3D12Device5) KIT_UUID(ID3D12DeviceRemovedExtendedDataSettings)
KIT_UUID(ID3D12DeviceRemovedExtendedDataSettings1) KIT_UUID(ID3D12DeviceRemovedExtendedDataSettings2)
KIT_UUID(ID3D12DeviceRemovedExtendedData) KIT_UUID(ID3D12DeviceRemovedExtendedData1)
KIT_UUID(ID3D12DeviceRemovedExtendedData2) KIT_UUID(ID3D12Device6) KIT_UUID(ID3D12ProtectedResourceSession1)
KIT_UUID(ID3D12Device7) KIT_UUID(ID3D12Device8) KIT_UUID(ID3D12Resource1) KIT_UUID(ID3D12Resource2)
KIT_UUID(ID3D12Heap1) KIT_UUID(ID3D12GraphicsCommandList3) KIT_UUID(ID3D12MetaCommand)
KIT_UUID(ID3D12GraphicsCommandList4) KIT_UUID(ID3D12ShaderCacheSession) KIT_UUID(ID3D12Device9)
KIT_UUID(ID3D12Device10) KIT_UUID(ID3D12Device11) KIT_UUID(ID3D12Device12) KIT_UUID(ID3D12Device13)
KIT_UUID(ID3D12Device14) KIT_UUID(ID3D12Device15) KIT_UUID(ID3D12StateObjectDatabase)
KIT_UUID(ID3D12GuidTextureLayoutDevice) KIT_UUID(ID3D12GuidTextureLayoutResource)
KIT_UUID(ID3D12VirtualizationGuestDevice) KIT_UUID(ID3D12Tools) KIT_UUID(ID3D12Tools1) KIT_UUID(ID3D12Tools2)
KIT_UUID(ID3D12RuntimeValidationControl) KIT_UUID(ID3D12PageableTools) KIT_UUID(ID3D12DeviceTools)
KIT_UUID(ID3D12DeviceTools1) KIT_UUID(ID3D12DeviceTools2) KIT_UUID(ID3D12SDKConfiguration)
KIT_UUID(ID3D12SDKConfiguration1) KIT_UUID(ID3D12DeviceFactory) KIT_UUID(ID3D12DeviceConfiguration)
KIT_UUID(ID3D12DeviceConfiguration1) KIT_UUID(ID3D12StateObjectDatabaseFactory) KIT_UUID(ID3D12StateObjectDatabase1)
KIT_UUID(ID3D12StateObjectDatabaseFactory1) KIT_UUID(ID3D12ApplicationIdentity)
KIT_UUID(ID3D12StateObjectDatabaseCapture) KIT_UUID(ID3D12GraphicsCommandList5) KIT_UUID(ID3D12GraphicsCommandList6)
KIT_UUID(ID3D12GraphicsCommandList7) KIT_UUID(ID3D12GraphicsCommandList8) KIT_UUID(ID3D12GraphicsCommandList9)
KIT_UUID(ID3D12GraphicsCommandList10) KIT_UUID(ID3D12GraphicsCommandList11) KIT_UUID(ID3D12Extension)
KIT_UUID(ID3D12DeviceApiExtensions) KIT_UUID(ID3D12DevicePreview) KIT_UUID(ID3D12GraphicsCommandListPreview)
KIT_UUID(ID3D12CommandListFenceBarriers) KIT_UUID(ID3D12CommandListAsyncCommands) KIT_UUID(ID3D12DSRDeviceFactory)
KIT_UUID(ID3D12GBVDiagnostics) KIT_UUID(ID3D12DeviceStatistics)
}
#ifndef __uuidof
#define __uuidof(thing) kit_uuid_of<__typeof__(thing)>()
#endif
#ifndef IID_PPV_ARGS
#define IID_PPV_ARGS(place) __uuidof(**(place)), kit_place_of(place)
#endif
#endif
