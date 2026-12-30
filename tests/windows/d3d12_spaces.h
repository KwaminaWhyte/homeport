// Shaders of model 5.1 that D3DCompile makes from their text: registers in more than one space, and arrays of buffers, textures and
// samplers that a number picks from while the shader runs.
#pragma once
struct CodeOf { void *blob; Code code() const { return {call<3, const void *>(blob), call<4, uptr>(blob)}; } };
template <uptr N> static CodeOf from_words(const char (&text)[N], const char *entry, const char *target)
{
    void *code = nullptr, *errors = nullptr;
    say(target, D3DCompile(text, N - 1, nullptr, nullptr, nullptr, entry, target, 0, 0, &code, &errors) == 0 && code && !errors);
    if (!code) ExitProcess(1);
    return {code};
}

// D3DReflect tells the space of a register, and the id that the instructions name it by.
API u32 __stdcall D3DReflect(const void *, uptr, const Guid *, void **);
static bool same_text(const char *a, const char *b) { while (*a && *a == *b) ++a, ++b; return *a == *b; }
static void reflected(const CodeOf &shader)
{
    ID(IID_Reflection, 0x5a58797d, 0xa72c, 0x478d, 0x8b, 0xa2, 0xef, 0xc6, 0xb0, 0xef, 0xe8, 0x8e);
    ID(IID_Reflection11, 0x8d536ca1, 0x0cca, 0x4956, 0xa8, 0x37, 0x78, 0x69, 0x63, 0x75, 0x55, 0x84);
    struct { u32 version; const char *creator; u32 flags, buffers, binds, more[40]; } about = {};
    struct Bind { const char *name; u32 kind, place, count, flags, returns, dimension, samples, space, id; };
    static const struct { const char *name; u32 kind, place, count, space, id; } right[] = {{"left", 5, 0, 1, 0, 0}, {"others", 5, 0, 4, 1, 1}, {"raw", 7, 0, 1, 2, 2}, {"o", 6, 0, 1, 1, 0}, {"outs", 8, 0, 2, 2, 1},
        {"a", 0, 0, 1, 1, 0}, {"more", 0, 2, 3, 1, 1}, {"b", 0, 0, 1, 0, 2}};
    void *all = nullptr, *older = nullptr;
    const Code code = shader.code();
    say("what is in a shader of model 5.1", D3DReflect(code.data, code.size, &IID_Reflection, &all) == 0 && all && call<3>(all, &about) == 0 && about.version == 0x50051 && about.buffers == 3 && about.binds == 8);
    if (!all) return;
    bool good = true;
    for (u32 i = 0; i < 8; ++i) {
        Bind b = {};
        good &= call<6>(all, i, &b) == 0 && same_text(b.name, right[i].name) && b.kind == right[i].kind && b.place == right[i].place && b.count == right[i].count && b.space == right[i].space && b.id == right[i].id;
    }
    say("the spaces and ids of its registers", good);
    Bind b = {};
    b.space = b.id = 77;
    say("Direct3D 11 has no place for them", D3DReflect(code.data, code.size, &IID_Reflection11, &older) == 0 && call<6>(older, 6u, &b) == 0 && b.count == 3 && b.space == 77 && b.id == 77);
    say("reflections end", !release(all) && !release(older));
}

// Every buffer is register 0 of its kind, in another space.
static const char spaces_text[] = "struct Numbers { uint4 at; float scale; };\n"
    "ConstantBuffer<Numbers> a : register(b0, space1); ConstantBuffer<Numbers> more[3] : register(b2, space1); cbuffer b : register(b0) { uint which; float add; };\n"
    "StructuredBuffer<float> left : register(t0); StructuredBuffer<float> others[4] : register(t0, space1); ByteAddressBuffer raw : register(t0, space2);\n"
    "RWStructuredBuffer<float> o : register(u0, space1); RWByteAddressBuffer outs[2] : register(u0, space2);\n"
    "[numthreads(4, 1, 1)] void main(uint3 id : SV_DispatchThreadID)\n{\nuint i = id.x;\n"
    "o[i] = left[i] * a.scale + add; o[4 + i] = others[2][i] + 100 * others[which][i]; o[8 + i] = others[NonUniformResourceIndex(3 - i)][i];\n"
    "o[12 + i] = more[1].scale + 10 * more[which - 1].scale + 100 * more[NonUniformResourceIndex(i % 3)].at[i]; o[16 + i] = raw.Load(4 * i) + a.at[i];\n"
    "outs[NonUniformResourceIndex(i & 1)].Store(4 * i, i + 1); uint was; outs[which - 2].InterlockedAdd(16, 5, was);\n}";
static void in_spaces()
{
    const DescriptorRange ranges[] = {{0, 1, 0, 0, 0, 0}, {0, 4, 0, 1, 0, 1}, {0, 1, 0, 2, 0, 5}, {1, 1, 0, 1, 0, 6}, {1, 2, 0, 2, 0, 7}, {2, 1, 0, 1, 0, 9}, {2, 3, 2, 1, 0, 10}};
    Parameter parameters[2] = {};
    parameters[0].table.count = 7, parameters[0].table.ranges = ranges;
    parameters[1].type = 1, parameters[1].values = {0, 0, 2}; // two numbers for b0 of space 0
    const VersionedRoot desc = {2, {2, parameters, 0, nullptr, 0}};
    void *blob = nullptr, *root = nullptr, *state = nullptr;
    say("a root signature with spaces", D3D12SerializeVersionedRootSignature(&desc, &blob, nullptr) == 0 && root_of(blob, &root) == 0);
    const CodeOf shader = from_words(spaces_text, "main", "cs_5_1");
    reflected(shader);
    const ComputeDesc pipeline = {root, shader.code(), 0, {nullptr, 0}, 0};
    say("a pipeline with buffers in spaces", call<11>(device, &pipeline, &IID_State, &state) == 0 && state);
    if (!state) return;
    float numbers[24]; // left is 0 to 3, and number n of the others begins with 10 * (n + 1)
    for (u32 i = 0; i < 24; ++i) numbers[i] = (float)(i / 4 * 10 + i % 4);
    u32 words[4] = {1000, 2000, 3000, 4000};
    struct { u32 at[4]; float scale; u32 rest[59]; } blocks[4] = {};
    for (u32 i = 0; i < 4; ++i) for (u32 k = 0; k < 4; ++k) blocks[i].at[k] = i * 4 + k + 1, blocks[i].scale = (float)(i + 2);
    void *in = make_buffer(UPLOAD, sizeof numbers, numbers), *raw = make_buffer(UPLOAD, sizeof words, words), *constants = make_buffer(UPLOAD, sizeof blocks, blocks);
    void *out = make_buffer(1, 80, nullptr, 4), *stored = make_buffer(1, 64, nullptr, 4), *down = make_buffer(READBACK, 144);
    Descriptors *views = make_heap(0, 13, 1);
    const u32 step = call<15>(device, 0u);
    const auto at = [&](u32 i) { return CpuHandle{views->Cpu().at + i * step}; };
    struct { u32 format, kind, mapping; u64 first; u32 count, stride, flags; } read = {0, 1, 0x1688, 0, 4, 4, 0};
    for (u32 i = 0; i < 5; ++i) read.first = 4 * i, call<18, void>(device, in, &read, at(i));
    read = {39, 1, 0x1688, 0, 4, 0, 1};
    call<18, void>(device, raw, &read, at(5));
    struct { u32 format, kind; u64 first; u32 count, stride; u64 counter; u32 flags; } write = {0, 1, 0, 20, 4, 0, 0};
    call<19, void>(device, out, (void *)nullptr, &write, at(6));
    write = {39, 1, 0, 8, 0, 0, 1};
    for (u32 i = 0; i < 2; ++i) write.first = 8 * i, call<19, void>(device, stored, (void *)nullptr, &write, at(7 + i));
    for (u32 i = 0; i < 4; ++i) {
        const struct { u64 where; u32 size; } block = {call<11, u64>(constants) + i * sizeof blocks[0], 256};
        call<17, void>(device, &block, at(9 + i));
    }
    const struct { u32 which; float add; } direct = {3, 0.5f};
    call<28, void>(list, 1u, &views);
    call<29, void>(list, root);
    call<25, void>(list, state);
    call<31, void>(list, 0u, views->Gpu());
    call<35, void>(list, 1u, 2u, &direct, 0u);
    call<14, void>(list, 1u, 1u, 1u);
    change(out, UNORDERED, COPY_FROM), change(stored, UNORDERED, COPY_FROM);
    call<15, void>(list, down, 0ull, out, 0ull, 80ull);
    call<15, void>(list, down, 80ull, stored, 0ull, 64ull);
    run();
    static const float right[20] = {0.5f, 2.5f, 4.5f, 6.5f, 30 + 4000, 31 + 4100, 32 + 4200, 33 + 4300, 40, 31, 22, 13,
        4 + 50 + 500, 4 + 50 + 1000, 4 + 50 + 1500, 4 + 50 + 800, 1001, 2002, 3003, 4004};
    static const u32 kept[16] = {1, 0, 3, 0, 0, 0, 0, 0, 0, 2, 0, 4, 20, 0, 0, 0};
    float *got = nullptr;
    call<8>(down, 0u, (void *)nullptr, &got);
    u32 wrong = 0;
    for (u32 i = 0; i < 36; ++i) {
        if (got && (i < 20 ? got[i] == right[i] : ((const u32 *)got)[i] == kept[i - 20])) continue;
        ++wrong, say_number("this one is wrong: ", i);
    }
    say("buffers in spaces, and picked by numbers", got && !wrong);
    // An array without a size has as many as the root signature has. When that does not say it either, there is no pipeline.
    static const char endless_text[] = "StructuredBuffer<float> all[] : register(t0, space1); RWStructuredBuffer<float> o : register(u0, space1);\n"
        "[numthreads(4, 1, 1)] void main(uint3 id : SV_DispatchThreadID) { o[id.x] = all[NonUniformResourceIndex(id.x)][id.x]; }";
    const CodeOf endless = from_words(endless_text, "main", "cs_5_1");
    const DescriptorRange no_end[] = {{1, 1, 0, 1, 0, 0}, {0, ~0u, 0, 1, 0, 1}};
    Parameter one = {};
    one.table.count = 2, one.table.ranges = no_end;
    const VersionedRoot open_desc = {2, {1, &one, 0, nullptr, 0}};
    void *open_root = nullptr, *next = nullptr, *none = nullptr;
    say("a root signature without an end", D3D12SerializeVersionedRootSignature(&open_desc, &blob, nullptr) == 0 && root_of(blob, &open_root) == 0);
    ComputeDesc many = {open_root, endless.code(), 0, {nullptr, 0}, 0};
    say("no pipeline when nothing tells a size", call<11>(device, &many, &IID_State, &none) != 0 && !none);
    many.root = root;
    say("one when the root signature does", call<11>(device, &many, &IID_State, &next) == 0 && next);
    if (next) {
        call<28, void>(list, 1u, &views);
        call<29, void>(list, root);
        call<25, void>(list, next);
        call<31, void>(list, 0u, views->Gpu());
        change(out, COPY_FROM, UNORDERED);
        call<14, void>(list, 1u, 1u, 1u);
        change(out, UNORDERED, COPY_FROM);
        call<15, void>(list, down, 0ull, out, 0ull, 80ull);
        run();
        say("an array without a size", got && got[0] == 10 && got[1] == 21 && got[2] == 32 && got[3] == 43 && got[4] == right[4]);
        release(next);
    }
    release(open_root), release(endless.blob);
    say("let go", !release(in) && !release(raw) && !release(constants) && !release(out) && !release(stored) && !release(down) && !release(views) && !release(state) && !release(root) && !release(shader.blob));
}

// As the shaders of wgpu do it: all samplers in one array, and the number of each in a buffer.
static const char picked_text[] = "struct Between { float2 uv : LOC0; float4 at : SV_Position; };\n"
    "Texture2D<float4> first : register(t0); Texture2D<float4> second : register(t0, space1); Texture2D<float4> many[2] : register(t4, space1);\n"
    "SamplerState heap[2048] : register(s0, space0); SamplerComparisonState compared[2048] : register(s0, space1); StructuredBuffer<uint> numbers : register(t0, space255);\n"
    "static const SamplerState wraps = heap[numbers[0]]; static const SamplerState clamps = heap[numbers[1]]; static const SamplerComparisonState compares = compared[numbers[0]];\n"
    "Between corners(uint i : SV_VertexID) { Between v; v.uv = float2((i << 1) & 2, i & 2); v.at = float4(v.uv * float2(2, -2) + float2(-1, 1), 0, 1); return v; }\n"
    "float4 pixels(Between v) : SV_Target\n{\nuint2 at = uint2(v.at.xy); float2 uv = v.uv + 1;\n"
    "if (at.y < 8) return first.Sample(wraps, uv); if (at.y < 16) return second.Sample(clamps, uv);\n"
    "if (at.y < 24) return many[NonUniformResourceIndex(at.x / 16)].Load(int3(0, 0, 0)); return many[numbers[2]].SampleLevel(heap[numbers[1]], uv, 0);\n}";
static void picked_textures()
{
    const DescriptorRange ranges[] = {{0, 1, 0, 0, 0, 0}, {0, 1, 0, 1, 0, 1}, {0, 2, 4, 1, 0, 2}}, samplers[] = {{3, 2048, 0, 0, 0, 0}, {3, 2048, 0, 1, 0, 0}};
    Parameter parameters[3] = {};
    parameters[0].table.count = 3, parameters[0].table.ranges = ranges, parameters[1].table.count = 2, parameters[1].table.ranges = samplers;
    parameters[2].type = 3, parameters[2].values = {0, 255, 0};
    const VersionedRoot desc = {2, {3, parameters, 0, nullptr, 0}};
    void *blob = nullptr, *root = nullptr, *state = nullptr;
    say("a root signature with all samplers", D3D12SerializeVersionedRootSignature(&desc, &blob, nullptr) == 0 && root_of(blob, &root) == 0);
    const CodeOf vertex = from_words(picked_text, "corners", "vs_5_1"), pixels = from_words(picked_text, "pixels", "ps_5_1");
    GraphicsDesc pipeline = usual(root);
    pipeline.vertex = vertex.code(), pipeline.pixel = pixels.code();
    say("a pipeline with textures in spaces", call<10>(device, &pipeline, &IID_State, &state) == 0 && state);
    if (!state) return;
    void *pictures[4] = {}, *from = make_buffer(UPLOAD, 1024);
    unsigned char *to = nullptr; // two pixels for each: a red and a green one
    call<8>(from, 0u, (void *)nullptr, &to);
    for (u32 i = 0; i < 4; ++i) {
        const u32 row[2] = {0xff000000u | (i + 1) * 40, 0xff000000u | (i + 1) * 40 << 8};
        memcpy(to + 256 * i, row, sizeof row);
        pictures[i] = make(1, {3, 0, 2, 1, 1, 1, RGBA8, 1, 0, 0, 0}, COPY_TO);
        Location into = {pictures[i], 0, {}}, source = {from, 1, {{256 * i, RGBA8, 2, 1, 1, 256}}};
        call<16, void>(list, &into, 0u, 0u, 0u, &source, (void *)nullptr);
        change(pictures[i], COPY_TO, 0xc0);
    }
    static const u32 places[3] = {2000, 7, 1};
    void *numbers = make_buffer(UPLOAD, sizeof places, places);
    Descriptors *views = make_heap(0, 4, 1), *states = make_heap(1, 2048, 1);
    const u32 step = call<15>(device, 0u), sampler_step = call<15>(device, 1u);
    for (u32 i = 0; i < 4; ++i) call<18, void>(device, pictures[i], (void *)nullptr, CpuHandle{views->Cpu().at + i * step});
    struct { u32 filter, u, v, w; float more; u32 most, compares; float border[4], low, high; } nearest = {0, 1, 1, 1, 0, 1, 1, {}, 0, 100};
    call<22, void>(device, &nearest, CpuHandle{states->Cpu().at + places[0] * sampler_step});
    nearest.u = nearest.v = nearest.w = 3;
    call<22, void>(device, &nearest, CpuHandle{states->Cpu().at + places[1] * sampler_step});
    const CpuHandle view = {targets->Cpu().at + call<15>(device, 2u)};
    const Viewport area = {0, 0, 32, 32, 0, 1};
    const Rect all = {0, 0, 32, 32};
    Descriptors *const heaps[2] = {views, states};
    call<46, void>(list, 1u, &view, 0u, (void *)nullptr);
    call<21, void>(list, 1u, &area), call<22, void>(list, 1u, &all);
    call<28, void>(list, 2u, heaps);
    call<25, void>(list, state), call<30, void>(list, root);
    call<32, void>(list, 0u, views->Gpu()), call<32, void>(list, 1u, states->Gpu());
    call<40, void>(list, 2u, call<11, u64>(numbers));
    call<20, void>(list, 4u);
    call<12, void>(list, 3u, 1u, 0u, 0u);
    read_target();
    const auto red = [](u32 i) { return 0xff000000u | i * 40; };
    const auto green = [](u32 i) { return 0xff000000u | i * 40 << 8; };
    say("a sampler that repeats", pixel(4, 4) == red(1) && pixel(28, 4) == green(1));
    say("one that does not, and a texture of the other space", pixel(4, 12) == green(2) && pixel(28, 12) == green(2));
    say("textures that each pixel picks", pixel(4, 20) == red(3) && pixel(28, 20) == red(4));
    say("a texture and a sampler that a buffer names", pixel(4, 28) == green(4) && pixel(28, 28) == green(4));
    for (void *picture : pictures) release(picture);
    say("let go", !release(from) && !release(numbers) && !release(views) && !release(states) && !release(state) && !release(root) && !release(vertex.blob) && !release(pixels.blob));
}
