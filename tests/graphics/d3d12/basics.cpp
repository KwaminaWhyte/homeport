#include "check.h"
#include "shaders.h"

#include <SDL3/SDL.h>
#include <dxgi.h>
#include <stdlib.h>
#include <string>

/* A target is cleared, all of it and a part, and read back through a readback heap. */
static void clear()
{
    Rig rig;
    ID3D12Resource *target = rig.texture(64, 48, DXGI_FORMAT_R8G8B8A8_UNORM, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET, 1, 1, 1, D3D12_RESOURCE_STATE_RENDER_TARGET);
    ID3D12DescriptorHeap *views = rig.heap(D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 2);
    rig.device->CreateRenderTargetView(target, nullptr, rig.cpu(views, 1));
    PIXEL(rig.read(target, D3D12_RESOURCE_STATE_RENDER_TARGET), 5, 5, 0u, 0); /* new resources hold zeros */
    const float blue[4] = {0, 0.25f, 1, 1}, red[4] = {1, 0, 0, 0.5f};
    const D3D12_RECT part = {16, 8, 32, 24};
    rig.list->ClearRenderTargetView(rig.cpu(views, 1), blue, 0, nullptr);
    rig.list->ClearRenderTargetView(rig.cpu(views, 1), red, 1, &part);
    Shot shot = rig.read(target, D3D12_RESOURCE_STATE_RENDER_TARGET);
    shot.save();
    PIXEL(shot, 0, 0, rgba(0, 64, 255), 1);
    PIXEL(shot, 63, 47, rgba(0, 64, 255), 1);
    PIXEL(shot, 15, 8, rgba(0, 64, 255), 1);
    PIXEL(shot, 16, 8, rgba(255, 0, 0, 128), 1);
    PIXEL(shot, 31, 23, rgba(255, 0, 0, 128), 1);
    PIXEL(shot, 32, 24, rgba(0, 64, 255), 1);
    CHECK(views->Release() == 0);
    CHECK(target->Release() == 0);
}

/* Boxes, mip levels, layers, block formats and whole resources. */
static void copies()
{
    Rig rig;
    std::vector<UINT> picture(32 * 32);
    for (UINT i = 0; i < picture.size(); ++i) picture[i] = rgba(i % 32 * 8, i / 32 * 8, 7);
    ID3D12Resource *a = rig.texture(32, 32, DXGI_FORMAT_R8G8B8A8_UNORM, D3D12_RESOURCE_FLAG_NONE, 2, 3), *b = rig.texture(32, 32, DXGI_FORMAT_R8G8B8A8_UNORM, D3D12_RESOURCE_FLAG_NONE, 2, 3);
    rig.upload(a, 0, picture.data(), 128);
    std::vector<UINT> small(8 * 8, rgba(9, 8, 7));
    rig.upload(a, 5, small.data(), 32); /* the last level of the second layer */
    D3D12_TEXTURE_COPY_LOCATION from = {a, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX, {}}, to = {b, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX, {}};
    from.SubresourceIndex = 0, to.SubresourceIndex = 4; /* 16 by 16 in the second layer */
    D3D12_BOX box = {8, 16, 0, 12, 20, 1};
    rig.list->CopyTextureRegion(&to, 2, 3, 0, &from, &box);
    Shot shot = rig.read(b, D3D12_RESOURCE_STATE_COMMON, 4);
    CHECK(shot.width == 16);
    PIXEL(shot, 2, 3, rgba(64, 128, 7), 0);
    PIXEL(shot, 5, 6, rgba(88, 152, 7), 0);
    PIXEL(shot, 6, 6, 0u, 0);
    PIXEL(shot, 1, 3, 0u, 0);
    rig.list->CopyResource(b, a);
    PIXEL(rig.read(b, D3D12_RESOURCE_STATE_COMMON, 0), 31, 1, rgba(248, 8, 7), 0);
    PIXEL(rig.read(b, D3D12_RESOURCE_STATE_COMMON, 5), 7, 7, rgba(9, 8, 7), 0);
    CHECK(a->Release() == 0);
    CHECK(b->Release() == 0);

    ID3D12Resource *blocks = rig.texture(12, 12, DXGI_FORMAT_BC1_UNORM, D3D12_RESOURCE_FLAG_NONE, 1, 4); /* the levels of 3 and 1 are cut blocks */
    const unsigned char block[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    CHECK(rig.bytes(blocks, 0, D3D12_RESOURCE_STATE_COMMON) == std::vector<unsigned char>(72));
    rig.upload(blocks, 3, block, 8);
    CHECK(rig.bytes(blocks, 3, D3D12_RESOURCE_STATE_COMMON) == std::vector<unsigned char>(block, block + 8));
    CHECK(blocks->Release() == 0);

    const UINT numbers[4] = {1, 2, 3, 4};
    ID3D12Resource *up = rig.buffer(16, D3D12_HEAP_TYPE_UPLOAD, numbers), *down = rig.buffer(16, D3D12_HEAP_TYPE_READBACK);
    rig.list->CopyBufferRegion(down, 4, up, 8, 8);
    rig.run();
    UINT *got = nullptr;
    OK(down->Map(0, nullptr, reinterpret_cast<void **>(&got)));
    CHECK(got[0] == 0 && got[1] == 3 && got[2] == 4 && got[3] == 0);
    CHECK(up->Release() == 0);
    CHECK(down->Release() == 0);
}

/* The queue waits for a fence that the program signals later, and one queue waits for another. */
static void fences()
{
    Rig rig;
    const UINT seven = 7;
    ID3D12Resource *up = rig.buffer(4, D3D12_HEAP_TYPE_UPLOAD, &seven), *down = rig.buffer(4, D3D12_HEAP_TYPE_READBACK);
    volatile UINT *got = nullptr;
    OK(down->Map(0, nullptr, reinterpret_cast<void **>(const_cast<UINT **>(&got))));
    ID3D12Fence *gate = nullptr;
    OK(rig.device->CreateFence(5, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&gate)));
    CHECK(gate->GetCompletedValue() == 5);
    rig.list->CopyBufferRegion(down, 0, up, 0, 4);
    OK(rig.list->Close());
    OK(rig.queue->Wait(gate, 6));
    ID3D12CommandList *lists[] = {rig.list};
    rig.queue->ExecuteCommandLists(1, lists);
    OK(rig.queue->Signal(rig.fence, ++rig.fence_value));
    OK(rig.fence->SetEventOnCompletion(rig.fence_value, rig.event));
    CHECK(WaitForSingleObject(rig.event, 50) == WAIT_TIMEOUT);
    CHECK(*got == 0);
    D3D12_COMMAND_QUEUE_DESC desc = {};
    desc.Type = D3D12_COMMAND_LIST_TYPE_COPY;
    ID3D12CommandQueue *other = nullptr;
    OK(rig.device->CreateCommandQueue(&desc, IID_PPV_ARGS(&other)));
    OK(other->Signal(gate, 6));
    CHECK(WaitForSingleObject(rig.event, 10000) == WAIT_OBJECT_0);
    CHECK(*got == 7);
    OK(rig.fence->SetEventOnCompletion(rig.fence_value, nullptr)); /* without an event it waits here */
    OK(rig.list->Reset(rig.allocator, nullptr));
    CHECK(other->Release() == 0);
    rig.wait();
    CHECK(gate->Release() == 0);
    CHECK(up->Release() == 0);
    CHECK(down->Release() == 0);
}

template <class Data> static HRESULT ask(Rig &rig, D3D12_FEATURE feature, Data *data) { return rig.device->CheckFeatureSupport(feature, data, sizeof *data); }

static void features()
{
    Rig rig;
    D3D12_FEATURE_DATA_D3D12_OPTIONS options;
    IS(ask(rig, D3D12_FEATURE_D3D12_OPTIONS, &options), S_OK);
    CHECK(options.TypedUAVLoadAdditionalFormats);
    CHECK(options.ResourceBindingTier == D3D12_RESOURCE_BINDING_TIER_1 && !options.ROVsSupported && options.TiledResourcesTier == D3D12_TILED_RESOURCES_TIER_NOT_SUPPORTED);
    IS(rig.device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS, &options, 4), E_INVALIDARG);
    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_12_0, D3D_FEATURE_LEVEL_11_0}, newer[] = {D3D_FEATURE_LEVEL_12_1};
    D3D12_FEATURE_DATA_FEATURE_LEVELS level = {2, levels, D3D_FEATURE_LEVEL(0)};
    IS(ask(rig, D3D12_FEATURE_FEATURE_LEVELS, &level), S_OK);
    CHECK(level.MaxSupportedFeatureLevel == D3D_FEATURE_LEVEL_11_0);
    level = {1, newer, D3D_FEATURE_LEVEL(0)};
    CHECK(FAILED(ask(rig, D3D12_FEATURE_FEATURE_LEVELS, &level)));
    D3D12_FEATURE_DATA_SHADER_MODEL model = {D3D_SHADER_MODEL_6_6};
    IS(ask(rig, D3D12_FEATURE_SHADER_MODEL, &model), S_OK);
    CHECK(model.HighestShaderModel == D3D_SHADER_MODEL_6_0);
    D3D12_FEATURE_DATA_FORMAT_SUPPORT format = {DXGI_FORMAT_R8G8B8A8_UNORM, D3D12_FORMAT_SUPPORT1_NONE, D3D12_FORMAT_SUPPORT2_NONE};
    IS(ask(rig, D3D12_FEATURE_FORMAT_SUPPORT, &format), S_OK);
    CHECK((format.Support1 & D3D12_FORMAT_SUPPORT1_RENDER_TARGET) && (format.Support1 & D3D12_FORMAT_SUPPORT1_SHADER_SAMPLE) && (format.Support1 & D3D12_FORMAT_SUPPORT1_DISPLAY));
    CHECK((format.Support2 & D3D12_FORMAT_SUPPORT2_UAV_TYPED_LOAD) && (format.Support2 & D3D12_FORMAT_SUPPORT2_UAV_TYPED_STORE));
    format.Format = DXGI_FORMAT_D32_FLOAT;
    IS(ask(rig, D3D12_FEATURE_FORMAT_SUPPORT, &format), S_OK);
    CHECK((format.Support1 & D3D12_FORMAT_SUPPORT1_DEPTH_STENCIL) && !(format.Support1 & D3D12_FORMAT_SUPPORT1_RENDER_TARGET));
    D3D12_FEATURE_DATA_MULTISAMPLE_QUALITY_LEVELS samples = {DXGI_FORMAT_R8G8B8A8_UNORM, 4, D3D12_MULTISAMPLE_QUALITY_LEVELS_FLAG_NONE, 0};
    IS(ask(rig, D3D12_FEATURE_MULTISAMPLE_QUALITY_LEVELS, &samples), S_OK);
    CHECK(samples.NumQualityLevels == 1);
    samples.SampleCount = 32;
    IS(ask(rig, D3D12_FEATURE_MULTISAMPLE_QUALITY_LEVELS, &samples), S_OK);
    CHECK(samples.NumQualityLevels == 0);
    IS(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_ID3D12Device, nullptr), S_FALSE);
    void *none = &none;
    IS(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_12_0, IID_ID3D12Device, &none), DXGI_ERROR_UNSUPPORTED);
    CHECK(!none);
    ID3D12Device5 *later = nullptr;
    IS(rig.device->QueryInterface(IID_PPV_ARGS(&later)), E_NOINTERFACE);
}

/* What this layer lacks must fail, and a list with such a call must neither close nor run. */
static void refusals()
{
    Rig rig;
    void *none = nullptr;
    D3D12_QUERY_HEAP_DESC queries = {D3D12_QUERY_HEAP_TYPE_PIPELINE_STATISTICS, 1, 0}; /* Metal has none */
    IS(rig.device->CreateQueryHeap(&queries, IID_ID3D12QueryHeap, &none), E_NOTIMPL);
    D3D12_INDIRECT_ARGUMENT_DESC draw = {};
    draw.Type = D3D12_INDIRECT_ARGUMENT_TYPE_DRAW;
    D3D12_COMMAND_SIGNATURE_DESC signature = {16, 1, &draw, 0};
    IS(rig.device->CreateCommandSignature(&signature, nullptr, IID_ID3D12CommandSignature, nullptr), S_FALSE);
    signature.ByteStride = 12;
    IS(rig.device->CreateCommandSignature(&signature, nullptr, IID_ID3D12CommandSignature, &none), E_INVALIDARG);
    const D3D12_INDIRECT_ARGUMENT_DESC several[] = {{D3D12_INDIRECT_ARGUMENT_TYPE_CONSTANT_BUFFER_VIEW, {}}, draw};
    signature = {32, 2, several, 0};
    IS(rig.device->CreateCommandSignature(&signature, nullptr, IID_ID3D12CommandSignature, &none), E_NOTIMPL);
    D3D12_RESOURCE_DESC tiled = {D3D12_RESOURCE_DIMENSION_TEXTURE2D, 0, 64, 64, 1, 1, DXGI_FORMAT_R8G8B8A8_UNORM, {1, 0}, D3D12_TEXTURE_LAYOUT_64KB_UNDEFINED_SWIZZLE, D3D12_RESOURCE_FLAG_NONE};
    IS(rig.device->CreateReservedResource(&tiled, D3D12_RESOURCE_STATE_COMMON, nullptr, IID_ID3D12Resource, &none), E_NOTIMPL);
    IS(rig.device->CreateFence(0, D3D12_FENCE_FLAG_SHARED, IID_ID3D12Fence, &none), E_NOTIMPL);
    IS(rig.allocator->Reset(), E_FAIL);
    rig.list->ExecuteIndirect(nullptr, 1, nullptr, 0, nullptr, 0);
    IS(rig.list->Close(), E_INVALIDARG);
    OK(rig.allocator->Reset());
    OK(rig.list->Reset(rig.allocator, nullptr));
    rig.list->EndQuery(nullptr, D3D12_QUERY_TYPE_OCCLUSION, 0);
    IS(rig.list->Close(), E_INVALIDARG);
    IS(rig.list->Close(), E_FAIL);
    OK(rig.list->Reset(rig.allocator, nullptr));
    ID3D12Resource *small = rig.buffer(16, D3D12_HEAP_TYPE_DEFAULT);
    rig.list->CopyBufferRegion(small, 8, small, 0, 16); /* behind the end */
    IS(rig.list->Close(), E_INVALIDARG);
    OK(rig.list->Reset(rig.allocator, nullptr));
    CHECK(small->Release() == 0);
    /* A shader whose registers the root signature lacks. */
    ID3D12RootSignature *empty = make_root(rig, {}, {});
    D3D12_COMPUTE_PIPELINE_STATE_DESC compute = {};
    compute.pRootSignature = empty, compute.CS = {cs_sums, sizeof cs_sums};
    IS(rig.device->CreateComputePipelineState(&compute, IID_ID3D12PipelineState, &none), E_INVALIDARG);
    compute.CS = {vs_coloured, sizeof vs_coloured};
    IS(rig.device->CreateComputePipelineState(&compute, IID_ID3D12PipelineState, &none), E_INVALIDARG);
    compute.CS = {cs_sums, 100};
    IS(rig.device->CreateComputePipelineState(&compute, IID_ID3D12PipelineState, &none), E_INVALIDARG);
    CHECK(empty->Release() == 0);
}

/* Resources in the same place of a heap, bundles, and descriptors that outlive their resource. */
static void heaps()
{
    Rig rig;
    D3D12_RESOURCE_DESC desc = {D3D12_RESOURCE_DIMENSION_TEXTURE2D, 0, 100, 60, 1, 1, DXGI_FORMAT_R8G8B8A8_UNORM, {1, 0}, D3D12_TEXTURE_LAYOUT_UNKNOWN, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET};
    D3D12_RESOURCE_ALLOCATION_INFO info = rig.device->GetResourceAllocationInfo(0, 1, &desc);
    CHECK(info.SizeInBytes >= 65536 && info.SizeInBytes % 65536 == 0 && info.Alignment == 65536);
    D3D12_HEAP_DESC heap_desc = {info.SizeInBytes, {D3D12_HEAP_TYPE_DEFAULT, D3D12_CPU_PAGE_PROPERTY_UNKNOWN, D3D12_MEMORY_POOL_UNKNOWN, 0, 0}, 0, D3D12_HEAP_FLAG_NONE};
    ID3D12Heap *heap = nullptr;
    OK(rig.device->CreateHeap(&heap_desc, IID_PPV_ARGS(&heap)));
    ID3D12Resource *placed = nullptr;
    OK(rig.device->CreatePlacedResource(heap, 0, &desc, D3D12_RESOURCE_STATE_RENDER_TARGET, nullptr, IID_PPV_ARGS(&placed)));
    void *none = nullptr;
    IS(rig.device->CreatePlacedResource(heap, 65536 * 64, &desc, D3D12_RESOURCE_STATE_RENDER_TARGET, nullptr, IID_ID3D12Resource, &none), E_INVALIDARG);
    ID3D12DescriptorHeap *views = rig.heap(D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 1);
    rig.device->CreateRenderTargetView(placed, nullptr, rig.cpu(views, 0));
    const float green[4] = {0, 1, 0, 1};
    rig.list->ClearRenderTargetView(rig.cpu(views, 0), green, 0, nullptr);
    PIXEL(rig.read(placed, D3D12_RESOURCE_STATE_RENDER_TARGET), 99, 59, rgba(0, 255, 0), 0);
    CHECK(placed->Release() == 0);
    CHECK(heap->Release() == 0);
    ID3D12CommandAllocator *allocator = nullptr;
    ID3D12GraphicsCommandList *bundle = nullptr;
    OK(rig.device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_BUNDLE, IID_PPV_ARGS(&allocator)));
    OK(rig.device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_BUNDLE, allocator, nullptr, IID_PPV_ARGS(&bundle)));
    bundle->OMSetStencilRef(1);
    OK(bundle->Close());
    rig.list->ExecuteBundle(bundle);
    rig.run();
    OK(bundle->Reset(allocator, nullptr));
    bundle->ClearRenderTargetView(rig.cpu(views, 0), green, 0, nullptr); /* not in a bundle */
    IS(bundle->Close(), E_INVALIDARG);
    CHECK(bundle->Release() == 0);
    CHECK(allocator->Release() == 0);
    CHECK(views->Release() == 0);
}

/* What the test d3d12_smoke has left: the picture of its window, before and after it changed the size of its buffers. */
static void smoke_pictures()
{
    std::string folder = getenv("PICTURES") ? getenv("PICTURES") : ".";
    for (UINT i = 0; i < 2; ++i) {
        SDL_Surface *loaded = SDL_LoadPNG((folder + (i ? "/smoke_small.png" : "/smoke.png")).c_str()), *surface = loaded ? SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_ABGR8888) : nullptr;
        CHECK(surface);
        if (!surface) return;
        Shot shot;
        shot.width = UINT(surface->w), shot.height = UINT(surface->h);
        for (int y = 0; y < surface->h; ++y) {
            const UINT *row = reinterpret_cast<const UINT *>(static_cast<const unsigned char *>(surface->pixels) + y * surface->pitch);
            shot.pixels.insert(shot.pixels.end(), row, row + surface->w);
        }
        CHECK(shot.width == (i ? 160 : 320) && shot.height == (i ? 120 : 240));
        PIXEL(shot, 2, 2, rgba(255, 255, 0), 0);
        PIXEL(shot, shot.width / 4 - 1, shot.height / 4 - 1, rgba(255, 255, 0), 0);
        PIXEL(shot, shot.width / 4, 2, rgba(64, 128, 191), 1);
        PIXEL(shot, shot.width - 1, shot.height - 1, rgba(64, 128, 191), 1);
        SDL_DestroySurface(surface), SDL_DestroySurface(loaded);
    }
}

const Case basic_cases[] = {{"clear", clear}, {"copies", copies}, {"fences", fences}, {"features", features}, {"refusals", refusals}, {"heaps", heaps},
    {"smoke_pictures", smoke_pictures}, {nullptr, nullptr}};
