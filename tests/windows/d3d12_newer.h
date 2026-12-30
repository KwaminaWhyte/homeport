// What ID3D12Device1 to ID3D12Device4 add: a pipeline state in parts, waiting for several fences, a list without an allocator, and
// what this device refuses. Included by d3d12.cpp, for 32 and for 64 bits.
#pragma once
template <class T> struct alignas(void *) Part { u32 type; T value; };
struct Formats { u32 format[8], count; };
struct Sizes { uptr size; const void *parts; };

static u32 __stdcall opens_two(void *gates)
{
    void **gate = (void **)gates;
    Sleep(20);
    call<10>(gate[0], 5ull);
    Sleep(5);
    call<10>(gate[1], 0x100000001ull);
    return 0;
}

static void newer()
{
    ID(IID_Device1, 0x77acce80, 0x638e, 0x4e65, 0x88, 0x95, 0xc1, 0xf2, 0x33, 0x86, 0x86, 0x3e);
    ID(IID_Device4, 0xe865df17, 0xa9ee, 0x46f9, 0xa4, 0x63, 0x30, 0x98, 0x31, 0x5a, 0xa2, 0xe5);
    ID(IID_Device5, 0x8b4f173b, 0x2fea, 0x4b80, 0x8f, 0x58, 0x43, 0x07, 0x19, 0x1a, 0xb9, 0x5d);
    void *first = nullptr, *fourth = nullptr, *none = nullptr;
    say("the device in newer versions", call<0>(device, &IID_Device1, &first) == 0 && first && call<0>(device, &IID_Device4, &fourth) == 0 && fourth);
    say("but none that it lacks", call<0>(device, &IID_Device5, &none) != 0 && !none);
    release(first);
    if (!fourth) return;

    Parameter parameter = {};
    parameter.type = 2;
    const RootDesc root_desc = {1, &parameter, 0, nullptr, 1};
    void *blob = nullptr, *errors = nullptr, *root = nullptr, *state = nullptr;
    D3D12SerializeRootSignature(&root_desc, 1, &blob, &errors);
    root_of(blob, &root);
    const Element element = {"POSITION", 0, 2, 0, 0, 0, 0};
    const GraphicsDesc like = usual(root);
    struct {
        Part<u32> topology = {14, 3};
        Part<void *> root;
        Part<decltype(GraphicsDesc::input)> input = {12, {nullptr, 1}};
        Part<Code> vertex = {1, {vertex_shader, sizeof vertex_shader}}, geometry = {5, {nullptr, 0}}, pixel = {2, {pixel_shader, sizeof pixel_shader}};
        Part<decltype(GraphicsDesc::raster)> raster;
        Part<Formats> formats = {15, {{RGBA8}, 1}};
        struct Views { u32 count; const void *places; u32 flags; };
        Part<Views> views = {22, {0, nullptr, 0}};
    } parts;
    parts.root = {0, root}, parts.input.value.elements = &element, parts.raster = {10, like.raster};
    const Sizes stream = {sizeof parts, &parts};
    say("a pipeline in parts", call<47>(fourth, &stream, &IID_State, &state) == 0 && state);
    parts.topology.type = 26; // a newer way to say depth and stencil
    say("not with a part that is newer still", call<47>(fourth, &stream, &IID_State, &none) == WRONG && !none);
    parts.topology.type = 14, parts.geometry.type = 1;
    say("nor with two parts of one kind", call<47>(fourth, &stream, &IID_State, &none) == WRONG && !none);
    const Sizes nothing = {0, nullptr};
    say("nor without parts", call<47>(fourth, &nothing, &IID_State, &none) == WRONG);

    static const float corners[3][4] = {{-1, -1, 0.5f, 1}, {-1, 1, 0.5f, 1}, {1, -1, 0.5f, 1}}, blue[4] = {0, 0, 1, 1}, black[4] = {0, 0, 0, 1};
    void *vertices = make_buffer(UPLOAD, sizeof corners, corners), *colour = make_buffer(UPLOAD, 256);
    float *constants = nullptr;
    call<8>(colour, 0u, (void *)nullptr, &constants);
    memcpy(constants, blue, sizeof blue);
    const Viewport area = {0, 0, 32, 32, 0, 1};
    const Rect all = {0, 0, 32, 32};
    const struct { u64 at; u32 size, step; } corner_view = {call<11, u64>(vertices), sizeof corners, 16};
    const CpuHandle view = {targets->Cpu().at + call<15>(device, 2u)};
    call<48, void>(list, view, black, 0u, (void *)nullptr);
    call<46, void>(list, 1u, &view, 0u, (void *)nullptr);
    call<21, void>(list, 1u, &area);
    call<22, void>(list, 1u, &all);
    call<25, void>(list, state);
    call<30, void>(list, root);
    call<38, void>(list, 0u, call<11, u64>(colour));
    call<20, void>(list, 4u);
    call<44, void>(list, 0u, 1u, &corner_view);
    call<12, void>(list, 3u, 1u, 0u, 0u);
    read_target();
    say("draws with it", pixel(2, 29) == 0xffff0000 && pixel(29, 2) == 0xff000000);
    say("let go", !release(state) && !release(root) && !release(vertices) && !release(colour));

    void *gates[2] = {};
    call<36>(device, 1ull, 0u, &IID_Fence, &gates[0]), call<36>(device, 0x100000000ull, 0u, &IID_Fence, &gates[1]);
    const u64 values[2] = {5, 0x100000001ull};
    say("an event for several fences", call<45>(fourth, gates, values, 2u, 0u, event) == 0 && WaitForSingleObject(event, 5) == TIMED_OUT);
    HANDLE thread = CreateThread(nullptr, 0, opens_two, gates, 0, nullptr);
    say("a wait for one of them", call<45>(fourth, gates, values, 2u, 1u, (HANDLE) nullptr) == 0 && call<8, u64>(gates[0]) == 5);
    say("a wait for all of them", call<45>(fourth, gates, values, 2u, 0u, (HANDLE) nullptr) == 0 && call<8, u64>(gates[1]) == 0x100000001ull);
    WaitForSingleObject(thread, 0xffffffffu);
    CloseHandle(thread);
    say("and the event is set", WaitForSingleObject(event, 1000) == 0);
    call<50>(fourth, 0u, 1u, &target, gates[0], 6ull);
    say("what becomes resident signals a fence", call<8, u64>(gates[0]) == 6);
    release(gates[0]), release(gates[1]);

    void *closed = nullptr;
    say("a list without an allocator is closed", call<51>(fourth, 0u, 0u, 0u, &IID_List, &closed) == 0 && closed && call<9>(closed) != 0);
    void *own = nullptr;
    call<9>(device, 0u, &IID_Allocator, &own);
    say("until it gets one", closed && call<10>(closed, own, (void *)nullptr) == 0 && call<9>(closed) == 0);
    release(closed), release(own);

    const ResourceDesc descs[2] = {{1, 0, 100, 1, 1, 1, 0, 1, 0, 1, 0}, {1, 0, 70000, 1, 1, 1, 0, 1, 0, 1, 0}};
    u64 needs[2] = {}, each[2][3] = {};
    call<56, void *>(fourth, needs, 0u, 2u, descs, each);
    say("where each resource would lie", needs[0] == 3 * 65536 && needs[1] == 65536 && each[0][0] == 0 && each[0][2] == 65536 && each[1][0] == 65536 && each[1][1] == 65536 && each[1][2] == 2 * 65536);
    const HeapKind heap = {1, 0, 0, 1, 1};
    void *made = nullptr;
    say("a resource without protection", call<53>(fourth, &heap, 0u, &descs[0], 0u, (void *)nullptr, (void *)nullptr, &IID_Resource, &made) == 0 && made);
    release(made);
    none = (void *)1;
    say("a library of pipelines is refused", call<44>(fourth, (void *)nullptr, (uptr)0, &IID_State, &none) == 0x887a0004u && !none);
    none = (void *)1;
    say("so is a reserved resource", call<55>(fourth, &descs[0], 0u, (void *)nullptr, (void *)nullptr, &IID_Resource, &none) == NOT_THERE && !none);
    release(fourth);
    say("a higher feature level is refused", D3D12CreateDevice(nullptr, 0xc000, &IID_Device, &none) == 0x887a0004u && !none);
}
