// The interfaces of Direct3D 11 as Microsoft documents them, as far as the bridge for 64-bit programs needs them: which methods
// there are, in what order, and which arguments are objects or numbers with a point. What a structure holds does not matter here.
#ifndef CONVERT_D3D11_METHODS64_H
#define CONVERT_D3D11_METHODS64_H

#include "dxgi_methods64.h"

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11DeviceContext1;
struct ID3D11ClassLinkage;

struct ID3D11DeviceChild : IUnknown {
    STDMETHOD_(void, GetDevice)(ID3D11Device **device) PURE;
    STDMETHOD(GetPrivateData)(REFGUID name, UINT *size, void *data) PURE;
    STDMETHOD(SetPrivateData)(REFGUID name, UINT size, const void *data) PURE;
    STDMETHOD(SetPrivateDataInterface)(REFGUID name, const IUnknown *data) PURE;
};
struct ID3D11Resource : ID3D11DeviceChild {
    STDMETHOD_(void, GetType)(UINT *dimension) PURE;
    STDMETHOD_(void, SetEvictionPriority)(UINT priority) PURE;
    STDMETHOD_(UINT, GetEvictionPriority)() PURE;
};
struct ID3D11Buffer : ID3D11Resource { STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE; };
struct ID3D11Texture1D : ID3D11Resource { STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE; };
struct ID3D11Texture2D : ID3D11Resource { STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE; };
struct ID3D11Texture2D1 : ID3D11Texture2D { STDMETHOD_(void, GetDesc1)(Struct11 *desc) PURE; };
struct ID3D11Texture3D : ID3D11Resource { STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE; };
struct ID3D11Texture3D1 : ID3D11Texture3D { STDMETHOD_(void, GetDesc1)(Struct11 *desc) PURE; };
struct ID3D11View : ID3D11DeviceChild { STDMETHOD_(void, GetResource)(ID3D11Resource **resource) PURE; };
struct ID3D11ShaderResourceView : ID3D11View { STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE; };
struct ID3D11ShaderResourceView1 : ID3D11ShaderResourceView { STDMETHOD_(void, GetDesc1)(Struct11 *desc) PURE; };
struct ID3D11RenderTargetView : ID3D11View { STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE; };
struct ID3D11RenderTargetView1 : ID3D11RenderTargetView { STDMETHOD_(void, GetDesc1)(Struct11 *desc) PURE; };
struct ID3D11DepthStencilView : ID3D11View { STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE; };
struct ID3D11UnorderedAccessView : ID3D11View { STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE; };
struct ID3D11UnorderedAccessView1 : ID3D11UnorderedAccessView { STDMETHOD_(void, GetDesc1)(Struct11 *desc) PURE; };
struct ID3D11VertexShader : ID3D11DeviceChild {};
struct ID3D11HullShader : ID3D11DeviceChild {};
struct ID3D11DomainShader : ID3D11DeviceChild {};
struct ID3D11GeometryShader : ID3D11DeviceChild {};
struct ID3D11PixelShader : ID3D11DeviceChild {};
struct ID3D11ComputeShader : ID3D11DeviceChild {};
struct ID3D11InputLayout : ID3D11DeviceChild {};
struct ID3D11SamplerState : ID3D11DeviceChild { STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE; };
struct ID3D11BlendState : ID3D11DeviceChild { STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE; };
struct ID3D11BlendState1 : ID3D11BlendState { STDMETHOD_(void, GetDesc1)(Struct11 *desc) PURE; };
struct ID3D11DepthStencilState : ID3D11DeviceChild { STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE; };
struct ID3D11RasterizerState : ID3D11DeviceChild { STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE; };
struct ID3D11RasterizerState1 : ID3D11RasterizerState { STDMETHOD_(void, GetDesc1)(Struct11 *desc) PURE; };
struct ID3D11RasterizerState2 : ID3D11RasterizerState1 { STDMETHOD_(void, GetDesc2)(Struct11 *desc) PURE; };
struct ID3D11Asynchronous : ID3D11DeviceChild { STDMETHOD_(UINT, GetDataSize)() PURE; };
struct ID3D11Query : ID3D11Asynchronous { STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE; };
struct ID3D11Query1 : ID3D11Query { STDMETHOD_(void, GetDesc1)(Struct11 *desc) PURE; };
struct ID3D11Predicate : ID3D11Query {};
struct ID3D11Counter : ID3D11Asynchronous { STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE; };
struct ID3D11CommandList : ID3D11DeviceChild { STDMETHOD_(UINT, GetContextFlags)() PURE; };
struct ID3D11DeviceContextState : ID3D11DeviceChild {};
struct ID3D11ClassInstance : ID3D11DeviceChild {
    STDMETHOD_(void, GetClassLinkage)(ID3D11ClassLinkage **linkage) PURE;
    STDMETHOD_(void, GetDesc)(Struct11 *desc) PURE;
    STDMETHOD_(void, GetInstanceName)(char *name, SIZE_T *size) PURE;
    STDMETHOD_(void, GetTypeName)(char *name, SIZE_T *size) PURE;
};
struct ID3D11ClassLinkage : ID3D11DeviceChild {
    STDMETHOD(GetClassInstance)(LPCSTR name, UINT index, ID3D11ClassInstance **instance) PURE;
    STDMETHOD(CreateClassInstance)(LPCSTR type, UINT constant, UINT vector, UINT texture, UINT sampler, ID3D11ClassInstance **instance) PURE;
};

struct ID3D11DeviceContext : ID3D11DeviceChild {
    STDMETHOD_(void, VSSetConstantBuffers)(UINT start, UINT count, ID3D11Buffer *const *buffers) PURE;
    STDMETHOD_(void, PSSetShaderResources)(UINT start, UINT count, ID3D11ShaderResourceView *const *views) PURE;
    STDMETHOD_(void, PSSetShader)(ID3D11PixelShader *shader, ID3D11ClassInstance *const *instances, UINT count) PURE;
    STDMETHOD_(void, PSSetSamplers)(UINT start, UINT count, ID3D11SamplerState *const *samplers) PURE;
    STDMETHOD_(void, VSSetShader)(ID3D11VertexShader *shader, ID3D11ClassInstance *const *instances, UINT count) PURE;
    STDMETHOD_(void, DrawIndexed)(UINT count, UINT start, INT base) PURE;
    STDMETHOD_(void, Draw)(UINT count, UINT start) PURE;
    STDMETHOD(Map)(ID3D11Resource *resource, UINT part, UINT type, UINT flags, Struct11 *mapped) PURE;
    STDMETHOD_(void, Unmap)(ID3D11Resource *resource, UINT part) PURE;
    STDMETHOD_(void, PSSetConstantBuffers)(UINT start, UINT count, ID3D11Buffer *const *buffers) PURE;
    STDMETHOD_(void, IASetInputLayout)(ID3D11InputLayout *layout) PURE;
    STDMETHOD_(void, IASetVertexBuffers)(UINT start, UINT count, ID3D11Buffer *const *buffers, const UINT *strides, const UINT *offsets) PURE;
    STDMETHOD_(void, IASetIndexBuffer)(ID3D11Buffer *buffer, UINT format, UINT offset) PURE;
    STDMETHOD_(void, DrawIndexedInstanced)(UINT count, UINT instances, UINT start, INT base, UINT start_instance) PURE;
    STDMETHOD_(void, DrawInstanced)(UINT count, UINT instances, UINT start, UINT start_instance) PURE;
    STDMETHOD_(void, GSSetConstantBuffers)(UINT start, UINT count, ID3D11Buffer *const *buffers) PURE;
    STDMETHOD_(void, GSSetShader)(ID3D11GeometryShader *shader, ID3D11ClassInstance *const *instances, UINT count) PURE;
    STDMETHOD_(void, IASetPrimitiveTopology)(UINT topology) PURE;
    STDMETHOD_(void, VSSetShaderResources)(UINT start, UINT count, ID3D11ShaderResourceView *const *views) PURE;
    STDMETHOD_(void, VSSetSamplers)(UINT start, UINT count, ID3D11SamplerState *const *samplers) PURE;
    STDMETHOD_(void, Begin)(ID3D11Asynchronous *query) PURE;
    STDMETHOD_(void, End)(ID3D11Asynchronous *query) PURE;
    STDMETHOD(GetData)(ID3D11Asynchronous *query, void *data, UINT size, UINT flags) PURE;
    STDMETHOD_(void, SetPredication)(ID3D11Predicate *predicate, BOOL value) PURE;
    STDMETHOD_(void, GSSetShaderResources)(UINT start, UINT count, ID3D11ShaderResourceView *const *views) PURE;
    STDMETHOD_(void, GSSetSamplers)(UINT start, UINT count, ID3D11SamplerState *const *samplers) PURE;
    STDMETHOD_(void, OMSetRenderTargets)(UINT count, ID3D11RenderTargetView *const *targets, ID3D11DepthStencilView *depth) PURE;
    STDMETHOD_(void, OMSetRenderTargetsAndUnorderedAccessViews)(UINT count, ID3D11RenderTargetView *const *targets, ID3D11DepthStencilView *depth, UINT start,
        UINT views, ID3D11UnorderedAccessView *const *access, const UINT *counts) PURE;
    STDMETHOD_(void, OMSetBlendState)(ID3D11BlendState *state, const FLOAT *factor, UINT mask) PURE;
    STDMETHOD_(void, OMSetDepthStencilState)(ID3D11DepthStencilState *state, UINT reference) PURE;
    STDMETHOD_(void, SOSetTargets)(UINT count, ID3D11Buffer *const *targets, const UINT *offsets) PURE;
    STDMETHOD_(void, DrawAuto)() PURE;
    STDMETHOD_(void, DrawIndexedInstancedIndirect)(ID3D11Buffer *arguments, UINT offset) PURE;
    STDMETHOD_(void, DrawInstancedIndirect)(ID3D11Buffer *arguments, UINT offset) PURE;
    STDMETHOD_(void, Dispatch)(UINT x, UINT y, UINT z) PURE;
    STDMETHOD_(void, DispatchIndirect)(ID3D11Buffer *arguments, UINT offset) PURE;
    STDMETHOD_(void, RSSetState)(ID3D11RasterizerState *state) PURE;
    STDMETHOD_(void, RSSetViewports)(UINT count, const Struct11 *viewports) PURE;
    STDMETHOD_(void, RSSetScissorRects)(UINT count, const RECT *rects) PURE;
    STDMETHOD_(void, CopySubresourceRegion)(ID3D11Resource *to, UINT part, UINT x, UINT y, UINT z, ID3D11Resource *from, UINT from_part, const Struct11 *box) PURE;
    STDMETHOD_(void, CopyResource)(ID3D11Resource *to, ID3D11Resource *from) PURE;
    STDMETHOD_(void, UpdateSubresource)(ID3D11Resource *to, UINT part, const Struct11 *box, const void *data, UINT row, UINT slice) PURE;
    STDMETHOD_(void, CopyStructureCount)(ID3D11Buffer *to, UINT offset, ID3D11UnorderedAccessView *from) PURE;
    STDMETHOD_(void, ClearRenderTargetView)(ID3D11RenderTargetView *view, const FLOAT *color) PURE;
    STDMETHOD_(void, ClearUnorderedAccessViewUint)(ID3D11UnorderedAccessView *view, const UINT *values) PURE;
    STDMETHOD_(void, ClearUnorderedAccessViewFloat)(ID3D11UnorderedAccessView *view, const FLOAT *values) PURE;
    STDMETHOD_(void, ClearDepthStencilView)(ID3D11DepthStencilView *view, UINT flags, FLOAT depth, UINT8 stencil) PURE;
    STDMETHOD_(void, GenerateMips)(ID3D11ShaderResourceView *view) PURE;
    STDMETHOD_(void, SetResourceMinLOD)(ID3D11Resource *resource, FLOAT least) PURE;
    STDMETHOD_(FLOAT, GetResourceMinLOD)(ID3D11Resource *resource) PURE;
    STDMETHOD_(void, ResolveSubresource)(ID3D11Resource *to, UINT part, ID3D11Resource *from, UINT from_part, UINT format) PURE;
    STDMETHOD_(void, ExecuteCommandList)(ID3D11CommandList *list, BOOL restore) PURE;
    STDMETHOD_(void, HSSetShaderResources)(UINT start, UINT count, ID3D11ShaderResourceView *const *views) PURE;
    STDMETHOD_(void, HSSetShader)(ID3D11HullShader *shader, ID3D11ClassInstance *const *instances, UINT count) PURE;
    STDMETHOD_(void, HSSetSamplers)(UINT start, UINT count, ID3D11SamplerState *const *samplers) PURE;
    STDMETHOD_(void, HSSetConstantBuffers)(UINT start, UINT count, ID3D11Buffer *const *buffers) PURE;
    STDMETHOD_(void, DSSetShaderResources)(UINT start, UINT count, ID3D11ShaderResourceView *const *views) PURE;
    STDMETHOD_(void, DSSetShader)(ID3D11DomainShader *shader, ID3D11ClassInstance *const *instances, UINT count) PURE;
    STDMETHOD_(void, DSSetSamplers)(UINT start, UINT count, ID3D11SamplerState *const *samplers) PURE;
    STDMETHOD_(void, DSSetConstantBuffers)(UINT start, UINT count, ID3D11Buffer *const *buffers) PURE;
    STDMETHOD_(void, CSSetShaderResources)(UINT start, UINT count, ID3D11ShaderResourceView *const *views) PURE;
    STDMETHOD_(void, CSSetUnorderedAccessViews)(UINT start, UINT count, ID3D11UnorderedAccessView *const *views, const UINT *counts) PURE;
    STDMETHOD_(void, CSSetShader)(ID3D11ComputeShader *shader, ID3D11ClassInstance *const *instances, UINT count) PURE;
    STDMETHOD_(void, CSSetSamplers)(UINT start, UINT count, ID3D11SamplerState *const *samplers) PURE;
    STDMETHOD_(void, CSSetConstantBuffers)(UINT start, UINT count, ID3D11Buffer *const *buffers) PURE;
    STDMETHOD_(void, VSGetConstantBuffers)(UINT start, UINT count, ID3D11Buffer **buffers) PURE;
    STDMETHOD_(void, PSGetShaderResources)(UINT start, UINT count, ID3D11ShaderResourceView **views) PURE;
    STDMETHOD_(void, PSGetShader)(ID3D11PixelShader **shader, ID3D11ClassInstance **instances, UINT *count) PURE;
    STDMETHOD_(void, PSGetSamplers)(UINT start, UINT count, ID3D11SamplerState **samplers) PURE;
    STDMETHOD_(void, VSGetShader)(ID3D11VertexShader **shader, ID3D11ClassInstance **instances, UINT *count) PURE;
    STDMETHOD_(void, PSGetConstantBuffers)(UINT start, UINT count, ID3D11Buffer **buffers) PURE;
    STDMETHOD_(void, IAGetInputLayout)(ID3D11InputLayout **layout) PURE;
    STDMETHOD_(void, IAGetVertexBuffers)(UINT start, UINT count, ID3D11Buffer **buffers, UINT *strides, UINT *offsets) PURE;
    STDMETHOD_(void, IAGetIndexBuffer)(ID3D11Buffer **buffer, UINT *format, UINT *offset) PURE;
    STDMETHOD_(void, GSGetConstantBuffers)(UINT start, UINT count, ID3D11Buffer **buffers) PURE;
    STDMETHOD_(void, GSGetShader)(ID3D11GeometryShader **shader, ID3D11ClassInstance **instances, UINT *count) PURE;
    STDMETHOD_(void, IAGetPrimitiveTopology)(UINT *topology) PURE;
    STDMETHOD_(void, VSGetShaderResources)(UINT start, UINT count, ID3D11ShaderResourceView **views) PURE;
    STDMETHOD_(void, VSGetSamplers)(UINT start, UINT count, ID3D11SamplerState **samplers) PURE;
    STDMETHOD_(void, GetPredication)(ID3D11Predicate **predicate, BOOL *value) PURE;
    STDMETHOD_(void, GSGetShaderResources)(UINT start, UINT count, ID3D11ShaderResourceView **views) PURE;
    STDMETHOD_(void, GSGetSamplers)(UINT start, UINT count, ID3D11SamplerState **samplers) PURE;
    STDMETHOD_(void, OMGetRenderTargets)(UINT count, ID3D11RenderTargetView **targets, ID3D11DepthStencilView **depth) PURE;
    STDMETHOD_(void, OMGetRenderTargetsAndUnorderedAccessViews)(UINT count, ID3D11RenderTargetView **targets, ID3D11DepthStencilView **depth, UINT start, UINT views,
        ID3D11UnorderedAccessView **access) PURE;
    STDMETHOD_(void, OMGetBlendState)(ID3D11BlendState **state, FLOAT *factor, UINT *mask) PURE;
    STDMETHOD_(void, OMGetDepthStencilState)(ID3D11DepthStencilState **state, UINT *reference) PURE;
    STDMETHOD_(void, SOGetTargets)(UINT count, ID3D11Buffer **targets) PURE;
    STDMETHOD_(void, RSGetState)(ID3D11RasterizerState **state) PURE;
    STDMETHOD_(void, RSGetViewports)(UINT *count, Struct11 *viewports) PURE;
    STDMETHOD_(void, RSGetScissorRects)(UINT *count, RECT *rects) PURE;
    STDMETHOD_(void, HSGetShaderResources)(UINT start, UINT count, ID3D11ShaderResourceView **views) PURE;
    STDMETHOD_(void, HSGetShader)(ID3D11HullShader **shader, ID3D11ClassInstance **instances, UINT *count) PURE;
    STDMETHOD_(void, HSGetSamplers)(UINT start, UINT count, ID3D11SamplerState **samplers) PURE;
    STDMETHOD_(void, HSGetConstantBuffers)(UINT start, UINT count, ID3D11Buffer **buffers) PURE;
    STDMETHOD_(void, DSGetShaderResources)(UINT start, UINT count, ID3D11ShaderResourceView **views) PURE;
    STDMETHOD_(void, DSGetShader)(ID3D11DomainShader **shader, ID3D11ClassInstance **instances, UINT *count) PURE;
    STDMETHOD_(void, DSGetSamplers)(UINT start, UINT count, ID3D11SamplerState **samplers) PURE;
    STDMETHOD_(void, DSGetConstantBuffers)(UINT start, UINT count, ID3D11Buffer **buffers) PURE;
    STDMETHOD_(void, CSGetShaderResources)(UINT start, UINT count, ID3D11ShaderResourceView **views) PURE;
    STDMETHOD_(void, CSGetUnorderedAccessViews)(UINT start, UINT count, ID3D11UnorderedAccessView **views) PURE;
    STDMETHOD_(void, CSGetShader)(ID3D11ComputeShader **shader, ID3D11ClassInstance **instances, UINT *count) PURE;
    STDMETHOD_(void, CSGetSamplers)(UINT start, UINT count, ID3D11SamplerState **samplers) PURE;
    STDMETHOD_(void, CSGetConstantBuffers)(UINT start, UINT count, ID3D11Buffer **buffers) PURE;
    STDMETHOD_(void, ClearState)() PURE;
    STDMETHOD_(void, Flush)() PURE;
    STDMETHOD_(UINT, GetType)() PURE;
    STDMETHOD_(UINT, GetContextFlags)() PURE;
    STDMETHOD(FinishCommandList)(BOOL restore, ID3D11CommandList **list) PURE;
};
struct ID3D11DeviceContext1 : ID3D11DeviceContext {
    STDMETHOD_(void, CopySubresourceRegion1)(ID3D11Resource *to, UINT part, UINT x, UINT y, UINT z, ID3D11Resource *from, UINT from_part, const Struct11 *box, UINT flags) PURE;
    STDMETHOD_(void, UpdateSubresource1)(ID3D11Resource *to, UINT part, const Struct11 *box, const void *data, UINT row, UINT slice, UINT flags) PURE;
    STDMETHOD_(void, DiscardResource)(ID3D11Resource *resource) PURE;
    STDMETHOD_(void, DiscardView)(ID3D11View *view) PURE;
    STDMETHOD_(void, VSSetConstantBuffers1)(UINT start, UINT count, ID3D11Buffer *const *buffers, const UINT *first, const UINT *size) PURE;
    STDMETHOD_(void, HSSetConstantBuffers1)(UINT start, UINT count, ID3D11Buffer *const *buffers, const UINT *first, const UINT *size) PURE;
    STDMETHOD_(void, DSSetConstantBuffers1)(UINT start, UINT count, ID3D11Buffer *const *buffers, const UINT *first, const UINT *size) PURE;
    STDMETHOD_(void, GSSetConstantBuffers1)(UINT start, UINT count, ID3D11Buffer *const *buffers, const UINT *first, const UINT *size) PURE;
    STDMETHOD_(void, PSSetConstantBuffers1)(UINT start, UINT count, ID3D11Buffer *const *buffers, const UINT *first, const UINT *size) PURE;
    STDMETHOD_(void, CSSetConstantBuffers1)(UINT start, UINT count, ID3D11Buffer *const *buffers, const UINT *first, const UINT *size) PURE;
    STDMETHOD_(void, VSGetConstantBuffers1)(UINT start, UINT count, ID3D11Buffer **buffers, UINT *first, UINT *size) PURE;
    STDMETHOD_(void, HSGetConstantBuffers1)(UINT start, UINT count, ID3D11Buffer **buffers, UINT *first, UINT *size) PURE;
    STDMETHOD_(void, DSGetConstantBuffers1)(UINT start, UINT count, ID3D11Buffer **buffers, UINT *first, UINT *size) PURE;
    STDMETHOD_(void, GSGetConstantBuffers1)(UINT start, UINT count, ID3D11Buffer **buffers, UINT *first, UINT *size) PURE;
    STDMETHOD_(void, PSGetConstantBuffers1)(UINT start, UINT count, ID3D11Buffer **buffers, UINT *first, UINT *size) PURE;
    STDMETHOD_(void, CSGetConstantBuffers1)(UINT start, UINT count, ID3D11Buffer **buffers, UINT *first, UINT *size) PURE;
    STDMETHOD_(void, SwapDeviceContextState)(ID3D11DeviceContextState *state, ID3D11DeviceContextState **before) PURE;
    STDMETHOD_(void, ClearView)(ID3D11View *view, const FLOAT *color, const RECT *rects, UINT count) PURE;
    STDMETHOD_(void, DiscardView1)(ID3D11View *view, const RECT *rects, UINT count) PURE;
};
struct ID3DUserDefinedAnnotation : IUnknown {
    STDMETHOD_(INT, BeginEvent)(LPCWSTR name) PURE;
    STDMETHOD_(INT, EndEvent)() PURE;
    STDMETHOD_(void, SetMarker)(LPCWSTR name) PURE;
    STDMETHOD_(BOOL, GetStatus)() PURE;
};
struct ID3D11Multithread : IUnknown {
    STDMETHOD_(void, Enter)() PURE;
    STDMETHOD_(void, Leave)() PURE;
    STDMETHOD_(BOOL, SetMultithreadProtected)(BOOL on) PURE;
    STDMETHOD_(BOOL, GetMultithreadProtected)() PURE;
};

struct ID3D11Device : IUnknown {
    STDMETHOD(CreateBuffer)(const Struct11 *desc, const Struct11 *data, ID3D11Buffer **buffer) PURE;
    STDMETHOD(CreateTexture1D)(const Struct11 *desc, const Struct11 *data, ID3D11Texture1D **texture) PURE;
    STDMETHOD(CreateTexture2D)(const Struct11 *desc, const Struct11 *data, ID3D11Texture2D **texture) PURE;
    STDMETHOD(CreateTexture3D)(const Struct11 *desc, const Struct11 *data, ID3D11Texture3D **texture) PURE;
    STDMETHOD(CreateShaderResourceView)(ID3D11Resource *resource, const Struct11 *desc, ID3D11ShaderResourceView **view) PURE;
    STDMETHOD(CreateUnorderedAccessView)(ID3D11Resource *resource, const Struct11 *desc, ID3D11UnorderedAccessView **view) PURE;
    STDMETHOD(CreateRenderTargetView)(ID3D11Resource *resource, const Struct11 *desc, ID3D11RenderTargetView **view) PURE;
    STDMETHOD(CreateDepthStencilView)(ID3D11Resource *resource, const Struct11 *desc, ID3D11DepthStencilView **view) PURE;
    STDMETHOD(CreateInputLayout)(const Struct11 *elements, UINT count, const void *code, SIZE_T size, ID3D11InputLayout **layout) PURE;
    STDMETHOD(CreateVertexShader)(const void *code, SIZE_T size, ID3D11ClassLinkage *linkage, ID3D11VertexShader **shader) PURE;
    STDMETHOD(CreateGeometryShader)(const void *code, SIZE_T size, ID3D11ClassLinkage *linkage, ID3D11GeometryShader **shader) PURE;
    STDMETHOD(CreateGeometryShaderWithStreamOutput)(const void *code, SIZE_T size, const Struct11 *entries, UINT count, const UINT *strides, UINT stride_count,
        UINT stream, ID3D11ClassLinkage *linkage, ID3D11GeometryShader **shader) PURE;
    STDMETHOD(CreatePixelShader)(const void *code, SIZE_T size, ID3D11ClassLinkage *linkage, ID3D11PixelShader **shader) PURE;
    STDMETHOD(CreateHullShader)(const void *code, SIZE_T size, ID3D11ClassLinkage *linkage, ID3D11HullShader **shader) PURE;
    STDMETHOD(CreateDomainShader)(const void *code, SIZE_T size, ID3D11ClassLinkage *linkage, ID3D11DomainShader **shader) PURE;
    STDMETHOD(CreateComputeShader)(const void *code, SIZE_T size, ID3D11ClassLinkage *linkage, ID3D11ComputeShader **shader) PURE;
    STDMETHOD(CreateClassLinkage)(ID3D11ClassLinkage **linkage) PURE;
    STDMETHOD(CreateBlendState)(const Struct11 *desc, ID3D11BlendState **state) PURE;
    STDMETHOD(CreateDepthStencilState)(const Struct11 *desc, ID3D11DepthStencilState **state) PURE;
    STDMETHOD(CreateRasterizerState)(const Struct11 *desc, ID3D11RasterizerState **state) PURE;
    STDMETHOD(CreateSamplerState)(const Struct11 *desc, ID3D11SamplerState **state) PURE;
    STDMETHOD(CreateQuery)(const Struct11 *desc, ID3D11Query **query) PURE;
    STDMETHOD(CreatePredicate)(const Struct11 *desc, ID3D11Predicate **predicate) PURE;
    STDMETHOD(CreateCounter)(const Struct11 *desc, ID3D11Counter **counter) PURE;
    STDMETHOD(CreateDeferredContext)(UINT flags, ID3D11DeviceContext **context) PURE;
    STDMETHOD(OpenSharedResource)(HANDLE resource, REFIID iid, void **object) PURE;
    STDMETHOD(CheckFormatSupport)(UINT format, UINT *support) PURE;
    STDMETHOD(CheckMultisampleQualityLevels)(UINT format, UINT samples, UINT *levels) PURE;
    STDMETHOD_(void, CheckCounterInfo)(Struct11 *info) PURE;
    STDMETHOD(CheckCounter)(const Struct11 *desc, UINT *type, UINT *active, LPSTR name, UINT *name_size, LPSTR units, UINT *units_size, LPSTR text, UINT *text_size) PURE;
    STDMETHOD(CheckFeatureSupport)(UINT feature, void *data, UINT size) PURE;
    STDMETHOD(GetPrivateData)(REFGUID name, UINT *size, void *data) PURE;
    STDMETHOD(SetPrivateData)(REFGUID name, UINT size, const void *data) PURE;
    STDMETHOD(SetPrivateDataInterface)(REFGUID name, const IUnknown *data) PURE;
    STDMETHOD_(UINT, GetFeatureLevel)() PURE;
    STDMETHOD_(UINT, GetCreationFlags)() PURE;
    STDMETHOD(GetDeviceRemovedReason)() PURE;
    STDMETHOD_(void, GetImmediateContext)(ID3D11DeviceContext **context) PURE;
    STDMETHOD(SetExceptionMode)(UINT flags) PURE;
    STDMETHOD_(UINT, GetExceptionMode)() PURE;
};
struct ID3D11Device1 : ID3D11Device {
    STDMETHOD_(void, GetImmediateContext1)(ID3D11DeviceContext1 **context) PURE;
    STDMETHOD(CreateDeferredContext1)(UINT flags, ID3D11DeviceContext1 **context) PURE;
    STDMETHOD(CreateBlendState1)(const Struct11 *desc, ID3D11BlendState1 **state) PURE;
    STDMETHOD(CreateRasterizerState1)(const Struct11 *desc, ID3D11RasterizerState1 **state) PURE;
    STDMETHOD(CreateDeviceContextState)(UINT flags, const UINT *levels, UINT count, UINT sdk, REFIID iid, UINT *chosen, ID3D11DeviceContextState **state) PURE;
    STDMETHOD(OpenSharedResource1)(HANDLE resource, REFIID iid, void **object) PURE;
    STDMETHOD(OpenSharedResourceByName)(LPCWSTR name, DWORD access, REFIID iid, void **object) PURE;
};

#define DXGI_ID(...) // interfaces64.py reads them. The older ones are in bridge_com_ids.cpp.
DXGI_ID(ID3D11Device1, 0xa04bfb29, 0x08ef, 0x43d6, 0xa4, 0x9c, 0xa9, 0xbd, 0xbd, 0xcb, 0xe6, 0x86)
DXGI_ID(ID3D11DeviceContext1, 0xbb2c6faa, 0xb5fb, 0x4082, 0x8e, 0x6b, 0x38, 0x8b, 0x8c, 0xfa, 0x90, 0xe1)
DXGI_ID(ID3D11BlendState1, 0xcc86fabe, 0xda55, 0x401d, 0x85, 0xe7, 0xe3, 0xc9, 0xde, 0x28, 0x77, 0xe9)
DXGI_ID(ID3D11RasterizerState1, 0x1217d7a6, 0x5039, 0x418c, 0xb0, 0x42, 0x9c, 0xbe, 0x25, 0x6a, 0xfd, 0x6e)
DXGI_ID(ID3D11RasterizerState2, 0x6fbd02fb, 0x209f, 0x46c4, 0xb0, 0x59, 0x2e, 0xd1, 0x55, 0x86, 0xa6, 0xac)
DXGI_ID(ID3D11DeviceContextState, 0x5c1e0d8a, 0x7c23, 0x48f9, 0x8c, 0x59, 0xa9, 0x29, 0x58, 0xce, 0xff, 0x11)
DXGI_ID(ID3D11Texture2D1, 0x51218251, 0x1e33, 0x4617, 0x9c, 0xcb, 0x4d, 0x3a, 0x43, 0x67, 0xe7, 0xbb)
DXGI_ID(ID3D11Texture3D1, 0x0c711683, 0x2853, 0x4846, 0x9b, 0xb0, 0xf3, 0xe6, 0x06, 0x39, 0xe4, 0x6a)
DXGI_ID(ID3D11ShaderResourceView1, 0x91308b87, 0x9040, 0x411d, 0x8c, 0x67, 0xc3, 0x92, 0x53, 0xce, 0x38, 0x02)
DXGI_ID(ID3D11RenderTargetView1, 0xffbe2e23, 0xf011, 0x418a, 0xac, 0x56, 0x5c, 0xee, 0xd7, 0xc5, 0xb9, 0x4b)
DXGI_ID(ID3D11UnorderedAccessView1, 0x7b3b6153, 0xa886, 0x4544, 0xab, 0x37, 0x65, 0x37, 0xc8, 0x50, 0x04, 0x03)
DXGI_ID(ID3D11Query1, 0x631b4766, 0x36dc, 0x461d, 0x8d, 0xb6, 0xc4, 0x7e, 0x13, 0xe6, 0x09, 0x16)
DXGI_ID(ID3DUserDefinedAnnotation, 0xb2daad8b, 0x03d4, 0x4dbf, 0x95, 0xeb, 0x32, 0xab, 0x4b, 0x63, 0xd0, 0xab)
DXGI_ID(ID3D11Multithread, 0x9b7e4e00, 0x342c, 0x4106, 0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0)
#undef DXGI_ID

#endif
