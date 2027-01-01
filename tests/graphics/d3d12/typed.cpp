/* Loads from views for writing, in the formats that TypedUAVLoadAdditionalFormats promises. */
#include "check.h"
#include "hlsl_compile.h"

#include <string>

static std::vector<uint8_t> compiled(const std::string &source, const char *entry, const char *profile)
{
    std::vector<uint8_t> shader;
    std::string error;
    if (!hlsl_compile10(source, entry, profile, shader, error)) fprintf(stderr, "%s: %s\n", entry, error.c_str()), ++failures;
    return shader;
}

struct Kind { DXGI_FORMAT format; const char *type; UINT bytes; UINT pixel[4], wanted[4]; };

static void typed_loads()
{
    Rig rig;
    /* The shader writes back what it read, with its channels in another order. */
    const Kind kinds[] = {
        {DXGI_FORMAT_R8G8B8A8_UNORM, "float4", 4, {0x04030201}, {0x01040302}}, {DXGI_FORMAT_R8G8B8A8_UINT, "uint4", 4, {0x84838281}, {0x81848382}},
        {DXGI_FORMAT_R8G8B8A8_SINT, "int4", 4, {0x84038201}, {0x01840382}}, {DXGI_FORMAT_R16G16B16A16_FLOAT, "float4", 8, {0x40003c00, 0xbc003800}, {0x38004000, 0x3c00bc00}},
        {DXGI_FORMAT_R16G16B16A16_UINT, "uint4", 8, {0xffff0001, 0x80000003}, {0x0003ffff, 0x00018000}}, {DXGI_FORMAT_R16G16B16A16_SINT, "int4", 8, {0xffff0001, 0x80000003}, {0x0003ffff, 0x00018000}},
        {DXGI_FORMAT_R32G32B32A32_FLOAT, "float4", 16, {0x3f800000, 0x40000000, 0x40400000, 0xc0800000}, {0x40000000, 0x40400000, 0xc0800000, 0x3f800000}},
        {DXGI_FORMAT_R32G32B32A32_UINT, "uint4", 16, {1, 2, 3, 0xffffffff}, {2, 3, 0xffffffff, 1}}};
    for (const Kind &kind : kinds) {
        const std::string type = kind.type;
        const std::vector<uint8_t> shader = compiled("RWTexture2D<" + type + "> image : register(u0);\nRWBuffer<" + type + "> values : register(u1);\n"
            "[numthreads(4, 4, 1)] void turn(uint3 id : SV_DispatchThreadID)\n{\n    " + type + " old = image[id.xy];\n    image[id.xy] = old.yzwx;\n"
            "    if (id.y == 0) { " + type + " other = values[id.x]; values[id.x] = other.yzwx; }\n}\n", "turn", "cs_5_0");
        if (shader.empty()) continue;
        ID3D12Resource *image = rig.texture(4, 4, kind.format, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, 1, 1, 1, D3D12_RESOURCE_STATE_COPY_DEST);
        std::vector<UINT> pixels;
        for (UINT i = 0; i < 16; ++i) pixels.insert(pixels.end(), kind.pixel, kind.pixel + kind.bytes / 4);
        rig.upload(image, 0, pixels.data(), 4 * kind.bytes);
        ID3D12Resource *from = rig.buffer(4 * kind.bytes, D3D12_HEAP_TYPE_UPLOAD, pixels.data()), *back = rig.buffer(4 * kind.bytes, D3D12_HEAP_TYPE_READBACK);
        ID3D12Resource *values = rig.buffer(4 * kind.bytes, D3D12_HEAP_TYPE_DEFAULT, nullptr, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
        rig.list->CopyBufferRegion(values, 0, from, 0, 4 * kind.bytes);
        rig.barrier(values, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        rig.barrier(image, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        ID3D12DescriptorHeap *views = rig.heap(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 2, true);
        rig.device->CreateUnorderedAccessView(image, nullptr, nullptr, rig.cpu(views, 0));
        D3D12_UNORDERED_ACCESS_VIEW_DESC view = {};
        view.Format = kind.format, view.ViewDimension = D3D12_UAV_DIMENSION_BUFFER, view.Buffer.NumElements = 4;
        rig.device->CreateUnorderedAccessView(values, nullptr, &view, rig.cpu(views, 1));
        D3D12_DESCRIPTOR_RANGE range = {D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 2, 0, 0, 0};
        std::vector<D3D12_ROOT_PARAMETER> parameters(1);
        parameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE, parameters[0].DescriptorTable = {1, &range};
        ID3D12RootSignature *root = make_root(rig, parameters, {});
        D3D12_COMPUTE_PIPELINE_STATE_DESC desc = {};
        desc.pRootSignature = root, desc.CS = {shader.data(), shader.size()};
        ID3D12PipelineState *state = nullptr;
        OK(rig.device->CreateComputePipelineState(&desc, IID_PPV_ARGS(&state)));
        rig.list->SetDescriptorHeaps(1, &views);
        rig.list->SetComputeRootSignature(root);
        rig.list->SetPipelineState(state);
        rig.list->SetComputeRootDescriptorTable(0, rig.gpu(views, 0));
        rig.list->Dispatch(1, 1, 1);
        rig.barrier(values, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
        rig.list->CopyBufferRegion(back, 0, values, 0, 4 * kind.bytes);
        const std::vector<unsigned char> got = rig.bytes(image, 0, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        void *mapped = nullptr;
        OK(back->Map(0, nullptr, &mapped));
        for (UINT i = 0; i < 16; ++i)
            if (memcmp(&got[i * kind.bytes], kind.wanted, kind.bytes)) { fprintf(stderr, "format %d: pixel %u is wrong (%08x)\n", kind.format, i, *reinterpret_cast<const UINT *>(&got[i * kind.bytes])), ++failures; break; }
        for (UINT i = 0; i < 4; ++i)
            if (memcmp(static_cast<char *>(mapped) + i * kind.bytes, kind.wanted, kind.bytes)) { fprintf(stderr, "format %d: value %u of the buffer is wrong\n", kind.format, i), ++failures; break; }
        for (IUnknown *one : std::initializer_list<IUnknown *>{image, from, back, values, views, root}) CHECK(one->Release() == 0);
        rig.run();
        CHECK(state->Release() == 0);
    }
}

const Case typed_cases[] = {{"typed_loads", typed_loads}, {nullptr, nullptr}};
