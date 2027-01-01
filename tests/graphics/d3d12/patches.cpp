/* Hull and domain shaders. No compiler here makes them, so they are put together from the tokens that Microsoft documents (d3d11TokenizedProgramFormat). */
#include "check.h"
#include "dxbc.h"
#include "hlsl_compile.h"

#include <string>

namespace {
using Bytes = std::vector<uint8_t>;
using Words = std::vector<uint32_t>;

/* What an instruction names: a register of a kind, with up to two numbers. */
enum : uint32_t { TEMP = 0, INPUT = 1, OUTPUT = 2, NUMBERS = 4, CONSTANTS = 8, CORNER = 25, PLACE = 28 };
Words operand(uint32_t how, uint32_t kind, std::initializer_list<uint32_t> at)
{
    Words all = {2 | how | kind << 12 | uint32_t(at.size()) << 20};
    all.insert(all.end(), at);
    return all;
}
Words to(uint32_t kind, uint32_t at, uint32_t channels = 15) { return operand(channels << 4, kind, {at}); }
Words from(uint32_t kind, std::initializer_list<uint32_t> at, uint32_t order = 0xe4) { return operand(1 << 2 | order << 4, kind, at); }
Words one(uint32_t kind, std::initializer_list<uint32_t> at, uint32_t channel) { return operand(2 << 2 | channel << 4, kind, at); }

struct Code {
    Words words;
    Code(uint32_t program) : words{program << 16 | 0x50, 0} {}
    void put(uint32_t what, std::initializer_list<Words> parts = {}, uint32_t more = 0) /* more: what an instruction holds beside its operands */
    {
        const size_t begin = words.size();
        words.push_back(0);
        for (const Words &part : parts) words.insert(words.end(), part.begin(), part.end());
        words[begin] = what | more << 11 | uint32_t(words.size() - begin) << 24;
    }
    Bytes bytes()
    {
        put(62); /* ret */
        words[1] = uint32_t(words.size());
        Bytes all;
        for (uint32_t word : words) dxbc_add(all, word);
        return all;
    }
};

struct Element { const char *name; uint32_t index, system, at, channels; };
Bytes signature(const std::vector<Element> &all)
{
    Bytes out, texts;
    dxbc_add(out, uint32_t(all.size())), dxbc_add(out, 8);
    for (const Element &e : all) {
        for (uint32_t word : {uint32_t(8 + 24 * all.size() + texts.size()), e.index, e.system, 3u, e.at, e.channels | e.channels << 8}) dxbc_add(out, word);
        texts.insert(texts.end(), e.name, e.name + strlen(e.name) + 1);
    }
    out.insert(out.end(), texts.begin(), texts.end());
    while (out.size() % 4) out.push_back(0xab);
    return out;
}
Bytes part(const char *name, const Bytes &data)
{
    Bytes all(name, name + 4);
    dxbc_add(all, uint32_t(data.size()));
    all.insert(all.end(), data.begin(), data.end());
    return all;
}
const std::vector<Element> corners = {{"CORNER", 0, 0, 0, 15}},
    factors = {{"SV_TessFactor", 0, 13, 0, 1}, {"SV_TessFactor", 1, 13, 1, 1}, {"SV_TessFactor", 2, 13, 2, 1}, {"SV_InsideTessFactor", 0, 14, 3, 1}};

/* The corners go through as they are, and every edge is cut into as many pieces as cb0[0].x says. */
Bytes hull()
{
    Code c(3);
    c.put(113); /* hs_decls */
    c.put(147, {}, 3), c.put(148, {}, 3); /* three corners in and out */
    c.put(149, {}, 2), c.put(150, {}, 1), c.put(151, {}, 3); /* a triangle, whole numbers of pieces, clockwise */
    c.put(89, {from(CONSTANTS, {0, 1})}); /* dcl_constantbuffer cb0[1] */
    for (uint32_t i = 0; i < 4; ++i) {
        c.put(115); /* hs_fork_phase */
        c.put(103, {to(OUTPUT, i, 1), {17 + i}}); /* dcl_output_siv: one edge, or the inside */
        c.put(54, {to(OUTPUT, i, 1), one(CONSTANTS, {0, 0}, 0)});
        if (i < 3) c.put(62);
    }
    return dxbc_container({part("ISGN", signature(corners)), part("OSGN", signature(corners)), part("PCSG", signature(factors)), part("SHEX", c.bytes())});
}

/* Points between the corners are pushed out from the middle: x, y * (1 + 4 * (uv + vw + wu)). */
Bytes domain()
{
    Code c(4);
    c.put(147, {}, 3), c.put(149, {}, 2);
    c.put(95, {operand(7 << 4, PLACE, {})}); /* dcl_input vDomain.xyz */
    c.put(95, {operand(15 << 4, CORNER, {3, 0})});
    c.put(103, {to(OUTPUT, 0), {1}}); /* dcl_output_siv o0, position */
    c.put(104, {{2}}); /* dcl_temps */
    c.put(56, {to(TEMP, 0), from(PLACE, {}, 0x00), from(CORNER, {0, 0})}); /* mul r0, vDomain.x, corner 0 */
    c.put(50, {to(TEMP, 0), from(PLACE, {}, 0x55), from(CORNER, {1, 0}), from(TEMP, {0})}); /* mad */
    c.put(50, {to(TEMP, 0), from(PLACE, {}, 0xaa), from(CORNER, {2, 0}), from(TEMP, {0})});
    c.put(16, {to(TEMP, 1, 1), from(PLACE, {}), from(PLACE, {}, 0x09)}); /* dp3 r1.x, vDomain.xyz, vDomain.yzx */
    const uint32_t four = 0x40800000, half = 0x3f800000;
    const Words fours = {2 | 1 << 2 | 0xe4 << 4 | NUMBERS << 12, four, four, 0, 0}, ones = {2 | 1 << 2 | 0xe4 << 4 | NUMBERS << 12, half, half, half, half};
    c.put(50, {to(TEMP, 1), from(TEMP, {1}, 0x00), fours, ones});
    c.put(56, {to(OUTPUT, 0), from(TEMP, {0}), from(TEMP, {1})});
    return dxbc_container({part("ISGN", signature(corners)), part("OSGN", signature({{"SV_Position", 0, 1, 0, 15}})), part("PCSG", signature(factors)), part("SHEX", c.bytes())});
}

Bytes from_text(const char *source, const char *entry, const char *profile)
{
    Bytes shader;
    std::string error;
    if (!hlsl_compile10(source, entry, profile, shader, error)) fprintf(stderr, "%s: %s\n", entry, error.c_str()), ++failures;
    return shader;
}

void patches()
{
    Rig rig;
    const char source[] = "float4 corner(float4 at : CORNER) : CORNER { return at; }\ncbuffer Paint : register(b0) { float4 paint; };\n"
        "float4 painted(float4 at : SV_Position) : SV_Target { return paint; }\n";
    const Bytes vs = from_text(source, "corner", "vs_5_0"), hs = hull(), ds = domain(), ps = from_text(source, "painted", "ps_5_0");
    const float places[][4] = {{0, 0.4f, 0.5f, 1}, {0.4f, -0.4f, 0.5f, 1}, {-0.4f, -0.4f, 0.5f, 1}};
    ID3D12Resource *vertices = rig.buffer(sizeof places, D3D12_HEAP_TYPE_UPLOAD, places), *target = rig.texture(64, 64, DXGI_FORMAT_R8G8B8A8_UNORM, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET, 1, 1, 1, D3D12_RESOURCE_STATE_RENDER_TARGET);
    ID3D12DescriptorHeap *views = rig.heap(D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 1);
    rig.device->CreateRenderTargetView(target, nullptr, rig.cpu(views, 0));
    /* b0 is one thing for the hull shader and another for the pixel shader. */
    std::vector<D3D12_ROOT_PARAMETER> parameters(2);
    parameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS, parameters[0].Constants = {0, 0, 4}, parameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_HULL;
    parameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS, parameters[1].Constants = {0, 0, 4}, parameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    ID3D12RootSignature *root = make_root(rig, parameters, {});
    const D3D12_INPUT_ELEMENT_DESC layout = {"CORNER", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0};
    D3D12_GRAPHICS_PIPELINE_STATE_DESC desc = usual_state(root);
    desc.VS = {vs.data(), vs.size()}, desc.HS = {hs.data(), hs.size()}, desc.DS = {ds.data(), ds.size()}, desc.PS = {ps.data(), ps.size()}, desc.InputLayout = {&layout, 1};
    ID3D12PipelineState *state = nullptr, *none = nullptr;
    IS(rig.device->CreateGraphicsPipelineState(&desc, IID_PPV_ARGS(&none)), E_INVALIDARG); /* it is not for triangles */
    desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_PATCH;
    OK(rig.device->CreateGraphicsPipelineState(&desc, IID_PPV_ARGS(&state)));
    desc.DS = {};
    IS(rig.device->CreateGraphicsPipelineState(&desc, IID_PPV_ARGS(&none)), E_INVALIDARG);
    if (state) for (const float pieces : {1.f, 16.f}) {
        const float black[4] = {0, 0, 0, 1}, count[4] = {pieces}, paint[4] = {1, 0.5f, 0, 1};
        const D3D12_CPU_DESCRIPTOR_HANDLE view = rig.cpu(views, 0);
        const D3D12_VERTEX_BUFFER_VIEW stream = {vertices->GetGPUVirtualAddress(), sizeof places, sizeof places[0]};
        rig.list->ClearRenderTargetView(view, black, 0, nullptr);
        rig.list->OMSetRenderTargets(1, &view, FALSE, nullptr);
        rig.list->SetGraphicsRootSignature(root);
        rig.list->SetPipelineState(state);
        rig.list->SetGraphicsRoot32BitConstants(0, 4, count, 0);
        rig.list->SetGraphicsRoot32BitConstants(1, 4, paint, 0);
        full_view(rig, 64, 64);
        rig.list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_3_CONTROL_POINT_PATCHLIST);
        rig.list->IASetVertexBuffers(0, 1, &stream);
        rig.list->DrawInstanced(3, 1, 0, 0);
        const Shot shot = rig.read(target, D3D12_RESOURCE_STATE_RENDER_TARGET);
        shot.save(pieces > 1 ? "_many" : "_one");
        const UINT orange = rgba(255, 128, 0), behind = rgba(0, 0, 0);
        PIXEL(shot, 32, 34, orange, 2); /* in the triangle itself */
        PIXEL(shot, 32, 52, pieces > 1 ? orange : behind, 2); /* under it, where only its pushed out edge comes */
        PIXEL(shot, 21, 31, pieces > 1 ? orange : behind, 2); /* and left of it */
        PIXEL(shot, 2, 2, behind, 0);
        PIXEL(shot, 32, 60, behind, 0);
    }
    CHECK(vertices->Release() == 0); CHECK(target->Release() == 0); CHECK(views->Release() == 0);
    rig.list->ClearState(nullptr);
    rig.run();
    CHECK(!state || state->Release() == 0); CHECK(root->Release() == 0);
}
} // namespace

const Case patch_cases[] = {{"patches", patches}, {nullptr, nullptr}};
