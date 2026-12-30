// Written by interfaces64.py.
namespace {
template <> const Interface64 *interface64<ID3D10DeviceChild>();
template <> const Interface64 *interface64<ID3D10Resource>();
template <> const Interface64 *interface64<ID3D10Buffer>();
template <> const Interface64 *interface64<ID3D10Texture1D>();
template <> const Interface64 *interface64<ID3D10Texture2D>();
template <> const Interface64 *interface64<ID3D10Texture3D>();
template <> const Interface64 *interface64<ID3D10View>();
template <> const Interface64 *interface64<ID3D10DepthStencilView>();
template <> const Interface64 *interface64<ID3D10RenderTargetView>();
template <> const Interface64 *interface64<ID3D10ShaderResourceView>();
template <> const Interface64 *interface64<ID3D10ShaderResourceView1>();
template <> const Interface64 *interface64<ID3D10BlendState>();
template <> const Interface64 *interface64<ID3D10BlendState1>();
template <> const Interface64 *interface64<ID3D10DepthStencilState>();
template <> const Interface64 *interface64<ID3D10RasterizerState>();
template <> const Interface64 *interface64<ID3D10SamplerState>();
template <> const Interface64 *interface64<ID3D10InputLayout>();
template <> const Interface64 *interface64<ID3D10VertexShader>();
template <> const Interface64 *interface64<ID3D10GeometryShader>();
template <> const Interface64 *interface64<ID3D10PixelShader>();
template <> const Interface64 *interface64<ID3D10Asynchronous>();
template <> const Interface64 *interface64<ID3D10Query>();
template <> const Interface64 *interface64<ID3D10Predicate>();
template <> const Interface64 *interface64<ID3D10Counter>();
template <> const Interface64 *interface64<ID3D10Multithread>();
template <> const Interface64 *interface64<ID3D10Device>();
template <> const Interface64 *interface64<ID3D10Device1>();
const GUID id64_ID3D10DeviceChild = {0x9b7e4c00, 0x342c, 0x4106, {0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0}};
INTERFACE64(ID3D10DeviceChild, &id64_ID3D10DeviceChild,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10DeviceChild, GetDevice),
    METHOD64(ID3D10DeviceChild, GetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateDataInterface))
const GUID id64_ID3D10Resource = {0x9b7e4c01, 0x342c, 0x4106, {0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0}};
INTERFACE64(ID3D10Resource, &id64_ID3D10Resource,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10DeviceChild, GetDevice),
    METHOD64(ID3D10DeviceChild, GetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D10Resource, GetType), METHOD64(ID3D10Resource, SetEvictionPriority), METHOD64(ID3D10Resource, GetEvictionPriority))
const GUID id64_ID3D10Buffer = {0x9b7e4c02, 0x342c, 0x4106, {0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0}};
INTERFACE64(ID3D10Buffer, &id64_ID3D10Buffer,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10DeviceChild, GetDevice),
    METHOD64(ID3D10DeviceChild, GetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D10Resource, GetType), METHOD64(ID3D10Resource, SetEvictionPriority), METHOD64(ID3D10Resource, GetEvictionPriority),
    METHOD64(ID3D10Buffer, Map), METHOD64(ID3D10Buffer, Unmap), METHOD64(ID3D10Buffer, GetDesc))
const GUID id64_ID3D10Texture1D = {0x9b7e4c03, 0x342c, 0x4106, {0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0}};
INTERFACE64(ID3D10Texture1D, &id64_ID3D10Texture1D,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10DeviceChild, GetDevice),
    METHOD64(ID3D10DeviceChild, GetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D10Resource, GetType), METHOD64(ID3D10Resource, SetEvictionPriority), METHOD64(ID3D10Resource, GetEvictionPriority),
    METHOD64(ID3D10Texture1D, Map), METHOD64(ID3D10Texture1D, Unmap), METHOD64(ID3D10Texture1D, GetDesc))
const GUID id64_ID3D10Texture2D = {0x9b7e4c04, 0x342c, 0x4106, {0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0}};
INTERFACE64(ID3D10Texture2D, &id64_ID3D10Texture2D,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10DeviceChild, GetDevice),
    METHOD64(ID3D10DeviceChild, GetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D10Resource, GetType), METHOD64(ID3D10Resource, SetEvictionPriority), METHOD64(ID3D10Resource, GetEvictionPriority),
    METHOD64(ID3D10Texture2D, Map), METHOD64(ID3D10Texture2D, Unmap), METHOD64(ID3D10Texture2D, GetDesc))
const GUID id64_ID3D10Texture3D = {0x9b7e4c05, 0x342c, 0x4106, {0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0}};
INTERFACE64(ID3D10Texture3D, &id64_ID3D10Texture3D,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10DeviceChild, GetDevice),
    METHOD64(ID3D10DeviceChild, GetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D10Resource, GetType), METHOD64(ID3D10Resource, SetEvictionPriority), METHOD64(ID3D10Resource, GetEvictionPriority),
    METHOD64(ID3D10Texture3D, Map), METHOD64(ID3D10Texture3D, Unmap), METHOD64(ID3D10Texture3D, GetDesc))
const GUID id64_ID3D10View = {0xc902b03f, 0x60a7, 0x49ba, {0x99, 0x36, 0x2a, 0x3a, 0xb3, 0x7a, 0x7e, 0x33}};
INTERFACE64(ID3D10View, &id64_ID3D10View,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10DeviceChild, GetDevice),
    METHOD64(ID3D10DeviceChild, GetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D10View, GetResource))
const GUID id64_ID3D10DepthStencilView = {0x9b7e4c09, 0x342c, 0x4106, {0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0}};
INTERFACE64(ID3D10DepthStencilView, &id64_ID3D10DepthStencilView,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10DeviceChild, GetDevice),
    METHOD64(ID3D10DeviceChild, GetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D10View, GetResource), METHOD64(ID3D10DepthStencilView, GetDesc))
const GUID id64_ID3D10RenderTargetView = {0x9b7e4c08, 0x342c, 0x4106, {0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0}};
INTERFACE64(ID3D10RenderTargetView, &id64_ID3D10RenderTargetView,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10DeviceChild, GetDevice),
    METHOD64(ID3D10DeviceChild, GetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D10View, GetResource), METHOD64(ID3D10RenderTargetView, GetDesc))
const GUID id64_ID3D10ShaderResourceView = {0x9b7e4c07, 0x342c, 0x4106, {0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0}};
INTERFACE64(ID3D10ShaderResourceView, &id64_ID3D10ShaderResourceView,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10DeviceChild, GetDevice),
    METHOD64(ID3D10DeviceChild, GetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D10View, GetResource), METHOD64(ID3D10ShaderResourceView, GetDesc))
const GUID id64_ID3D10ShaderResourceView1 = {0x9b7e4c87, 0x342c, 0x4106, {0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0}};
INTERFACE64(ID3D10ShaderResourceView1, &id64_ID3D10ShaderResourceView1,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10DeviceChild, GetDevice),
    METHOD64(ID3D10DeviceChild, GetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D10View, GetResource), METHOD64(ID3D10ShaderResourceView, GetDesc), METHOD64(ID3D10ShaderResourceView1, GetDesc1))
const GUID id64_ID3D10BlendState = {0xedad8d19, 0x8a35, 0x4d6d, {0x85, 0x66, 0x2e, 0xa2, 0x76, 0xcd, 0xe1, 0x61}};
INTERFACE64(ID3D10BlendState, &id64_ID3D10BlendState,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10DeviceChild, GetDevice),
    METHOD64(ID3D10DeviceChild, GetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D10BlendState, GetDesc))
const GUID id64_ID3D10BlendState1 = {0xedad8d99, 0x8a35, 0x4d6d, {0x85, 0x66, 0x2e, 0xa2, 0x76, 0xcd, 0xe1, 0x61}};
INTERFACE64(ID3D10BlendState1, &id64_ID3D10BlendState1,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10DeviceChild, GetDevice),
    METHOD64(ID3D10DeviceChild, GetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D10BlendState, GetDesc), METHOD64(ID3D10BlendState1, GetDesc1))
const GUID id64_ID3D10DepthStencilState = {0x2b4b1cc8, 0xa4ad, 0x41f8, {0x83, 0x22, 0xca, 0x86, 0xfc, 0x3e, 0xc6, 0x75}};
INTERFACE64(ID3D10DepthStencilState, &id64_ID3D10DepthStencilState,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10DeviceChild, GetDevice),
    METHOD64(ID3D10DeviceChild, GetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D10DepthStencilState, GetDesc))
const GUID id64_ID3D10RasterizerState = {0xa2a07292, 0x89af, 0x4345, {0xbe, 0x2e, 0xc5, 0x3d, 0x9f, 0xbb, 0x6e, 0x9f}};
INTERFACE64(ID3D10RasterizerState, &id64_ID3D10RasterizerState,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10DeviceChild, GetDevice),
    METHOD64(ID3D10DeviceChild, GetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D10RasterizerState, GetDesc))
const GUID id64_ID3D10SamplerState = {0x9b7e4c0c, 0x342c, 0x4106, {0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0}};
INTERFACE64(ID3D10SamplerState, &id64_ID3D10SamplerState,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10DeviceChild, GetDevice),
    METHOD64(ID3D10DeviceChild, GetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D10SamplerState, GetDesc))
const GUID id64_ID3D10InputLayout = {0x9b7e4c0b, 0x342c, 0x4106, {0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0}};
INTERFACE64(ID3D10InputLayout, &id64_ID3D10InputLayout,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10DeviceChild, GetDevice),
    METHOD64(ID3D10DeviceChild, GetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateDataInterface))
const GUID id64_ID3D10VertexShader = {0x9b7e4c0a, 0x342c, 0x4106, {0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0}};
INTERFACE64(ID3D10VertexShader, &id64_ID3D10VertexShader,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10DeviceChild, GetDevice),
    METHOD64(ID3D10DeviceChild, GetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateDataInterface))
const GUID id64_ID3D10GeometryShader = {0x6316be88, 0x54cd, 0x4040, {0xab, 0x44, 0x20, 0x46, 0x1b, 0xc8, 0x1f, 0x68}};
INTERFACE64(ID3D10GeometryShader, &id64_ID3D10GeometryShader,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10DeviceChild, GetDevice),
    METHOD64(ID3D10DeviceChild, GetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateDataInterface))
const GUID id64_ID3D10PixelShader = {0x4968b601, 0x9d00, 0x4cde, {0x83, 0x46, 0x8e, 0x7f, 0x67, 0x58, 0x19, 0xb6}};
INTERFACE64(ID3D10PixelShader, &id64_ID3D10PixelShader,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10DeviceChild, GetDevice),
    METHOD64(ID3D10DeviceChild, GetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateDataInterface))
const GUID id64_ID3D10Asynchronous = {0x9b7e4c0d, 0x342c, 0x4106, {0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0}};
INTERFACE64(ID3D10Asynchronous, &id64_ID3D10Asynchronous,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10DeviceChild, GetDevice),
    METHOD64(ID3D10DeviceChild, GetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D10Asynchronous, Begin), METHOD64(ID3D10Asynchronous, End), METHOD64(ID3D10Asynchronous, GetData), METHOD64(ID3D10Asynchronous, GetDataSize))
const GUID id64_ID3D10Query = {0x9b7e4c0e, 0x342c, 0x4106, {0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0}};
INTERFACE64(ID3D10Query, &id64_ID3D10Query,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10DeviceChild, GetDevice),
    METHOD64(ID3D10DeviceChild, GetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D10Asynchronous, Begin), METHOD64(ID3D10Asynchronous, End), METHOD64(ID3D10Asynchronous, GetData), METHOD64(ID3D10Asynchronous, GetDataSize),
    METHOD64(ID3D10Query, GetDesc))
const GUID id64_ID3D10Predicate = {0x9b7e4c10, 0x342c, 0x4106, {0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0}};
INTERFACE64(ID3D10Predicate, &id64_ID3D10Predicate,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10DeviceChild, GetDevice),
    METHOD64(ID3D10DeviceChild, GetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D10Asynchronous, Begin), METHOD64(ID3D10Asynchronous, End), METHOD64(ID3D10Asynchronous, GetData), METHOD64(ID3D10Asynchronous, GetDataSize),
    METHOD64(ID3D10Query, GetDesc))
const GUID id64_ID3D10Counter = {0x9b7e4c11, 0x342c, 0x4106, {0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0}};
INTERFACE64(ID3D10Counter, &id64_ID3D10Counter,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10DeviceChild, GetDevice),
    METHOD64(ID3D10DeviceChild, GetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateData), METHOD64(ID3D10DeviceChild, SetPrivateDataInterface),
    METHOD64(ID3D10Asynchronous, Begin), METHOD64(ID3D10Asynchronous, End), METHOD64(ID3D10Asynchronous, GetData), METHOD64(ID3D10Asynchronous, GetDataSize),
    METHOD64(ID3D10Counter, GetDesc))
const GUID id64_ID3D10Multithread = {0x9b7e4e00, 0x342c, 0x4106, {0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0}};
INTERFACE64(ID3D10Multithread, &id64_ID3D10Multithread,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10Multithread, Enter),
    METHOD64(ID3D10Multithread, Leave), METHOD64(ID3D10Multithread, SetMultithreadProtected), METHOD64(ID3D10Multithread, GetMultithreadProtected))
const GUID id64_ID3D10Device = {0x9b7e4c0f, 0x342c, 0x4106, {0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0}};
INTERFACE64(ID3D10Device, &id64_ID3D10Device,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10Device, VSSetConstantBuffers),
    METHOD64(ID3D10Device, PSSetShaderResources), METHOD64(ID3D10Device, PSSetShader), METHOD64(ID3D10Device, PSSetSamplers),
    METHOD64(ID3D10Device, VSSetShader), METHOD64(ID3D10Device, DrawIndexed), METHOD64(ID3D10Device, Draw), METHOD64(ID3D10Device, PSSetConstantBuffers),
    METHOD64(ID3D10Device, IASetInputLayout), METHOD64(ID3D10Device, IASetVertexBuffers), METHOD64(ID3D10Device, IASetIndexBuffer),
    METHOD64(ID3D10Device, DrawIndexedInstanced), METHOD64(ID3D10Device, DrawInstanced), METHOD64(ID3D10Device, GSSetConstantBuffers),
    METHOD64(ID3D10Device, GSSetShader), METHOD64(ID3D10Device, IASetPrimitiveTopology), METHOD64(ID3D10Device, VSSetShaderResources),
    METHOD64(ID3D10Device, VSSetSamplers), METHOD64(ID3D10Device, SetPredication), METHOD64(ID3D10Device, GSSetShaderResources),
    METHOD64(ID3D10Device, GSSetSamplers), METHOD64(ID3D10Device, OMSetRenderTargets), METHOD64(ID3D10Device, OMSetBlendState),
    METHOD64(ID3D10Device, OMSetDepthStencilState), METHOD64(ID3D10Device, SOSetTargets), METHOD64(ID3D10Device, DrawAuto), METHOD64(ID3D10Device, RSSetState),
    METHOD64(ID3D10Device, RSSetViewports), METHOD64(ID3D10Device, RSSetScissorRects), METHOD64(ID3D10Device, CopySubresourceRegion),
    METHOD64(ID3D10Device, CopyResource), METHOD64(ID3D10Device, UpdateSubresource), METHOD64(ID3D10Device, ClearRenderTargetView),
    METHOD64(ID3D10Device, ClearDepthStencilView), METHOD64(ID3D10Device, GenerateMips), METHOD64(ID3D10Device, ResolveSubresource),
    METHOD64(ID3D10Device, VSGetConstantBuffers), METHOD64(ID3D10Device, PSGetShaderResources), METHOD64(ID3D10Device, PSGetShader),
    METHOD64(ID3D10Device, PSGetSamplers), METHOD64(ID3D10Device, VSGetShader), METHOD64(ID3D10Device, PSGetConstantBuffers),
    METHOD64(ID3D10Device, IAGetInputLayout), METHOD64(ID3D10Device, IAGetVertexBuffers), METHOD64(ID3D10Device, IAGetIndexBuffer),
    METHOD64(ID3D10Device, GSGetConstantBuffers), METHOD64(ID3D10Device, GSGetShader), METHOD64(ID3D10Device, IAGetPrimitiveTopology),
    METHOD64(ID3D10Device, VSGetShaderResources), METHOD64(ID3D10Device, VSGetSamplers), METHOD64(ID3D10Device, GetPredication),
    METHOD64(ID3D10Device, GSGetShaderResources), METHOD64(ID3D10Device, GSGetSamplers), METHOD64(ID3D10Device, OMGetRenderTargets),
    METHOD64(ID3D10Device, OMGetBlendState), METHOD64(ID3D10Device, OMGetDepthStencilState), METHOD64(ID3D10Device, SOGetTargets),
    METHOD64(ID3D10Device, RSGetState), METHOD64(ID3D10Device, RSGetViewports), METHOD64(ID3D10Device, RSGetScissorRects),
    METHOD64(ID3D10Device, GetDeviceRemovedReason), METHOD64(ID3D10Device, SetExceptionMode), METHOD64(ID3D10Device, GetExceptionMode),
    METHOD64(ID3D10Device, GetPrivateData), METHOD64(ID3D10Device, SetPrivateData), METHOD64(ID3D10Device, SetPrivateDataInterface),
    METHOD64(ID3D10Device, ClearState), METHOD64(ID3D10Device, Flush), METHOD64(ID3D10Device, CreateBuffer), METHOD64(ID3D10Device, CreateTexture1D),
    METHOD64(ID3D10Device, CreateTexture2D), METHOD64(ID3D10Device, CreateTexture3D), METHOD64(ID3D10Device, CreateShaderResourceView),
    METHOD64(ID3D10Device, CreateRenderTargetView), METHOD64(ID3D10Device, CreateDepthStencilView), METHOD64(ID3D10Device, CreateInputLayout),
    METHOD64(ID3D10Device, CreateVertexShader), METHOD64(ID3D10Device, CreateGeometryShader), METHOD64(ID3D10Device, CreateGeometryShaderWithStreamOutput),
    METHOD64(ID3D10Device, CreatePixelShader), METHOD64(ID3D10Device, CreateBlendState), METHOD64(ID3D10Device, CreateDepthStencilState),
    METHOD64(ID3D10Device, CreateRasterizerState), METHOD64(ID3D10Device, CreateSamplerState), METHOD64(ID3D10Device, CreateQuery),
    METHOD64(ID3D10Device, CreatePredicate), METHOD64(ID3D10Device, CreateCounter), METHOD64(ID3D10Device, CheckFormatSupport),
    METHOD64(ID3D10Device, CheckMultisampleQualityLevels), WIDE64(ID3D10Device, KitCheckCounterInfo), METHOD64(ID3D10Device, CheckCounter),
    METHOD64(ID3D10Device, GetCreationFlags), METHOD64(ID3D10Device, OpenSharedResource), METHOD64(ID3D10Device, SetTextFilterSize),
    METHOD64(ID3D10Device, GetTextFilterSize))
const GUID id64_ID3D10Device1 = {0x9b7e4c8f, 0x342c, 0x4106, {0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0}};
INTERFACE64(ID3D10Device1, &id64_ID3D10Device1,
    METHOD64(IUnknown, QueryInterface), METHOD64(IUnknown, AddRef), METHOD64(IUnknown, Release), METHOD64(ID3D10Device, VSSetConstantBuffers),
    METHOD64(ID3D10Device, PSSetShaderResources), METHOD64(ID3D10Device, PSSetShader), METHOD64(ID3D10Device, PSSetSamplers),
    METHOD64(ID3D10Device, VSSetShader), METHOD64(ID3D10Device, DrawIndexed), METHOD64(ID3D10Device, Draw), METHOD64(ID3D10Device, PSSetConstantBuffers),
    METHOD64(ID3D10Device, IASetInputLayout), METHOD64(ID3D10Device, IASetVertexBuffers), METHOD64(ID3D10Device, IASetIndexBuffer),
    METHOD64(ID3D10Device, DrawIndexedInstanced), METHOD64(ID3D10Device, DrawInstanced), METHOD64(ID3D10Device, GSSetConstantBuffers),
    METHOD64(ID3D10Device, GSSetShader), METHOD64(ID3D10Device, IASetPrimitiveTopology), METHOD64(ID3D10Device, VSSetShaderResources),
    METHOD64(ID3D10Device, VSSetSamplers), METHOD64(ID3D10Device, SetPredication), METHOD64(ID3D10Device, GSSetShaderResources),
    METHOD64(ID3D10Device, GSSetSamplers), METHOD64(ID3D10Device, OMSetRenderTargets), METHOD64(ID3D10Device, OMSetBlendState),
    METHOD64(ID3D10Device, OMSetDepthStencilState), METHOD64(ID3D10Device, SOSetTargets), METHOD64(ID3D10Device, DrawAuto), METHOD64(ID3D10Device, RSSetState),
    METHOD64(ID3D10Device, RSSetViewports), METHOD64(ID3D10Device, RSSetScissorRects), METHOD64(ID3D10Device, CopySubresourceRegion),
    METHOD64(ID3D10Device, CopyResource), METHOD64(ID3D10Device, UpdateSubresource), METHOD64(ID3D10Device, ClearRenderTargetView),
    METHOD64(ID3D10Device, ClearDepthStencilView), METHOD64(ID3D10Device, GenerateMips), METHOD64(ID3D10Device, ResolveSubresource),
    METHOD64(ID3D10Device, VSGetConstantBuffers), METHOD64(ID3D10Device, PSGetShaderResources), METHOD64(ID3D10Device, PSGetShader),
    METHOD64(ID3D10Device, PSGetSamplers), METHOD64(ID3D10Device, VSGetShader), METHOD64(ID3D10Device, PSGetConstantBuffers),
    METHOD64(ID3D10Device, IAGetInputLayout), METHOD64(ID3D10Device, IAGetVertexBuffers), METHOD64(ID3D10Device, IAGetIndexBuffer),
    METHOD64(ID3D10Device, GSGetConstantBuffers), METHOD64(ID3D10Device, GSGetShader), METHOD64(ID3D10Device, IAGetPrimitiveTopology),
    METHOD64(ID3D10Device, VSGetShaderResources), METHOD64(ID3D10Device, VSGetSamplers), METHOD64(ID3D10Device, GetPredication),
    METHOD64(ID3D10Device, GSGetShaderResources), METHOD64(ID3D10Device, GSGetSamplers), METHOD64(ID3D10Device, OMGetRenderTargets),
    METHOD64(ID3D10Device, OMGetBlendState), METHOD64(ID3D10Device, OMGetDepthStencilState), METHOD64(ID3D10Device, SOGetTargets),
    METHOD64(ID3D10Device, RSGetState), METHOD64(ID3D10Device, RSGetViewports), METHOD64(ID3D10Device, RSGetScissorRects),
    METHOD64(ID3D10Device, GetDeviceRemovedReason), METHOD64(ID3D10Device, SetExceptionMode), METHOD64(ID3D10Device, GetExceptionMode),
    METHOD64(ID3D10Device, GetPrivateData), METHOD64(ID3D10Device, SetPrivateData), METHOD64(ID3D10Device, SetPrivateDataInterface),
    METHOD64(ID3D10Device, ClearState), METHOD64(ID3D10Device, Flush), METHOD64(ID3D10Device, CreateBuffer), METHOD64(ID3D10Device, CreateTexture1D),
    METHOD64(ID3D10Device, CreateTexture2D), METHOD64(ID3D10Device, CreateTexture3D), METHOD64(ID3D10Device, CreateShaderResourceView),
    METHOD64(ID3D10Device, CreateRenderTargetView), METHOD64(ID3D10Device, CreateDepthStencilView), METHOD64(ID3D10Device, CreateInputLayout),
    METHOD64(ID3D10Device, CreateVertexShader), METHOD64(ID3D10Device, CreateGeometryShader), METHOD64(ID3D10Device, CreateGeometryShaderWithStreamOutput),
    METHOD64(ID3D10Device, CreatePixelShader), METHOD64(ID3D10Device, CreateBlendState), METHOD64(ID3D10Device, CreateDepthStencilState),
    METHOD64(ID3D10Device, CreateRasterizerState), METHOD64(ID3D10Device, CreateSamplerState), METHOD64(ID3D10Device, CreateQuery),
    METHOD64(ID3D10Device, CreatePredicate), METHOD64(ID3D10Device, CreateCounter), METHOD64(ID3D10Device, CheckFormatSupport),
    METHOD64(ID3D10Device, CheckMultisampleQualityLevels), WIDE64(ID3D10Device, KitCheckCounterInfo), METHOD64(ID3D10Device, CheckCounter),
    METHOD64(ID3D10Device, GetCreationFlags), METHOD64(ID3D10Device, OpenSharedResource), METHOD64(ID3D10Device, SetTextFilterSize),
    METHOD64(ID3D10Device, GetTextFilterSize), METHOD64(ID3D10Device1, CreateShaderResourceView1), METHOD64(ID3D10Device1, CreateBlendState1),
    METHOD64(ID3D10Device1, GetFeatureLevel))
void know_interfaces64_d3d10()
{
    static const Interface64 *const all[] = {
        interface64<ID3D10DeviceChild>(),
        interface64<ID3D10Resource>(),
        interface64<ID3D10Buffer>(),
        interface64<ID3D10Texture1D>(),
        interface64<ID3D10Texture2D>(),
        interface64<ID3D10Texture3D>(),
        interface64<ID3D10View>(),
        interface64<ID3D10DepthStencilView>(),
        interface64<ID3D10RenderTargetView>(),
        interface64<ID3D10ShaderResourceView>(),
        interface64<ID3D10ShaderResourceView1>(),
        interface64<ID3D10BlendState>(),
        interface64<ID3D10BlendState1>(),
        interface64<ID3D10DepthStencilState>(),
        interface64<ID3D10RasterizerState>(),
        interface64<ID3D10SamplerState>(),
        interface64<ID3D10InputLayout>(),
        interface64<ID3D10VertexShader>(),
        interface64<ID3D10GeometryShader>(),
        interface64<ID3D10PixelShader>(),
        interface64<ID3D10Asynchronous>(),
        interface64<ID3D10Query>(),
        interface64<ID3D10Predicate>(),
        interface64<ID3D10Counter>(),
        interface64<ID3D10Multithread>(),
        interface64<ID3D10Device>(),
        interface64<ID3D10Device1>(),
    };
    com_interfaces64(all, static_cast<int>(sizeof all / sizeof *all));
}
}
