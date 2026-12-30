#include "check.h"
#include "shaders.h"

#include <algorithm>
#include <math.h>

#define CODE(shader) {shader, sizeof shader}
constexpr D3D12_RESOURCE_FLAGS AS_TARGET = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET, AS_DEPTH = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
constexpr D3D12_RESOURCE_STATES TARGET = D3D12_RESOURCE_STATE_RENDER_TARGET;

ID3D12RootSignature *make_root(Rig &rig, const std::vector<D3D12_ROOT_PARAMETER> &parameters, const std::vector<D3D12_STATIC_SAMPLER_DESC> &samplers)
{
    D3D12_ROOT_SIGNATURE_DESC desc = {UINT(parameters.size()), parameters.data(), UINT(samplers.size()), samplers.data(), D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT};
    ID3DBlob *blob = nullptr, *error = nullptr;
    OK(D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &error));
    ID3D12RootSignature *root = nullptr;
    if (blob) {
        OK(rig.device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&root)));
        CHECK(blob->Release() == 0);
    }
    return root;
}

static D3D12_GRAPHICS_PIPELINE_STATE_DESC usual_state(ID3D12RootSignature *root)
{
    D3D12_GRAPHICS_PIPELINE_STATE_DESC desc = {};
    desc.pRootSignature = root;
    desc.SampleMask = UINT_MAX;
    desc.RasterizerState = {D3D12_FILL_MODE_SOLID, D3D12_CULL_MODE_BACK, FALSE, 0, 0, 0, TRUE, FALSE, FALSE, 0, D3D12_CONSERVATIVE_RASTERIZATION_MODE_OFF};
    for (auto &target : desc.BlendState.RenderTarget)
        target = {FALSE, FALSE, D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD, D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD, D3D12_LOGIC_OP_NOOP, D3D12_COLOR_WRITE_ENABLE_ALL};
    desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    desc.NumRenderTargets = 1, desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    return desc;
}

static void full_view(Rig &rig, UINT width, UINT height)
{
    D3D12_VIEWPORT view = {0, 0, float(width), float(height), 0, 1};
    D3D12_RECT rect = {0, 0, LONG(width), LONG(height)};
    rig.list->RSSetViewports(1, &view);
    rig.list->RSSetScissorRects(1, &rect);
}

static const float black[4] = {0, 0, 0, 1};

/* One triangle with a colour at each corner, up side up, and with its back culled. */
/* A draw whose numbers lie in a buffer, behind ones that nobody should read. */
template <class Arguments> static void draw_from_buffer(Rig &rig, D3D12_INDIRECT_ARGUMENT_TYPE type, const Arguments &numbers)
{
    struct { UINT other[3]; Arguments mine; } data = {{~0u, ~0u, ~0u}, numbers};
    ID3D12Resource *buffer = rig.buffer(sizeof data, D3D12_HEAP_TYPE_UPLOAD, &data);
    D3D12_INDIRECT_ARGUMENT_DESC argument = {};
    argument.Type = type;
    const D3D12_COMMAND_SIGNATURE_DESC desc = {sizeof numbers, 1, &argument, 0};
    ID3D12CommandSignature *signature = nullptr;
    OK(rig.device->CreateCommandSignature(&desc, nullptr, IID_PPV_ARGS(&signature)));
    rig.list->ExecuteIndirect(signature, 1, buffer, sizeof data.other, nullptr, 0);
    rig.held.push_back(buffer), rig.held.push_back(signature);
}

static void triangle()
{
    Rig rig;
    const float corners[][7] = {{0, 0.75f, 0.5f, 1, 0, 0, 1}, {0.75f, -0.75f, 0.5f, 0, 1, 0, 1}, {-0.75f, -0.75f, 0.5f, 0, 0, 1, 1}};
    const D3D12_INPUT_ELEMENT_DESC layout[] = {{"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"color", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}};
    ID3D12Resource *vertices = rig.buffer(sizeof corners, D3D12_HEAP_TYPE_UPLOAD, corners);
    ID3D12Resource *target = rig.texture(64, 64, DXGI_FORMAT_R8G8B8A8_UNORM, AS_TARGET, 1, 1, 1, TARGET);
    ID3D12DescriptorHeap *views = rig.heap(D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 1);
    rig.device->CreateRenderTargetView(target, nullptr, rig.cpu(views, 0));
    ID3D12RootSignature *root = make_root(rig, {}, {});
    D3D12_GRAPHICS_PIPELINE_STATE_DESC desc = usual_state(root);
    desc.VS = CODE(vs_coloured), desc.PS = CODE(ps_coloured), desc.InputLayout = {layout, 2};
    ID3D12PipelineState *front = nullptr, *back = nullptr;
    OK(rig.device->CreateGraphicsPipelineState(&desc, IID_PPV_ARGS(&front)));
    desc.RasterizerState.CullMode = D3D12_CULL_MODE_FRONT;
    OK(rig.device->CreateGraphicsPipelineState(&desc, IID_PPV_ARGS(&back)));
    D3D12_CPU_DESCRIPTOR_HANDLE view = rig.cpu(views, 0);
    D3D12_VERTEX_BUFFER_VIEW stream = {vertices->GetGPUVirtualAddress(), sizeof corners, sizeof corners[0]};
    for (ID3D12PipelineState *state : {front, back}) {
        rig.list->ClearRenderTargetView(view, black, 0, nullptr);
        rig.list->OMSetRenderTargets(1, &view, FALSE, nullptr);
        rig.list->SetGraphicsRootSignature(root);
        rig.list->SetPipelineState(state);
        full_view(rig, 64, 64);
        rig.list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        rig.list->IASetVertexBuffers(0, 1, &stream);
        draw_from_buffer(rig, D3D12_INDIRECT_ARGUMENT_TYPE_DRAW, D3D12_DRAW_ARGUMENTS{3, 1, 0, 0});
        Shot shot = rig.read(target, TARGET);
        shot.save(state == front ? "" : "_back");
        PIXEL(shot, 2, 2, rgba(0, 0, 0), 0);
        if (state == back) {
            PIXEL(shot, 32, 40, rgba(0, 0, 0), 0);
            continue;
        }
        PIXEL(shot, 32, 9, rgba(251, 2, 2), 12);  /* the red corner is up */
        PIXEL(shot, 54, 55, rgba(2, 249, 4), 14); /* green right */
        PIXEL(shot, 9, 55, rgba(2, 4, 249), 14);  /* blue left */
        PIXEL(shot, 32, 40, rgba(85, 85, 85), 14);
    }
    CHECK(vertices->Release() == 0); CHECK(target->Release() == 0); CHECK(views->Release() == 0);
    rig.list->ClearState(nullptr); /* lists keep their pipelines until they are reset */
    rig.run();
    CHECK(front->Release() == 0); CHECK(back->Release() == 0); CHECK(root->Release() == 0);
}

struct Textured {
    Rig &rig;
    ID3D12Resource *vertices, *indices, *picture, *tints;
    ID3D12DescriptorHeap *visible, *samplers;
    ID3D12RootSignature *root;
    D3D12_INPUT_ELEMENT_DESC layout[2] = {{"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 8, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}};

    explicit Textured(Rig &on) : rig(on)
    {
        const float corners[][4] = {{-1, 1, 0, 0}, {1, 1, 1, 0}, {-1, -1, 0, 1}, {1, -1, 1, 1}};
        const unsigned short order[] = {9, 0, 1, 2, 2, 1, 3}; /* the first is skipped */
        const UINT texels[] = {rgba(255, 0, 0), rgba(0, 255, 0), rgba(0, 0, 255), rgba(255, 255, 255)};
        float tint[128] = {1, 1, 1, 1};
        tint[64] = 0.5f, tint[65] = tint[66] = tint[67] = 1; /* the second, 256 bytes on */
        vertices = rig.buffer(sizeof corners, D3D12_HEAP_TYPE_UPLOAD, corners);
        indices = rig.buffer(sizeof order, D3D12_HEAP_TYPE_UPLOAD, order);
        tints = rig.buffer(sizeof tint, D3D12_HEAP_TYPE_UPLOAD, tint);
        picture = rig.texture(2, 2, DXGI_FORMAT_R8G8B8A8_UNORM, D3D12_RESOURCE_FLAG_NONE, 1, 1, 1, D3D12_RESOURCE_STATE_COPY_DEST);
        rig.upload(picture, 0, texels, 8);
        rig.barrier(picture, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        visible = rig.heap(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 4, true);
        samplers = rig.heap(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER, 2, true);
        ID3D12DescriptorHeap *hidden = rig.heap(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 1);
        rig.device->CreateShaderResourceView(picture, nullptr, rig.cpu(hidden, 0));
        rig.device->CopyDescriptorsSimple(1, rig.cpu(visible, 1), rig.cpu(hidden, 0), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        CHECK(hidden->Release() == 0);
        D3D12_SAMPLER_DESC sampler = {D3D12_FILTER_MIN_MAG_MIP_POINT, D3D12_TEXTURE_ADDRESS_MODE_CLAMP, D3D12_TEXTURE_ADDRESS_MODE_CLAMP, D3D12_TEXTURE_ADDRESS_MODE_CLAMP, 0, 1,
            D3D12_COMPARISON_FUNC_ALWAYS, {}, 0, D3D12_FLOAT32_MAX};
        rig.device->CreateSampler(&sampler, rig.cpu(samplers, 0));
        sampler.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
        rig.device->CreateSampler(&sampler, rig.cpu(samplers, 1));
        D3D12_DESCRIPTOR_RANGE textures = {D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0, 0, 0}, readers = {D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER, 1, 0, 0, 0};
        std::vector<D3D12_ROOT_PARAMETER> parameters(4);
        parameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS, parameters[0].Constants = {0, 0, 4};
        parameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV, parameters[1].Descriptor = {1, 0};
        parameters[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE, parameters[2].DescriptorTable = {1, &textures};
        parameters[3].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE, parameters[3].DescriptorTable = {1, &readers};
        root = make_root(rig, parameters, {});
    }
    void start()
    {
        ID3D12DescriptorHeap *heaps[] = {visible, samplers};
        D3D12_VERTEX_BUFFER_VIEW stream = {vertices->GetGPUVirtualAddress(), 64, 16};
        D3D12_INDEX_BUFFER_VIEW order = {indices->GetGPUVirtualAddress(), 14, DXGI_FORMAT_R16_UINT};
        rig.list->SetDescriptorHeaps(2, heaps);
        rig.list->SetGraphicsRootSignature(root);
        rig.list->IASetVertexBuffers(0, 1, &stream);
        rig.list->IASetIndexBuffer(&order);
        rig.list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        rig.list->SetGraphicsRootDescriptorTable(2, rig.gpu(visible, 1));
    }
    void quad(float x, float y, float depth, float scale, UINT tint, UINT sampler)
    {
        const float place[] = {x, y, depth, scale};
        rig.list->SetGraphicsRoot32BitConstants(0, 4, place, 0);
        rig.list->SetGraphicsRootConstantBufferView(1, tints->GetGPUVirtualAddress() + tint * 256);
        rig.list->SetGraphicsRootDescriptorTable(3, rig.gpu(samplers, sampler));
        if (quads++ % 2) draw_from_buffer(rig, D3D12_INDIRECT_ARGUMENT_TYPE_DRAW_INDEXED, D3D12_DRAW_INDEXED_ARGUMENTS{6, 1, 1, 0, 0});
        else rig.list->DrawIndexedInstanced(6, 1, 1, 0, 0);
    }
    int quads = 0;
    ~Textured()
    {
        rig.run();
        CHECK(vertices->Release() == 0); CHECK(indices->Release() == 0); CHECK(picture->Release() == 0); CHECK(tints->Release() == 0);
        CHECK(visible->Release() == 0); CHECK(samplers->Release() == 0); CHECK(root->Release() == 0);
    }
};

/* Two textured squares, near ones over far ones: tables, root constants, a root buffer, samplers, indices and depth. */
static void textured()
{
    Rig rig;
    ID3D12Resource *target = rig.texture(64, 64, DXGI_FORMAT_R8G8B8A8_UNORM, AS_TARGET, 1, 1, 1, TARGET);
    ID3D12Resource *deep = rig.texture(64, 64, DXGI_FORMAT_D32_FLOAT, AS_DEPTH, 1, 1, 1, D3D12_RESOURCE_STATE_DEPTH_WRITE);
    ID3D12DescriptorHeap *views = rig.heap(D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 1), *depths = rig.heap(D3D12_DESCRIPTOR_HEAP_TYPE_DSV, 1);
    rig.device->CreateRenderTargetView(target, nullptr, rig.cpu(views, 0));
    rig.device->CreateDepthStencilView(deep, nullptr, rig.cpu(depths, 0));
    ID3D12PipelineState *state = nullptr;
    {
        Textured t(rig);
        D3D12_GRAPHICS_PIPELINE_STATE_DESC desc = usual_state(t.root);
        desc.VS = CODE(vs_textured), desc.PS = CODE(ps_textured), desc.InputLayout = {t.layout, 2};
        desc.DepthStencilState.DepthEnable = TRUE, desc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL, desc.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS;
        desc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
        OK(rig.device->CreateGraphicsPipelineState(&desc, IID_PPV_ARGS(&state)));
        D3D12_CPU_DESCRIPTOR_HANDLE view = rig.cpu(views, 0), depth = rig.cpu(depths, 0);
        rig.list->ClearRenderTargetView(view, black, 0, nullptr);
        rig.list->ClearDepthStencilView(depth, D3D12_CLEAR_FLAG_DEPTH, 1, 0, 0, nullptr);
        rig.list->OMSetRenderTargets(1, &view, FALSE, &depth);
        t.start();
        rig.list->SetPipelineState(state);
        full_view(rig, 64, 64);
        t.quad(-0.5f, 0, 0.25f, 0.5f, 0, 0); /* near, x 0 to 32, y 16 to 48 */
        t.quad(0, 0, 0.75f, 0.75f, 1, 0);    /* far, 8 to 56, with half the red */
        Shot shot = rig.read(target, TARGET);
        shot.save();
        PIXEL(shot, 4, 20, rgba(255, 0, 0), 0);    /* near: red, green over blue, white */
        PIXEL(shot, 28, 20, rgba(0, 255, 0), 0);
        PIXEL(shot, 4, 44, rgba(0, 0, 255), 0);
        PIXEL(shot, 28, 44, rgba(255, 255, 255), 0);
        PIXEL(shot, 12, 10, rgba(128, 0, 0), 1);   /* far, above the near one */
        PIXEL(shot, 50, 20, rgba(0, 255, 0), 0);
        PIXEL(shot, 50, 50, rgba(128, 255, 255), 1);
        PIXEL(shot, 60, 60, rgba(0, 0, 0), 0);
        std::vector<unsigned char> raw = rig.bytes(deep, 0, D3D12_RESOURCE_STATE_DEPTH_WRITE);
        auto depth_at = [&](UINT x, UINT y) { float value; memcpy(&value, &raw[(y * 64 + x) * 4], 4); return value; };
        CHECK(depth_at(4, 20) == 0.25f); CHECK(depth_at(50, 50) == 0.75f); CHECK(depth_at(60, 60) == 1);
        /* Between two texels, the other sampler mixes them. */
        rig.list->ClearRenderTargetView(view, black, 0, nullptr);
        rig.list->ClearDepthStencilView(depth, D3D12_CLEAR_FLAG_DEPTH, 1, 0, 0, nullptr);
        rig.list->OMSetRenderTargets(1, &view, FALSE, &depth);
        t.start();
        rig.list->SetPipelineState(state);
        full_view(rig, 64, 64);
        t.quad(0, 0, 0.5f, 1, 0, 1);
        shot = rig.read(target, TARGET);
        shot.save("_linear");
        PIXEL(shot, 2, 2, rgba(255, 0, 0), 0);
        PIXEL(shot, 32, 2, rgba(128, 128, 0), 6);
        PIXEL(shot, 32, 32, rgba(128, 128, 128), 8);
    }
    CHECK(target->Release() == 0); CHECK(deep->Release() == 0); CHECK(views->Release() == 0); CHECK(depths->Release() == 0); CHECK(state->Release() == 0);
}

/* A shader with no vertex buffer, instances with a start, blending, a scissor, a stencil mask and an empty descriptor. */
static void state()
{
    Rig rig;
    ID3D12Resource *target = rig.texture(64, 64, DXGI_FORMAT_R8G8B8A8_UNORM, AS_TARGET, 1, 1, 1, TARGET);
    ID3D12Resource *deep = rig.texture(64, 64, DXGI_FORMAT_D24_UNORM_S8_UINT, AS_DEPTH, 1, 1, 1, D3D12_RESOURCE_STATE_DEPTH_WRITE);
    ID3D12DescriptorHeap *views = rig.heap(D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 1), *depths = rig.heap(D3D12_DESCRIPTOR_HEAP_TYPE_DSV, 1);
    rig.device->CreateRenderTargetView(target, nullptr, rig.cpu(views, 0));
    rig.device->CreateDepthStencilView(deep, nullptr, rig.cpu(depths, 0));
    D3D12_CPU_DESCRIPTOR_HANDLE view = rig.cpu(views, 0), depth = rig.cpu(depths, 0);
    ID3D12PipelineState *numbered = nullptr, *blended = nullptr;
    {
        Textured t(rig);
        D3D12_GRAPHICS_PIPELINE_STATE_DESC desc = usual_state(t.root);
        desc.VS = CODE(vs_numbered), desc.PS = CODE(ps_coloured), desc.DSVFormat = DXGI_FORMAT_D24_UNORM_S8_UINT;
        desc.DepthStencilState.StencilEnable = TRUE, desc.DepthStencilState.StencilReadMask = desc.DepthStencilState.StencilWriteMask = 255;
        desc.DepthStencilState.FrontFace = desc.DepthStencilState.BackFace = {D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_REPLACE, D3D12_COMPARISON_FUNC_ALWAYS};
        OK(rig.device->CreateGraphicsPipelineState(&desc, IID_PPV_ARGS(&numbered)));
        desc.VS = CODE(vs_textured), desc.PS = CODE(ps_textured), desc.InputLayout = {t.layout, 2};
        desc.DepthStencilState.FrontFace.StencilFunc = D3D12_COMPARISON_FUNC_EQUAL, desc.DepthStencilState.FrontFace.StencilPassOp = D3D12_STENCIL_OP_KEEP;
        desc.BlendState.RenderTarget[0].BlendEnable = TRUE;
        desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_BLEND_FACTOR, desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_BLEND_FACTOR;
        OK(rig.device->CreateGraphicsPipelineState(&desc, IID_PPV_ARGS(&blended)));
        rig.list->ClearRenderTargetView(view, black, 0, nullptr);
        rig.list->ClearDepthStencilView(depth, D3D12_CLEAR_FLAG_DEPTH | D3D12_CLEAR_FLAG_STENCIL, 1, 3, 0, nullptr);
        rig.list->OMSetRenderTargets(1, &view, FALSE, &depth);
        t.start();
        full_view(rig, 64, 64);
        rig.list->SetPipelineState(numbered);
        rig.list->OMSetStencilRef(9);
        rig.list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        rig.list->DrawInstanced(4, 2, 0, 0); /* 0 to 16 yellow, 32 to 48 blue, both to y 16 */
        rig.list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        rig.list->SetPipelineState(blended);
        const float half[4] = {0.5f, 0.5f, 0.5f, 0.5f};
        rig.list->OMSetBlendFactor(half);
        D3D12_RECT rect = {8, 0, 40, 64};
        rig.list->RSSetScissorRects(1, &rect);
        t.quad(0, 0, 0.5f, 1, 0, 0); /* only where the stencil is 9 */
        Shot shot = rig.read(target, TARGET);
        shot.save();
        PIXEL(shot, 4, 8, rgba(255, 255, 0), 0);
        PIXEL(shot, 12, 8, rgba(255, 128, 0), 1);
        PIXEL(shot, 20, 8, rgba(0, 0, 0), 0);
        PIXEL(shot, 36, 8, rgba(0, 128, 128), 1);
        PIXEL(shot, 44, 8, rgba(0, 0, 255), 0);
        PIXEL(shot, 12, 20, rgba(0, 0, 0), 0);
        std::vector<unsigned char> stencil = rig.bytes(deep, 1, D3D12_RESOURCE_STATE_DEPTH_WRITE);
        CHECK(stencil[8 * 64 + 12] == 9); CHECK(stencil[8 * 64 + 20] == 3);

        /* An empty descriptor reads zeros. */
        rig.device->CreateShaderResourceView(nullptr, nullptr, rig.cpu(t.visible, 1));
        rig.list->OMSetRenderTargets(1, &view, FALSE, &depth);
        t.start();
        full_view(rig, 64, 64);
        rig.list->SetPipelineState(blended);
        const float ones[4] = {1, 1, 1, 1};
        rig.list->OMSetBlendFactor(ones);
        rig.list->OMSetStencilRef(9);
        t.quad(0, 0, 0.5f, 1, 0, 0);
        shot = rig.read(target, TARGET);
        PIXEL(shot, 4, 8, 0u, 0);
        PIXEL(shot, 20, 8, rgba(0, 0, 0), 0);
    }
    CHECK(target->Release() == 0); CHECK(deep->Release() == 0); CHECK(views->Release() == 0); CHECK(depths->Release() == 0);
    CHECK(numbered->Release() == 0); CHECK(blended->Release() == 0);
}

/* Four samples a pixel, resolved: the slanted edge has mixed pixels. */
static void multisample()
{
    Rig rig;
    const float corners[][7] = {{-1, 1, 0.5f, 1, 1, 1, 1}, {1, 1, 0.5f, 1, 1, 1, 1}, {-1, -0.9f, 0.5f, 1, 1, 1, 1}};
    const D3D12_INPUT_ELEMENT_DESC layout[] = {{"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}};
    ID3D12Resource *vertices = rig.buffer(sizeof corners, D3D12_HEAP_TYPE_UPLOAD, corners);
    ID3D12Resource *many = rig.texture(64, 64, DXGI_FORMAT_R8G8B8A8_UNORM, AS_TARGET, 1, 1, 4, TARGET);
    ID3D12Resource *one = rig.texture(64, 64, DXGI_FORMAT_R8G8B8A8_UNORM, D3D12_RESOURCE_FLAG_NONE, 1, 1, 1, D3D12_RESOURCE_STATE_RESOLVE_DEST);
    ID3D12DescriptorHeap *views = rig.heap(D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 1);
    rig.device->CreateRenderTargetView(many, nullptr, rig.cpu(views, 0));
    ID3D12RootSignature *root = make_root(rig, {}, {});
    D3D12_GRAPHICS_PIPELINE_STATE_DESC desc = usual_state(root);
    desc.VS = CODE(vs_coloured), desc.PS = CODE(ps_coloured), desc.InputLayout = {layout, 2}, desc.SampleDesc.Count = 4;
    ID3D12PipelineState *made = nullptr;
    OK(rig.device->CreateGraphicsPipelineState(&desc, IID_PPV_ARGS(&made)));
    D3D12_CPU_DESCRIPTOR_HANDLE view = rig.cpu(views, 0);
    D3D12_VERTEX_BUFFER_VIEW stream = {vertices->GetGPUVirtualAddress(), sizeof corners, sizeof corners[0]};
    rig.list->ClearRenderTargetView(view, black, 0, nullptr);
    rig.list->OMSetRenderTargets(1, &view, FALSE, nullptr);
    rig.list->SetGraphicsRootSignature(root);
    rig.list->SetPipelineState(made);
    full_view(rig, 64, 64);
    rig.list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    rig.list->IASetVertexBuffers(0, 1, &stream);
    rig.list->DrawInstanced(3, 1, 0, 0);
    rig.barrier(many, TARGET, D3D12_RESOURCE_STATE_RESOLVE_SOURCE);
    rig.list->ResolveSubresource(one, 0, many, 0, DXGI_FORMAT_R8G8B8A8_UNORM);
    Shot shot = rig.read(one, D3D12_RESOURCE_STATE_RESOLVE_DEST);
    shot.save();
    PIXEL(shot, 4, 4, rgba(255, 255, 255), 0);
    PIXEL(shot, 60, 60, rgba(0, 0, 0), 0);
    UINT mixed = 0;
    for (UINT p : shot.pixels) mixed += (p & 255) > 0 && (p & 255) < 255;
    CHECK(mixed > 20 && mixed < 130);
    CHECK(vertices->Release() == 0); CHECK(many->Release() == 0); CHECK(one->Release() == 0); CHECK(views->Release() == 0);
    CHECK(made->Release() == 0); CHECK(root->Release() == 0);
}

const Case drawing_cases[] = {{"triangle", triangle}, {"textured", textured}, {"state", state}, {"multisample", multisample}, {nullptr, nullptr}};
