/* The converter's bridge has its own copy of the structures with pointers, for games without the fetched headers. They must
 * be Microsoft's on the kit's side; the 32-bit side is measured by its own checks and by tests/windows/d3d12.cpp. */
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_2.h>
#include "../../../convert/bridge/d3d12_layouts.h"

using namespace d3d12_layouts;
#define SAME(T, U) static_assert(sizeof(T<uint64_t>) == sizeof(U) && alignof(T<uint64_t>) == alignof(U))
#define AT(T, member, U, theirs) static_assert(offsetof(T<uint64_t>, member) == offsetof(U, theirs))

SAME(Code, D3D12_SHADER_BYTECODE);
SAME(Range, D3D12_RANGE);
SAME(FeatureLevels, D3D12_FEATURE_DATA_FEATURE_LEVELS);
SAME(DiscardRegion, D3D12_DISCARD_REGION);
SAME(PresentParameters, DXGI_PRESENT_PARAMETERS);
SAME(Barrier, D3D12_RESOURCE_BARRIER);
AT(Barrier, transition.resource, D3D12_RESOURCE_BARRIER, Transition.pResource);
AT(Barrier, transition.after, D3D12_RESOURCE_BARRIER, Transition.StateAfter);
AT(Barrier, aliasing.after, D3D12_RESOURCE_BARRIER, Aliasing.pResourceAfter);
SAME(CopyLocation, D3D12_TEXTURE_COPY_LOCATION);
AT(CopyLocation, type, D3D12_TEXTURE_COPY_LOCATION, Type);
AT(CopyLocation, footprint.pitch, D3D12_TEXTURE_COPY_LOCATION, PlacedFootprint.Footprint.RowPitch);
SAME(ViewInstancing, D3D12_VIEW_INSTANCING_DESC);
SAME(InputElement, D3D12_INPUT_ELEMENT_DESC);
AT(InputElement, step, D3D12_INPUT_ELEMENT_DESC, InstanceDataStepRate);
SAME(GraphicsPipeline, D3D12_GRAPHICS_PIPELINE_STATE_DESC);
AT(GraphicsPipeline, geometry, D3D12_GRAPHICS_PIPELINE_STATE_DESC, GS);
AT(GraphicsPipeline, stream_output.raster_stream, D3D12_GRAPHICS_PIPELINE_STATE_DESC, StreamOutput.RasterizedStream);
AT(GraphicsPipeline, blend, D3D12_GRAPHICS_PIPELINE_STATE_DESC, BlendState);
AT(GraphicsPipeline, sample_mask, D3D12_GRAPHICS_PIPELINE_STATE_DESC, SampleMask);
AT(GraphicsPipeline, rasterizer, D3D12_GRAPHICS_PIPELINE_STATE_DESC, RasterizerState);
AT(GraphicsPipeline, depth_stencil, D3D12_GRAPHICS_PIPELINE_STATE_DESC, DepthStencilState);
AT(GraphicsPipeline, input, D3D12_GRAPHICS_PIPELINE_STATE_DESC, InputLayout);
AT(GraphicsPipeline, strip_cut, D3D12_GRAPHICS_PIPELINE_STATE_DESC, IBStripCutValue);
AT(GraphicsPipeline, target_formats, D3D12_GRAPHICS_PIPELINE_STATE_DESC, RTVFormats);
AT(GraphicsPipeline, samples, D3D12_GRAPHICS_PIPELINE_STATE_DESC, SampleDesc);
AT(GraphicsPipeline, cached, D3D12_GRAPHICS_PIPELINE_STATE_DESC, CachedPSO);
SAME(ComputePipeline, D3D12_COMPUTE_PIPELINE_STATE_DESC);
AT(ComputePipeline, cached, D3D12_COMPUTE_PIPELINE_STATE_DESC, CachedPSO);
SAME(RootParameter, D3D12_ROOT_PARAMETER);
SAME(RootParameter, D3D12_ROOT_PARAMETER1);
AT(RootParameter, table.ranges, D3D12_ROOT_PARAMETER, DescriptorTable.pDescriptorRanges);
AT(RootParameter, visibility, D3D12_ROOT_PARAMETER, ShaderVisibility);
SAME(RootSignature, D3D12_ROOT_SIGNATURE_DESC);
AT(RootSignature, samplers, D3D12_ROOT_SIGNATURE_DESC, pStaticSamplers);
SAME(VersionedRootSignature, D3D12_VERSIONED_ROOT_SIGNATURE_DESC);
AT(VersionedRootSignature, desc.flags, D3D12_VERSIONED_ROOT_SIGNATURE_DESC, Desc_1_1.Flags);
