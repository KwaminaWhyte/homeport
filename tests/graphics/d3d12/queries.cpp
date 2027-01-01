/* Queries of samples and of times, and ExecuteIndirect with the number of commands in a buffer. */
#include "check.h"
#include "shaders.h"

#define CODE(shader) {shader, sizeof shader}
constexpr D3D12_RESOURCE_STATES TARGET = D3D12_RESOURCE_STATE_RENDER_TARGET;
constexpr UINT SQUARE = 256; /* pixels of each instance that vs_numbered draws on 64 x 64 */

static std::vector<UINT64> numbers(ID3D12Resource *from)
{
    void *data = nullptr;
    OK(from->Map(0, nullptr, &data));
    std::vector<UINT64> all(size_t(from->GetDesc().Width) / 8);
    memcpy(all.data(), data, all.size() * 8);
    from->Unmap(0, nullptr);
    return all;
}

static ID3D12QueryHeap *queries_of(Rig &rig, D3D12_QUERY_HEAP_TYPE type, UINT count)
{
    const D3D12_QUERY_HEAP_DESC desc = {type, count, 0};
    ID3D12QueryHeap *made = nullptr;
    OK(rig.device->CreateQueryHeap(&desc, IID_PPV_ARGS(&made)));
    return made;
}

struct Squares { /* everything bound to draw squares */
    Rig &rig;
    ID3D12Resource *target;
    ID3D12DescriptorHeap *views;
    ID3D12RootSignature *root;
    ID3D12PipelineState *state = nullptr;

    explicit Squares(Rig &on) : rig(on)
    {
        target = rig.texture(64, 64, DXGI_FORMAT_R8G8B8A8_UNORM, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET, 1, 1, 1, TARGET);
        views = rig.heap(D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 1);
        rig.device->CreateRenderTargetView(target, nullptr, rig.cpu(views, 0));
        root = make_root(rig, {}, {});
        D3D12_GRAPHICS_PIPELINE_STATE_DESC desc = usual_state(root);
        desc.VS = CODE(vs_numbered), desc.PS = CODE(ps_coloured), desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        OK(rig.device->CreateGraphicsPipelineState(&desc, IID_PPV_ARGS(&state)));
        bind();
    }
    ~Squares()
    {
        rig.run();
        CHECK(state->Release() == 0); CHECK(root->Release() == 0); CHECK(views->Release() == 0); CHECK(target->Release() == 0);
    }
    void bind()
    {
        D3D12_CPU_DESCRIPTOR_HANDLE view = rig.cpu(views, 0);
        rig.list->OMSetRenderTargets(1, &view, FALSE, nullptr);
        rig.list->SetGraphicsRootSignature(root);
        rig.list->SetPipelineState(state);
        rig.list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        full_view(rig, 64, 64);
    }
    void draw(UINT squares) { rig.list->DrawInstanced(4, squares, 0, 0); }
};

static void queries()
{
    constexpr D3D12_QUERY_TYPE COUNT = D3D12_QUERY_TYPE_OCCLUSION, ANY = D3D12_QUERY_TYPE_BINARY_OCCLUSION;
    Rig rig;
    Squares squares(rig);
    ID3D12GraphicsCommandList *&list = rig.list;
    ID3D12QueryHeap *heap = queries_of(rig, D3D12_QUERY_HEAP_TYPE_OCCLUSION, 700);
    ID3D12Resource *results = rig.buffer(700 * 8 + 16, D3D12_HEAP_TYPE_READBACK);
    list->BeginQuery(heap, COUNT, 0), squares.draw(1), list->EndQuery(heap, COUNT, 0);
    squares.draw(2); /* between queries, and counted by none */
    list->BeginQuery(heap, COUNT, 1), squares.draw(1);
    D3D12_RESOURCE_BARRIER between = {}; /* a new pass begins behind it */
    between.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
    list->ResourceBarrier(1, &between);
    squares.draw(2), list->EndQuery(heap, COUNT, 1);
    list->BeginQuery(heap, ANY, 2), squares.draw(2), list->EndQuery(heap, ANY, 2);
    list->BeginQuery(heap, ANY, 3), list->EndQuery(heap, ANY, 3);
    const D3D12_RECT away = {40, 40, 64, 64}, all = {0, 0, 64, 64};
    list->RSSetScissorRects(1, &away);
    list->BeginQuery(heap, COUNT, 4), squares.draw(2), list->EndQuery(heap, COUNT, 4);
    list->RSSetScissorRects(1, &all);
    list->BeginQuery(heap, COUNT, 5), squares.draw(1); /* two that overlap */
    list->BeginQuery(heap, COUNT, 6), squares.draw(1), list->EndQuery(heap, COUNT, 5);
    squares.draw(2), list->EndQuery(heap, COUNT, 6);
    list->ResolveQueryData(heap, COUNT, 0, 7, results, 16);
    squares.draw(1); /* what is bound stays bound */
    for (UINT i = 7; i < 700; ++i) list->BeginQuery(heap, COUNT, i), squares.draw(i % 3), list->EndQuery(heap, COUNT, i);
    rig.run();
    std::vector<UINT64> got = numbers(results);
    const UINT64 wanted[] = {SQUARE, 3 * SQUARE, 1, 0, 0, 2 * SQUARE, 3 * SQUARE};
    for (UINT i = 0; i < 7; ++i)
        if (got[i + 2] != wanted[i]) fprintf(stderr, "query %u counted %llu, wanted %llu\n", i, (unsigned long long)got[i + 2], (unsigned long long)wanted[i]), ++failures;

    /* The results stay in the heap, and a query can be used again. */
    squares.bind();
    list->BeginQuery(heap, COUNT, 0), squares.draw(2), list->EndQuery(heap, COUNT, 0);
    list->ResolveQueryData(heap, COUNT, 0, 700, results, 0);
    PIXEL(rig.read(squares.target, TARGET), 2, 2, rgba(255, 255, 0), 0);
    got = numbers(results);
    CHECK(got[0] == 2 * SQUARE); CHECK(got[1] == 3 * SQUARE); CHECK(got[2] == 1);
    UINT wrong = 0;
    for (UINT i = 7; i < 700; ++i) wrong += got[i] != i % 3 * SQUARE;
    CHECK(wrong == 0);

    list->BeginQuery(heap, D3D12_QUERY_TYPE_TIMESTAMP, 0);
    IS(list->Close(), E_INVALIDARG);
    OK(list->Reset(rig.allocator, nullptr));
    list->EndQuery(heap, COUNT, 700);
    IS(list->Close(), E_INVALIDARG);
    OK(list->Reset(rig.allocator, nullptr));
    CHECK(heap->Release() == 0); CHECK(results->Release() == 0);
}

static void times_on(D3D12_COMMAND_LIST_TYPE type)
{
    Rig rig(type);
    const bool copies = type == D3D12_COMMAND_LIST_TYPE_COPY;
    ID3D12QueryHeap *heap = queries_of(rig, copies ? D3D12_QUERY_HEAP_TYPE_COPY_QUEUE_TIMESTAMP : D3D12_QUERY_HEAP_TYPE_TIMESTAMP, 4);
    ID3D12Resource *results = rig.buffer(96, D3D12_HEAP_TYPE_READBACK), *between = rig.buffer(64, D3D12_HEAP_TYPE_DEFAULT), *from = rig.buffer(64 << 20, D3D12_HEAP_TYPE_DEFAULT), *to = rig.buffer(64 << 20, D3D12_HEAP_TYPE_DEFAULT);
    UINT64 frequency = 0, gpu[2] = {}, cpu[2] = {};
    OK(rig.queue->GetTimestampFrequency(&frequency));
    CHECK(frequency >= 1000000);
    OK(rig.queue->GetClockCalibration(&gpu[0], &cpu[0]));
    for (UINT i = 0; i < 4; ++i) {
        if (i == 2) for (int again = 0; again < 4; ++again) rig.list->CopyBufferRegion(to, 0, from, 0, 64 << 20);
        rig.list->EndQuery(heap, D3D12_QUERY_TYPE_TIMESTAMP, i);
    }
    rig.list->ResolveQueryData(heap, D3D12_QUERY_TYPE_TIMESTAMP, 0, 4, results, 0);
    rig.list->ResolveQueryData(heap, D3D12_QUERY_TYPE_TIMESTAMP, 1, 2, between, 8); /* a buffer that only the GPU reaches, read in the same list */
    rig.list->CopyBufferRegion(results, 32, between, 0, 32);
    rig.list->EndQuery(heap, D3D12_QUERY_TYPE_TIMESTAMP, 0); /* once more, after its first time was fetched */
    rig.list->ResolveQueryData(heap, D3D12_QUERY_TYPE_TIMESTAMP, 0, 2, results, 64);
    rig.run();
    OK(rig.queue->GetClockCalibration(&gpu[1], &cpu[1]));
    const std::vector<UINT64> got = numbers(results);
    CHECK(gpu[0] <= got[0] && got[0] <= got[1] && got[1] <= got[2] && got[2] <= got[3] && got[3] <= gpu[1]);
    CHECK(got[4] == 0 && got[5] == got[1] && got[6] == got[2]);
    CHECK(got[8] > got[3] && got[8] <= gpu[1] && got[9] == got[1]);
    const double copy = double(got[2] - got[1]) / double(frequency), whole = double(cpu[1] - cpu[0]) / 1e7; /* the kit's counter has 10 MHz */
    if (!(copy > 1e-4 && copy < whole)) fprintf(stderr, "copying 256 MB took the GPU %g s, of %g s in all\n", copy, whole), ++failures;
    const double both = double(gpu[1] - gpu[0]) / double(frequency);
    if (both < whole * 0.9 || both > whole * 1.1 + 0.01) fprintf(stderr, "the clock of the GPU went on %g s, and the program's %g s\n", both, whole), ++failures;
    CHECK(heap->Release() == 0); CHECK(results->Release() == 0); CHECK(from->Release() == 0); CHECK(to->Release() == 0); CHECK(between->Release() == 0);
}

static void times() { times_on(D3D12_COMMAND_LIST_TYPE_DIRECT), times_on(D3D12_COMMAND_LIST_TYPE_COMPUTE), times_on(D3D12_COMMAND_LIST_TYPE_COPY); }

static void counted()
{
    Rig rig;
    Squares squares(rig);
    struct { UINT before[2]; struct { D3D12_DRAW_ARGUMENTS draw; UINT gap; } draws[4]; D3D12_DRAW_INDEXED_ARGUMENTS indexed[3]; UINT counts[4]; } data = {};
    for (auto &one : data.draws) one = {{4, 1, 0, 0}, ~0u};
    for (auto &one : data.indexed) one = {4, 2, 0, 0, 0};
    data.counts[0] = 99, data.counts[1] = 3, data.counts[2] = 0, data.counts[3] = 2;
    const unsigned short order[] = {0, 1, 2, 3};
    ID3D12Resource *commands = rig.buffer(sizeof data, D3D12_HEAP_TYPE_UPLOAD, &data), *indices = rig.buffer(sizeof order, D3D12_HEAP_TYPE_UPLOAD, order);
    ID3D12Resource *results = rig.buffer(5 * 8, D3D12_HEAP_TYPE_READBACK);
    ID3D12QueryHeap *heap = queries_of(rig, D3D12_QUERY_HEAP_TYPE_OCCLUSION, 5);
    D3D12_INDIRECT_ARGUMENT_DESC argument = {};
    argument.Type = D3D12_INDIRECT_ARGUMENT_TYPE_DRAW;
    D3D12_COMMAND_SIGNATURE_DESC desc = {sizeof data.draws[0], 1, &argument, 0};
    ID3D12CommandSignature *plain = nullptr, *with_indices = nullptr;
    OK(rig.device->CreateCommandSignature(&desc, nullptr, IID_PPV_ARGS(&plain)));
    argument.Type = D3D12_INDIRECT_ARGUMENT_TYPE_DRAW_INDEXED, desc.ByteStride = sizeof data.indexed[0];
    OK(rig.device->CreateCommandSignature(&desc, nullptr, IID_PPV_ARGS(&with_indices)));
    const D3D12_INDEX_BUFFER_VIEW view = {indices->GetGPUVirtualAddress(), sizeof order, DXGI_FORMAT_R16_UINT};
    rig.list->IASetIndexBuffer(&view);
    const UINT64 counts = offsetof(decltype(data), counts), draws = offsetof(decltype(data), draws);
    const struct { ID3D12CommandSignature *signature; UINT most; UINT64 from, count; UINT64 wanted; } cases[] = {
        {plain, 4, draws, counts + 4, 3 * SQUARE}, {plain, 2, draws, counts, 2 * SQUARE}, {plain, 4, draws, counts + 8, 0},
        {with_indices, 3, offsetof(decltype(data), indexed), counts + 12, 4 * SQUARE}, {with_indices, 1, offsetof(decltype(data), indexed), counts + 12, 2 * SQUARE}};
    for (UINT i = 0; i < 5; ++i) {
        rig.list->BeginQuery(heap, D3D12_QUERY_TYPE_OCCLUSION, i);
        rig.list->ExecuteIndirect(cases[i].signature, cases[i].most, commands, cases[i].from, commands, cases[i].count);
        rig.list->EndQuery(heap, D3D12_QUERY_TYPE_OCCLUSION, i);
    }
    rig.list->ResolveQueryData(heap, D3D12_QUERY_TYPE_OCCLUSION, 0, 5, results, 0);
    rig.run();
    const std::vector<UINT64> got = numbers(results);
    for (UINT i = 0; i < 5; ++i)
        if (got[i] != cases[i].wanted) fprintf(stderr, "commands %u drew %llu samples, wanted %llu\n", i, (unsigned long long)got[i], (unsigned long long)cases[i].wanted), ++failures;
    rig.list->ExecuteIndirect(plain, 1, commands, 0, commands, sizeof data);
    IS(rig.list->Close(), E_INVALIDARG);
    OK(rig.list->Reset(rig.allocator, nullptr));
    CHECK(heap->Release() == 0); CHECK(results->Release() == 0); CHECK(commands->Release() == 0); CHECK(indices->Release() == 0);
    CHECK(plain->Release() == 0); CHECK(with_indices->Release() == 0);
}

const Case query_cases[] = {{"queries", queries}, {"times", times}, {"counted", counted}, {nullptr, nullptr}};
