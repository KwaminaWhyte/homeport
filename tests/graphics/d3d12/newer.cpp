/* ID3D12Device2's pipeline states in parts. What a program's own stream may look like is checked for both sizes of pointers in
 * tests/windows/d3d12_newer.h, with the other methods up to ID3D12Device4. */
#include "check.h"
#include "shaders.h"

#include <directx/d3dx12_core.h>
#include <directx/d3dx12_pipeline_state_stream.h>

static void parts()
{
    Rig rig;
    ID3D12Device4 *device = nullptr;
    OK(rig.device->QueryInterface(IID_PPV_ARGS(&device)));
    ID3D12RootSignature *root = make_root(rig, {}, {});
    void *none = nullptr;
    auto ask = [&](auto &stream, void **out) {
        const D3D12_PIPELINE_STATE_STREAM_DESC desc = {sizeof stream, &stream};
        return device->CreatePipelineState(&desc, IID_ID3D12PipelineState, out);
    };
    /* Microsoft's own helper has every part, those that say nothing too. */
    CD3DX12_PIPELINE_STATE_STREAM1 all;
    all.pRootSignature = root;
    all.VS = CD3DX12_SHADER_BYTECODE(vs_numbered, sizeof vs_numbered), all.PS = CD3DX12_SHADER_BYTECODE(ps_coloured, sizeof ps_coloured);
    all.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    D3D12_RT_FORMAT_ARRAY formats = {};
    formats.NumRenderTargets = 1, formats.RTFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
    all.RTVFormats = formats;
    ID3D12PipelineState *state = nullptr;
    OK(ask(all, reinterpret_cast<void **>(&state)));
    if (state) CHECK(state->Release() == 0);
    CD3DX12_DEPTH_STENCIL_DESC1 depth(D3D12_DEFAULT);
    depth.DepthBoundsTestEnable = TRUE;
    all.DepthStencilState = depth;
    IS(ask(all, &none), E_NOTIMPL);
    all.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC1(D3D12_DEFAULT);
    all.CS = CD3DX12_SHADER_BYTECODE(cs_sums, sizeof cs_sums);
    IS(ask(all, &none), E_INVALIDARG); /* a graphics and a compute shader */
    struct { CD3DX12_PIPELINE_STATE_STREAM_ROOT_SIGNATURE root; CD3DX12_PIPELINE_STATE_STREAM_CS code; } compute;
    compute.root = root, compute.code = CD3DX12_SHADER_BYTECODE(cs_sums, sizeof cs_sums);
    IS(ask(compute, &none), E_INVALIDARG); /* read as a compute pipeline, whose registers this root signature lacks */
    const D3D12_PIPELINE_STATE_STREAM_DESC cut = {12, &compute.code};
    IS(device->CreatePipelineState(&cut, IID_ID3D12PipelineState, &none), E_INVALIDARG);
    CHECK(!none);
    CHECK(root->Release() == 0);
    device->Release();
}

const Case newer_cases[] = {{"parts", parts}, {nullptr, nullptr}};
