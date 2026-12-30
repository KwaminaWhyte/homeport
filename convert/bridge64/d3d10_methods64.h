// The interfaces of Direct3D 10 and 10.1 as Microsoft documents them, as far as the bridge for 64-bit programs needs them: see
// d3d11_methods64.h. There is no context: the device draws, and buffers and textures are mapped by themselves. The bridge
// answers KitCheckCounterInfo, which DXVK leaves empty.
#ifndef CONVERT_D3D10_METHODS64_H
#define CONVERT_D3D10_METHODS64_H

#include "dxgi_methods64.h"

struct ID3D10Device;

struct ID3D10DeviceChild : IUnknown {
    STDMETHOD_(void, GetDevice)(ID3D10Device **device) PURE;
    STDMETHOD(GetPrivateData)(REFGUID name, UINT *size, void *data) PURE;
    STDMETHOD(SetPrivateData)(REFGUID name, UINT size, const void *data) PURE;
    STDMETHOD(SetPrivateDataInterface)(REFGUID name, const IUnknown *data) PURE;
};
struct ID3D10Resource : ID3D10DeviceChild {
    STDMETHOD_(void, GetType)(UINT *dimension) PURE;
    STDMETHOD_(void, SetEvictionPriority)(UINT priority) PURE;
    STDMETHOD_(UINT, GetEvictionPriority)() PURE;
};
struct ID3D10Buffer : ID3D10Resource {
    STDMETHOD(Map)(UINT how, UINT flags, void **data) PURE;
    STDMETHOD_(void, Unmap)() PURE;
    STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE;
};
struct ID3D10Texture1D : ID3D10Resource {
    STDMETHOD(Map)(UINT part, UINT how, UINT flags, void **data) PURE;
    STDMETHOD_(void, Unmap)(UINT part) PURE;
    STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE;
};
struct ID3D10Texture2D : ID3D10Resource {
    STDMETHOD(Map)(UINT part, UINT how, UINT flags, Struct11 *mapped) PURE;
    STDMETHOD_(void, Unmap)(UINT part) PURE;
    STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE;
};
struct ID3D10Texture3D : ID3D10Resource {
    STDMETHOD(Map)(UINT part, UINT how, UINT flags, Struct11 *mapped) PURE;
    STDMETHOD_(void, Unmap)(UINT part) PURE;
    STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE;
};
struct ID3D10View : ID3D10DeviceChild { STDMETHOD_(void, GetResource)(ID3D10Resource **resource) PURE; };
struct ID3D10DepthStencilView : ID3D10View { STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE; };
struct ID3D10RenderTargetView : ID3D10View { STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE; };
struct ID3D10ShaderResourceView : ID3D10View { STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE; };
struct ID3D10ShaderResourceView1 : ID3D10ShaderResourceView { STDMETHOD_(void, GetDesc1)(Struct11 *desc) PURE; };
struct ID3D10BlendState : ID3D10DeviceChild { STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE; };
struct ID3D10BlendState1 : ID3D10BlendState { STDMETHOD_(void, GetDesc1)(Struct11 *desc) PURE; };
struct ID3D10DepthStencilState : ID3D10DeviceChild { STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE; };
struct ID3D10RasterizerState : ID3D10DeviceChild { STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE; };
struct ID3D10SamplerState : ID3D10DeviceChild { STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE; };
struct ID3D10InputLayout : ID3D10DeviceChild {};
struct ID3D10VertexShader : ID3D10DeviceChild {};
struct ID3D10GeometryShader : ID3D10DeviceChild {};
struct ID3D10PixelShader : ID3D10DeviceChild {};
struct ID3D10Asynchronous : ID3D10DeviceChild {
    STDMETHOD_(void, Begin)() PURE;
    STDMETHOD_(void, End)() PURE;
    STDMETHOD(GetData)(void *data, UINT size, UINT flags) PURE;
    STDMETHOD_(UINT, GetDataSize)() PURE;
};
struct ID3D10Query : ID3D10Asynchronous { STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE; };
struct ID3D10Predicate : ID3D10Query {};
struct ID3D10Counter : ID3D10Asynchronous { STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE; };
struct ID3D10Multithread : IUnknown {
    STDMETHOD_(void, Enter)() PURE;
    STDMETHOD_(void, Leave)() PURE;
    STDMETHOD_(BOOL, SetMultithreadProtected)(BOOL on) PURE;
    STDMETHOD_(BOOL, GetMultithreadProtected)() PURE;
};

struct ID3D10Device : IUnknown {
    STDMETHOD_(void, VSSetConstantBuffers)(UINT start, UINT count, ID3D10Buffer *const *buffers) PURE;
    STDMETHOD_(void, PSSetShaderResources)(UINT start, UINT count, ID3D10ShaderResourceView *const *views) PURE;
    STDMETHOD_(void, PSSetShader)(ID3D10PixelShader *shader) PURE;
    STDMETHOD_(void, PSSetSamplers)(UINT start, UINT count, ID3D10SamplerState *const *samplers) PURE;
    STDMETHOD_(void, VSSetShader)(ID3D10VertexShader *shader) PURE;
    STDMETHOD_(void, DrawIndexed)(UINT count, UINT start, INT base) PURE;
    STDMETHOD_(void, Draw)(UINT count, UINT start) PURE;
    STDMETHOD_(void, PSSetConstantBuffers)(UINT start, UINT count, ID3D10Buffer *const *buffers) PURE;
    STDMETHOD_(void, IASetInputLayout)(ID3D10InputLayout *layout) PURE;
    STDMETHOD_(void, IASetVertexBuffers)(UINT start, UINT count, ID3D10Buffer *const *buffers, const UINT *strides, const UINT *offsets) PURE;
    STDMETHOD_(void, IASetIndexBuffer)(ID3D10Buffer *buffer, UINT format, UINT offset) PURE;
    STDMETHOD_(void, DrawIndexedInstanced)(UINT count, UINT instances, UINT start, INT base, UINT first) PURE;
    STDMETHOD_(void, DrawInstanced)(UINT count, UINT instances, UINT start, UINT first) PURE;
    STDMETHOD_(void, GSSetConstantBuffers)(UINT start, UINT count, ID3D10Buffer *const *buffers) PURE;
    STDMETHOD_(void, GSSetShader)(ID3D10GeometryShader *shader) PURE;
    STDMETHOD_(void, IASetPrimitiveTopology)(UINT topology) PURE;
    STDMETHOD_(void, VSSetShaderResources)(UINT start, UINT count, ID3D10ShaderResourceView *const *views) PURE;
    STDMETHOD_(void, VSSetSamplers)(UINT start, UINT count, ID3D10SamplerState *const *samplers) PURE;
    STDMETHOD_(void, SetPredication)(ID3D10Predicate *predicate, BOOL value) PURE;
    STDMETHOD_(void, GSSetShaderResources)(UINT start, UINT count, ID3D10ShaderResourceView *const *views) PURE;
    STDMETHOD_(void, GSSetSamplers)(UINT start, UINT count, ID3D10SamplerState *const *samplers) PURE;
    STDMETHOD_(void, OMSetRenderTargets)(UINT count, ID3D10RenderTargetView *const *targets, ID3D10DepthStencilView *depth) PURE;
    STDMETHOD_(void, OMSetBlendState)(ID3D10BlendState *state, const FLOAT *factor, UINT mask) PURE;
    STDMETHOD_(void, OMSetDepthStencilState)(ID3D10DepthStencilState *state, UINT reference) PURE;
    STDMETHOD_(void, SOSetTargets)(UINT count, ID3D10Buffer *const *targets, const UINT *offsets) PURE;
    STDMETHOD_(void, DrawAuto)() PURE;
    STDMETHOD_(void, RSSetState)(ID3D10RasterizerState *state) PURE;
    STDMETHOD_(void, RSSetViewports)(UINT count, const Struct11 *viewports) PURE;
    STDMETHOD_(void, RSSetScissorRects)(UINT count, const RECT *rects) PURE;
    STDMETHOD_(void, CopySubresourceRegion)(ID3D10Resource *to, UINT part, UINT x, UINT y, UINT z, ID3D10Resource *from, UINT from_part, const Struct11 *box) PURE;
    STDMETHOD_(void, CopyResource)(ID3D10Resource *to, ID3D10Resource *from) PURE;
    STDMETHOD_(void, UpdateSubresource)(ID3D10Resource *to, UINT part, const Struct11 *box, const void *data, UINT row, UINT slice) PURE;
    STDMETHOD_(void, ClearRenderTargetView)(ID3D10RenderTargetView *view, const FLOAT *color) PURE;
    STDMETHOD_(void, ClearDepthStencilView)(ID3D10DepthStencilView *view, UINT flags, FLOAT depth, UINT8 stencil) PURE;
    STDMETHOD_(void, GenerateMips)(ID3D10ShaderResourceView *view) PURE;
    STDMETHOD_(void, ResolveSubresource)(ID3D10Resource *to, UINT part, ID3D10Resource *from, UINT from_part, UINT format) PURE;
    STDMETHOD_(void, VSGetConstantBuffers)(UINT start, UINT count, ID3D10Buffer **buffers) PURE;
    STDMETHOD_(void, PSGetShaderResources)(UINT start, UINT count, ID3D10ShaderResourceView **views) PURE;
    STDMETHOD_(void, PSGetShader)(ID3D10PixelShader **shader) PURE;
    STDMETHOD_(void, PSGetSamplers)(UINT start, UINT count, ID3D10SamplerState **samplers) PURE;
    STDMETHOD_(void, VSGetShader)(ID3D10VertexShader **shader) PURE;
    STDMETHOD_(void, PSGetConstantBuffers)(UINT start, UINT count, ID3D10Buffer **buffers) PURE;
    STDMETHOD_(void, IAGetInputLayout)(ID3D10InputLayout **layout) PURE;
    STDMETHOD_(void, IAGetVertexBuffers)(UINT start, UINT count, ID3D10Buffer **buffers, UINT *strides, UINT *offsets) PURE;
    STDMETHOD_(void, IAGetIndexBuffer)(ID3D10Buffer **buffer, UINT *format, UINT *offset) PURE;
    STDMETHOD_(void, GSGetConstantBuffers)(UINT start, UINT count, ID3D10Buffer **buffers) PURE;
    STDMETHOD_(void, GSGetShader)(ID3D10GeometryShader **shader) PURE;
    STDMETHOD_(void, IAGetPrimitiveTopology)(UINT *topology) PURE;
    STDMETHOD_(void, VSGetShaderResources)(UINT start, UINT count, ID3D10ShaderResourceView **views) PURE;
    STDMETHOD_(void, VSGetSamplers)(UINT start, UINT count, ID3D10SamplerState **samplers) PURE;
    STDMETHOD_(void, GetPredication)(ID3D10Predicate **predicate, BOOL *value) PURE;
    STDMETHOD_(void, GSGetShaderResources)(UINT start, UINT count, ID3D10ShaderResourceView **views) PURE;
    STDMETHOD_(void, GSGetSamplers)(UINT start, UINT count, ID3D10SamplerState **samplers) PURE;
    STDMETHOD_(void, OMGetRenderTargets)(UINT count, ID3D10RenderTargetView **targets, ID3D10DepthStencilView **depth) PURE;
    STDMETHOD_(void, OMGetBlendState)(ID3D10BlendState **state, FLOAT *factor, UINT *mask) PURE;
    STDMETHOD_(void, OMGetDepthStencilState)(ID3D10DepthStencilState **state, UINT *reference) PURE;
    STDMETHOD_(void, SOGetTargets)(UINT count, ID3D10Buffer **targets, UINT *offsets) PURE;
    STDMETHOD_(void, RSGetState)(ID3D10RasterizerState **state) PURE;
    STDMETHOD_(void, RSGetViewports)(UINT *count, Struct11 *viewports) PURE;
    STDMETHOD_(void, RSGetScissorRects)(UINT *count, RECT *rects) PURE;
    STDMETHOD(GetDeviceRemovedReason)() PURE;
    STDMETHOD(SetExceptionMode)(UINT flags) PURE;
    STDMETHOD_(UINT, GetExceptionMode)() PURE;
    STDMETHOD(GetPrivateData)(REFGUID name, UINT *size, void *data) PURE;
    STDMETHOD(SetPrivateData)(REFGUID name, UINT size, const void *data) PURE;
    STDMETHOD(SetPrivateDataInterface)(REFGUID name, const IUnknown *data) PURE;
    STDMETHOD_(void, ClearState)() PURE;
    STDMETHOD_(void, Flush)() PURE;
    STDMETHOD(CreateBuffer)(const Struct11 *desc, const Struct11 *data, ID3D10Buffer **buffer) PURE;
    STDMETHOD(CreateTexture1D)(const Struct11 *desc, const Struct11 *data, ID3D10Texture1D **texture) PURE;
    STDMETHOD(CreateTexture2D)(const Struct11 *desc, const Struct11 *data, ID3D10Texture2D **texture) PURE;
    STDMETHOD(CreateTexture3D)(const Struct11 *desc, const Struct11 *data, ID3D10Texture3D **texture) PURE;
    STDMETHOD(CreateShaderResourceView)(ID3D10Resource *resource, const Struct11 *desc, ID3D10ShaderResourceView **view) PURE;
    STDMETHOD(CreateRenderTargetView)(ID3D10Resource *resource, const Struct11 *desc, ID3D10RenderTargetView **view) PURE;
    STDMETHOD(CreateDepthStencilView)(ID3D10Resource *resource, const Struct11 *desc, ID3D10DepthStencilView **view) PURE;
    STDMETHOD(CreateInputLayout)(const Struct11 *elements, UINT count, const void *code, SIZE_T size, ID3D10InputLayout **layout) PURE;
    STDMETHOD(CreateVertexShader)(const void *code, SIZE_T size, ID3D10VertexShader **shader) PURE;
    STDMETHOD(CreateGeometryShader)(const void *code, SIZE_T size, ID3D10GeometryShader **shader) PURE;
    STDMETHOD(CreateGeometryShaderWithStreamOutput)(const void *code, SIZE_T size, const Struct11 *entries, UINT count, UINT stride, ID3D10GeometryShader **shader) PURE;
    STDMETHOD(CreatePixelShader)(const void *code, SIZE_T size, ID3D10PixelShader **shader) PURE;
    STDMETHOD(CreateBlendState)(const Struct11 *desc, ID3D10BlendState **state) PURE;
    STDMETHOD(CreateDepthStencilState)(const Struct11 *desc, ID3D10DepthStencilState **state) PURE;
    STDMETHOD(CreateRasterizerState)(const Struct11 *desc, ID3D10RasterizerState **state) PURE;
    STDMETHOD(CreateSamplerState)(const Struct11 *desc, ID3D10SamplerState **state) PURE;
    STDMETHOD(CreateQuery)(const Struct11 *desc, ID3D10Query **query) PURE;
    STDMETHOD(CreatePredicate)(const Struct11 *desc, ID3D10Predicate **predicate) PURE;
    STDMETHOD(CreateCounter)(const Struct11 *desc, ID3D10Counter **counter) PURE;
    STDMETHOD(CheckFormatSupport)(UINT format, UINT *support) PURE;
    STDMETHOD(CheckMultisampleQualityLevels)(UINT format, UINT samples, UINT *levels) PURE;
    STDMETHOD_(void, KitCheckCounterInfo)(Struct11 *info) PURE;
    STDMETHOD(CheckCounter)(const Struct11 *desc, UINT *type, UINT *active, LPSTR name, UINT *name_size, LPSTR units, UINT *units_size, LPSTR text, UINT *text_size) PURE;
    STDMETHOD_(UINT, GetCreationFlags)() PURE;
    STDMETHOD(OpenSharedResource)(HANDLE resource, REFIID iid, void **object) PURE;
    STDMETHOD_(void, SetTextFilterSize)(UINT width, UINT height) PURE;
    STDMETHOD_(void, GetTextFilterSize)(UINT *width, UINT *height) PURE;
};
struct ID3D10Device1 : ID3D10Device {
    STDMETHOD(CreateShaderResourceView1)(ID3D10Resource *resource, const Struct11 *desc, ID3D10ShaderResourceView1 **view) PURE;
    STDMETHOD(CreateBlendState1)(const Struct11 *desc, ID3D10BlendState1 **state) PURE;
    STDMETHOD_(UINT, GetFeatureLevel)() PURE;
};

#define DXGI_ID(...) // interfaces64.py reads them. bridge_com_ids.cpp gives the other interfaces, and has one name for both versions of these.
DXGI_ID(ID3D10ShaderResourceView, 0x9b7e4c07, 0x342c, 0x4106, 0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0)
DXGI_ID(ID3D10ShaderResourceView1, 0x9b7e4c87, 0x342c, 0x4106, 0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0)
DXGI_ID(ID3D10BlendState, 0xedad8d19, 0x8a35, 0x4d6d, 0x85, 0x66, 0x2e, 0xa2, 0x76, 0xcd, 0xe1, 0x61)
DXGI_ID(ID3D10BlendState1, 0xedad8d99, 0x8a35, 0x4d6d, 0x85, 0x66, 0x2e, 0xa2, 0x76, 0xcd, 0xe1, 0x61)
DXGI_ID(ID3D10Device, 0x9b7e4c0f, 0x342c, 0x4106, 0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0)
DXGI_ID(ID3D10Device1, 0x9b7e4c8f, 0x342c, 0x4106, 0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0)
#undef DXGI_ID

#endif
