#include "check.h"
#include "shaders.h"

#include <algorithm>

#define CODE(shader) {shader, sizeof shader}
constexpr D3D12_RESOURCE_FLAGS WRITTEN = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
constexpr D3D12_RESOURCE_STATES UAV = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;

static std::vector<UINT> words(Rig &rig, ID3D12Resource *from)
{
    UINT64 size = from->GetDesc().Width;
    ID3D12Resource *to = rig.buffer(size, D3D12_HEAP_TYPE_READBACK);
    rig.barrier(from, UAV, D3D12_RESOURCE_STATE_COPY_SOURCE);
    rig.list->CopyBufferRegion(to, 0, from, 0, size);
    rig.barrier(from, D3D12_RESOURCE_STATE_COPY_SOURCE, UAV);
    rig.run();
    void *data = nullptr;
    OK(to->Map(0, nullptr, &data));
    std::vector<UINT> all(size_t(size) / 4);
    memcpy(all.data(), data, all.size() * 4);
    CHECK(to->Release() == 0);
    return all;
}

static ID3D12PipelineState *compute_state(Rig &rig, ID3D12RootSignature *root, D3D12_SHADER_BYTECODE code)
{
    D3D12_COMPUTE_PIPELINE_STATE_DESC desc = {};
    desc.pRootSignature = root, desc.CS = code;
    ID3D12PipelineState *made = nullptr;
    OK(rig.device->CreateComputePipelineState(&desc, IID_PPV_ARGS(&made)));
    return made;
}

/* Root views and constants, with a second dispatch that must see the first one's results. */
static void sums_on(D3D12_COMMAND_LIST_TYPE type, bool from_a_buffer = false)
{
    Rig rig(type);
    const UINT pairs[][2] = {{2, 3}, {4, 5}, {6, 7}, {8, 9}, {10, 11}, {12, 13}, {14, 15}, {16, 17}};
    ID3D12Resource *in = rig.buffer(sizeof pairs, D3D12_HEAP_TYPE_UPLOAD, pairs), *out = rig.buffer(32, D3D12_HEAP_TYPE_DEFAULT, nullptr, WRITTEN);
    std::vector<D3D12_ROOT_PARAMETER> parameters(3);
    parameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS, parameters[0].Constants = {0, 0, 2};
    parameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    parameters[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_UAV;
    ID3D12RootSignature *root = make_root(rig, parameters, {});
    ID3D12PipelineState *state = compute_state(rig, root, CODE(cs_sums));
    rig.list->SetComputeRootSignature(root);
    rig.list->SetPipelineState(state);
    rig.list->SetComputeRoot32BitConstant(0, 100, 0);
    rig.list->SetComputeRoot32BitConstant(0, 7, 1);
    rig.list->SetComputeRootShaderResourceView(1, in->GetGPUVirtualAddress());
    rig.list->SetComputeRootUnorderedAccessView(2, out->GetGPUVirtualAddress());
    const UINT groups[] = {99, 99, 99, 2, 1, 1};
    ID3D12Resource *places = rig.buffer(sizeof groups, D3D12_HEAP_TYPE_UPLOAD, groups);
    D3D12_INDIRECT_ARGUMENT_DESC argument = {};
    argument.Type = D3D12_INDIRECT_ARGUMENT_TYPE_DISPATCH;
    const D3D12_COMMAND_SIGNATURE_DESC kind = {sizeof(D3D12_DISPATCH_ARGUMENTS), 1, &argument, 0};
    ID3D12CommandSignature *signature = nullptr;
    OK(rig.device->CreateCommandSignature(&kind, nullptr, IID_PPV_ARGS(&signature)));
    if (from_a_buffer) rig.list->ExecuteIndirect(signature, 1, places, 12, nullptr, 0);
    else rig.list->Dispatch(2, 1, 1);
    D3D12_RESOURCE_BARRIER written = {};
    written.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
    rig.list->ResourceBarrier(1, &written);
    rig.list->SetComputeRoot32BitConstant(0, 1000, 0);
    rig.list->SetComputeRoot32BitConstant(0, 2, 1); /* the first two again */
    rig.list->Dispatch(1, 1, 1);
    std::vector<UINT> got = words(rig, out);
    const UINT wanted[] = {1006, 1020, 142, 172, 210, 256, 310, 0};
    CHECK(!memcmp(got.data(), wanted, sizeof wanted));
    CHECK(places->Release() == 0); CHECK(signature->Release() == 0);
    CHECK(in->Release() == 0); CHECK(out->Release() == 0); CHECK(state->Release() == 0); CHECK(root->Release() == 0);
}

/* Every kind of unordered access view in one table, with a counter, and clears of them. */
static void compute()
{
    sums_on(D3D12_COMMAND_LIST_TYPE_DIRECT);
    sums_on(D3D12_COMMAND_LIST_TYPE_DIRECT, true);
    Rig rig;
    const float halves[] = {0, 0.5f, 1, 1.5f, 2, 2.5f, 3, 3.5f, 4, 4.5f, 5, 5.5f};
    ID3D12Resource *in = rig.buffer(sizeof halves, D3D12_HEAP_TYPE_UPLOAD, halves), *raw = rig.buffer(64, D3D12_HEAP_TYPE_DEFAULT, nullptr, WRITTEN);
    ID3D12Resource *typed = rig.buffer(32, D3D12_HEAP_TYPE_DEFAULT, nullptr, WRITTEN), *counted = rig.buffer(4096 + 16, D3D12_HEAP_TYPE_DEFAULT, nullptr, WRITTEN);
    ID3D12Resource *painted = rig.texture(8, 8, DXGI_FORMAT_R8G8B8A8_UNORM, WRITTEN, 1, 1, 1, UAV);
    ID3D12DescriptorHeap *visible = rig.heap(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 8, true), *hidden = rig.heap(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 8);
    D3D12_SHADER_RESOURCE_VIEW_DESC read = {};
    read.Format = DXGI_FORMAT_R32_FLOAT, read.ViewDimension = D3D12_SRV_DIMENSION_BUFFER, read.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    read.Buffer.FirstElement = 4, read.Buffer.NumElements = 8;
    rig.device->CreateShaderResourceView(in, &read, rig.cpu(visible, 0));
    for (ID3D12DescriptorHeap *heap : {visible, hidden}) {
        D3D12_UNORDERED_ACCESS_VIEW_DESC desc = {};
        desc.ViewDimension = D3D12_UAV_DIMENSION_BUFFER, desc.Format = DXGI_FORMAT_R32_TYPELESS;
        desc.Buffer.FirstElement = 4, desc.Buffer.NumElements = 12, desc.Buffer.Flags = D3D12_BUFFER_UAV_FLAG_RAW;
        rig.device->CreateUnorderedAccessView(raw, nullptr, &desc, rig.cpu(heap, 1));
        rig.device->CreateUnorderedAccessView(painted, nullptr, nullptr, rig.cpu(heap, 2));
        desc = {};
        desc.ViewDimension = D3D12_UAV_DIMENSION_BUFFER, desc.Format = DXGI_FORMAT_R32_UINT, desc.Buffer.NumElements = 8;
        rig.device->CreateUnorderedAccessView(typed, nullptr, &desc, rig.cpu(heap, 3));
        desc.Format = DXGI_FORMAT_UNKNOWN, desc.Buffer.StructureByteStride = 4, desc.Buffer.CounterOffsetInBytes = 4096;
        rig.device->CreateUnorderedAccessView(counted, counted, &desc, rig.cpu(heap, 4));
    }
    D3D12_DESCRIPTOR_RANGE ranges[] = {{D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 1, 0, 0}, {D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 4, 1, 0, D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND}};
    std::vector<D3D12_ROOT_PARAMETER> parameters(1);
    parameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE, parameters[0].DescriptorTable = {2, ranges};
    ID3D12RootSignature *root = make_root(rig, parameters, {});
    ID3D12PipelineState *state = compute_state(rig, root, CODE(cs_all));
    const UINT start[4] = {50, 50, 50, 50};
    const float grey[4] = {0.5f, 0.5f, 0.5f, 1};
    rig.list->SetDescriptorHeaps(1, &visible);
    rig.list->ClearUnorderedAccessViewUint(rig.gpu(visible, 1), rig.cpu(hidden, 1), raw, start, 0, nullptr);
    rig.list->ClearUnorderedAccessViewFloat(rig.gpu(visible, 2), rig.cpu(hidden, 2), painted, grey, 0, nullptr);
    PIXEL(rig.read(painted, UAV), 7, 7, rgba(128, 128, 128), 1);
    rig.list->SetDescriptorHeaps(1, &visible);
    rig.list->SetComputeRootSignature(root);
    rig.list->SetPipelineState(state);
    rig.list->SetComputeRootDescriptorTable(0, rig.gpu(visible, 0));
    rig.list->Dispatch(1, 1, 1);
    std::vector<UINT> got = words(rig, raw);
    CHECK(got[0] == 0 && got[3] == 0); CHECK(got[4] == 78); CHECK(got[5] == 50 && got[15] == 50); /* 50 and 0 to 7 */
    got = words(rig, typed);
    for (UINT i = 0; i < 8; ++i) CHECK(got[i] == 4 + i);
    got = words(rig, counted);
    CHECK(got[1024] == 5);
    for (UINT i = 0; i < 6; ++i) CHECK(got[i] == (i < 5 ? 7 : 0));
    Shot shot = rig.read(painted, UAV);
    PIXEL(shot, 0, 0, rgba(0, 0, 255), 1);
    PIXEL(shot, 4, 2, rgba(128, 64, 255), 1);
    CHECK(in->Release() == 0); CHECK(raw->Release() == 0); CHECK(typed->Release() == 0); CHECK(counted->Release() == 0); CHECK(painted->Release() == 0);
    CHECK(visible->Release() == 0); CHECK(hidden->Release() == 0); CHECK(state->Release() == 0); CHECK(root->Release() == 0);
}

static void compute_queue() { sums_on(D3D12_COMMAND_LIST_TYPE_COMPUTE), sums_on(D3D12_COMMAND_LIST_TYPE_COMPUTE, true); }

const Case compute_cases[] = {{"compute", compute}, {"compute_queue", compute_queue}, {nullptr, nullptr}};
