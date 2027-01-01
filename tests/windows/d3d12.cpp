// A Windows program that uses Direct3D 12 in the ways games do, and reads back what was drawn and computed. It is built for
// 32 bits here, and for 64 bits by tests/windows64/d3d12.cpp.
#ifndef _WIN64
#include "report.h"
typedef unsigned int uptr;
#endif
static const bool WIDE = sizeof(void *) == 8;
#include "between_pictures.h"
#include "shaders.h"
#include "../graphics/d3d12/shaders.h" // the same for the newer compiler: DXIL

typedef unsigned long long u64;
struct Guid { u32 a; unsigned short b, c; unsigned char d[8]; };
#define ID(name, a, b, c, ...) static const Guid name = {a, b, c, {__VA_ARGS__}}
ID(IID_Device, 0x189819f1, 0x1db6, 0x4b57, 0xbe, 0x54, 0x18, 0x21, 0x33, 0x9b, 0x85, 0xf7);
ID(IID_Debug, 0x344488b7, 0x6846, 0x474b, 0xb9, 0x89, 0xf0, 0x27, 0x44, 0x82, 0x45, 0xe0);
ID(IID_Object, 0xc4fec28f, 0x7966, 0x4e95, 0x9f, 0x94, 0xf4, 0x31, 0xcb, 0x56, 0xc3, 0xb8);
ID(IID_Resource, 0x696442be, 0xa72e, 0x4059, 0xbc, 0x79, 0x5b, 0x5c, 0x98, 0x04, 0x0f, 0xad);
ID(IID_Allocator, 0x6102dee4, 0xaf59, 0x4b09, 0xb9, 0x99, 0xb4, 0x4d, 0x73, 0xf0, 0x9b, 0x24);
ID(IID_Fence, 0x0a753dcf, 0xc4d8, 0x4b91, 0xad, 0xf6, 0xbe, 0x5a, 0x60, 0xd9, 0x5a, 0x76);
ID(IID_State, 0x765a30f3, 0xf624, 0x4c6f, 0xa8, 0x28, 0xac, 0xe9, 0x48, 0x62, 0x24, 0x45);
ID(IID_Descriptors, 0x8efb471d, 0x616c, 0x4f49, 0x90, 0xf7, 0x12, 0x7b, 0xb7, 0x63, 0xfa, 0x51);
ID(IID_Queries, 0x0d9658ae, 0xed45, 0x469e, 0xa6, 0x1d, 0x97, 0x0e, 0xc5, 0x83, 0xca, 0xb4);
ID(IID_Root, 0xc54a6b66, 0x72df, 0x4ee8, 0x8b, 0xe5, 0xa9, 0x46, 0xa1, 0x42, 0x92, 0x14);
ID(IID_List, 0x5b160d0f, 0xac1b, 0x4185, 0x8b, 0xa8, 0xb3, 0xae, 0x42, 0xa5, 0xa4, 0x55);
ID(IID_Queue, 0x0ec870a6, 0x5d7e, 0x4c22, 0x8c, 0xfc, 0x5b, 0xaa, 0xe0, 0x76, 0x16, 0xed);
ID(IID_Factory4, 0x1bc6ea02, 0xef36, 0x464f, 0xbf, 0x0c, 0x21, 0xca, 0x39, 0xe5, 0x16, 0x8a);
ID(IID_Chain3, 0x94d99bdb, 0xf1f8, 0x4ab0, 0xb2, 0x36, 0x7d, 0xa0, 0x17, 0x0e, 0xda, 0xb1);
ID(IID_Deserializer, 0x34ab647b, 0x3cc8, 0x46ac, 0x84, 0x1b, 0xc0, 0x96, 0x56, 0x45, 0xc0, 0x46);

struct Range { uptr begin, end; };
struct HeapKind { u32 type, page, pool, made_on, seen_by; };
struct ResourceDesc { u32 dimension; u64 alignment, width; u32 height; unsigned short depth, mips; u32 format, samples, quality, layout, flags; };
struct Footprint { u64 offset; u32 format, width, height, depth, pitch; };
struct Location { void *resource; u32 type; union { Footprint footprint; u32 subresource; }; };
struct Barrier { u32 type, flags; void *resource; u32 subresource, before, after; };
struct Code { const void *data; uptr size; };
struct Element { const char *name; u32 index, format, slot, offset, kind, step; };
struct TargetBlend { u32 on, logic_on, from, to, how, from_alpha, to_alpha, how_alpha, logic; unsigned char mask; };
struct GraphicsDesc {
    void *root;
    Code vertex, pixel, domain, hull, geometry;
    struct { const void *entries; u32 count; const u32 *strides; u32 stride_count, raster; } out;
    struct { u32 coverage, separate; TargetBlend target[8]; } blend;
    u32 sample_mask;
    struct { u32 fill, cull, front, bias; float clamp, slope; u32 clip, multisample, smooth, forced, conservative; } raster;
    struct { u32 depth, write, compare, stencil; unsigned char read_mask, write_mask; u32 front[4], back[4]; } depth;
    struct { const Element *elements; u32 count; } input;
    u32 strip_cut, topology, target_count, formats[8], depth_format, samples, quality, node;
    Code cached;
    u32 flags;
};
struct ComputeDesc { void *root; Code code; u32 node; Code cached; u32 flags; };
struct DescriptorRange { u32 type, count, first, space, flags, offset; }; // version 1.1
struct Parameter { u32 type; union { struct { u32 count; const void *ranges; } table; struct { u32 first, space, count; } values; }; u32 seen_by; };
struct RootDesc { u32 count; const Parameter *parameters; u32 sampler_count; const void *samplers; u32 flags; };
struct VersionedRoot { u32 version; RootDesc desc; };
struct CpuHandle { uptr at; };
struct GpuHandle { u64 at; };
struct HeapDesc { u32 type, count, flags, node; };
struct Viewport { float x, y, width, height, near_, far_; };
struct Rect { int left, top, right, bottom; };
struct ChainDesc { u32 width, height, format, stereo, samples, quality, usage, buffers, scaling, effect, alpha, flags; };
static_assert(sizeof(ResourceDesc) == 56 && sizeof(Location) == (WIDE ? 48 : 40) && sizeof(Barrier) == (WIDE ? 32 : 24) && sizeof(GraphicsDesc) == (WIDE ? 656 : 572),
    "as Microsoft's compiler lays them out");

// As a C++ program sees it, so that the compiler itself hands over structures as results.
struct Descriptors {
    virtual u32 __stdcall QueryInterface(const Guid *, void **) = 0;
    virtual u32 __stdcall AddRef() = 0;
    virtual u32 __stdcall Release() = 0;
    virtual u32 __stdcall GetPrivateData(const Guid *, u32 *, void *) = 0;
    virtual u32 __stdcall SetPrivateData(const Guid *, u32, const void *) = 0;
    virtual u32 __stdcall SetPrivateDataInterface(const Guid *, void *) = 0;
    virtual u32 __stdcall SetName(const wchar_t *) = 0;
    virtual u32 __stdcall GetDevice(const Guid *, void **) = 0;
    virtual HeapDesc __stdcall GetDesc() = 0;
    virtual CpuHandle __stdcall Cpu() = 0;
    virtual GpuHandle __stdcall Gpu() = 0;
};

API u32 __stdcall D3D12CreateDevice(void *, u32, const Guid *, void **);
API u32 __stdcall D3D12GetDebugInterface(const Guid *, void **);
API u32 __stdcall D3D12SerializeRootSignature(const RootDesc *, u32, void **, void **);
API u32 __stdcall D3D12SerializeVersionedRootSignature(const VersionedRoot *, void **, void **);
API u32 __stdcall D3D12CreateRootSignatureDeserializer(const void *, uptr, const Guid *, void **);
API u32 __stdcall CreateDXGIFactory(const Guid *, void **);
struct WindowClass { u32 style; void *procedure; int extra, more; HANDLE instance, icon, cursor, brush; const char *menu, *name; };
API unsigned short __stdcall RegisterClassA(const WindowClass *);
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API u32 __stdcall DefWindowProcA(HANDLE, u32, u32, u32);

enum : u32 { UPLOAD = 2, READBACK = 3, RGBA8 = 28, TARGET = 4, UNORDERED = 8, COPY_TO = 0x400, COPY_FROM = 0x800, NOT_THERE = 0x80004001u, WRONG = 0x80070057u };

template <int Slot, class R = u32, class... A> static R call(void *object, A... arguments)
{
    return (*(R(__stdcall ***)(void *, A...))object)[Slot](object, arguments...);
}
static u32 release(void *object) { return object ? call<2>(object) : 0; }

static void *device, *queue, *allocator, *list, *fence;
static HANDLE event;
static u64 last;

static void run()
{
    say("a list closes", call<9>(list) == 0);
    call<10, void>(queue, 1u, &list);
    call<14>(queue, fence, ++last);
    call<9>(fence, last, event);
    say("the GPU finishes", WaitForSingleObject(event, 10000) == 0 && call<8, u64>(fence) == last);
    call<8>(allocator);
    call<10>(list, allocator, (void *)nullptr);
}

static void *make(u32 kind, const ResourceDesc &desc, u32 state)
{
    const HeapKind heap = {kind, 0, 0, 1, 1};
    void *made = nullptr;
    say("a resource", call<27>(device, &heap, 0u, &desc, state, (void *)nullptr, &IID_Resource, &made) == 0 && made);
    return made;
}
static void *make_buffer(u32 kind, u32 size, const void *data = nullptr, u32 flags = 0)
{
    void *buffer = make(kind, {1, 0, size, 1, 1, 1, 0, 1, 0, 1, flags}, kind == UPLOAD ? 0xac3 : kind == READBACK ? COPY_TO : 0);
    if (data) {
        unsigned char *to = nullptr;
        const Range nothing = {0, 0};
        say("mapped", call<8>(buffer, 0u, &nothing, &to) == 0 && to);
        memcpy(to, data, size);
        call<9, void>(buffer, 0u, (void *)nullptr);
    }
    return buffer;
}
static void change(void *resource, u32 before, u32 after)
{
    const Barrier barrier = {0, 0, resource, 0xffffffffu, before, after};
    call<26, void>(list, 1u, &barrier);
}
static Descriptors *make_heap(u32 type, u32 count, u32 visible = 0)
{
    const HeapDesc desc = {type, count, visible, 0};
    Descriptors *heap = nullptr;
    call<14>(device, &desc, &IID_Descriptors, &heap);
    return heap;
}
static u32 root_of(void *blob, void **root)
{
    u32 answer = call<16>(device, 0u, call<3, void *>(blob), call<4, uptr>(blob), &IID_Root, root);
    release(blob);
    return answer;
}

static void *target, *reading;
static Descriptors *targets;
static Footprint print;

static void read_target()
{
    change(target, TARGET, COPY_FROM);
    Location to = {reading, 1, {print}}, from = {target, 0, {}};
    call<16, void>(list, &to, 0u, 0u, 0u, &from, (void *)nullptr);
    change(target, COPY_FROM, TARGET);
    run();
}
static u32 pixel(u32 x, u32 y)
{
    unsigned char *data = nullptr;
    call<8>(reading, 0u, (void *)nullptr, &data);
    u32 value = data ? *(u32 *)(data + y * print.pitch + x * 4) : 0;
    call<9, void>(reading, 0u, (void *)nullptr);
    return value;
}
static GraphicsDesc usual(void *root)
{
    GraphicsDesc desc;
    memset(&desc, 0, sizeof desc);
    desc.root = root, desc.blend.target[0].mask = 15, desc.sample_mask = 0xffffffffu;
    desc.raster.fill = 3, desc.raster.cull = 1, desc.raster.clip = 1;
    desc.topology = 3, desc.target_count = 1, desc.formats[0] = RGBA8, desc.samples = 1;
    return desc;
}

static void drawing()
{
    target = make(1, {3, 0, 32, 32, 1, 1, RGBA8, 1, 0, 0, 1}, TARGET);
    ResourceDesc desc = {};
    call<10, void *>(target, &desc);
    say("a texture describes itself", desc.dimension == 3 && desc.width == 32 && desc.height == 32 && desc.mips == 1 && desc.format == RGBA8 && desc.flags == 1);
    u32 rows = 0;
    u64 row = 0, total = 0;
    call<38, void>(device, &desc, 0u, 1u, 0ull, &print, &rows, &row, &total);
    say("where a copy puts its rows", print.pitch == 256 && print.width == 32 && rows == 32 && row == 128 && total == 256 * 31 + 128);
    reading = make_buffer(READBACK, (u32)total);
    targets = make_heap(2, 3);
    say("a heap of descriptors describes itself", targets && targets->GetDesc().count == 3 && targets->Cpu().at);
    CpuHandle view = {targets->Cpu().at + call<15>(device, 2u)};
    call<20, void>(device, target, (void *)nullptr, view);
    const CpuHandle third = {view.at + call<15>(device, 2u)};
    const u32 one = 1;
    call<23, void>(device, 1u, &third, &one, 1u, &view, (u32 *)nullptr, 2u);
    const float grey[4] = {0.5f, 0.5f, 0.5f, 1};
    const Rect corner = {0, 0, 4, 4};
    call<48, void>(list, view, grey, 0u, (void *)nullptr);
    const float white[4] = {1, 1, 1, 1};
    call<48, void>(list, third, white, 1u, &corner);
    read_target();
    say("cleared, and a corner through a copied descriptor", pixel(10, 10) == 0xff808080 && pixel(3, 3) == 0xffffffff && pixel(4, 4) == 0xff808080);

    // Shaders of the older compiler, with a buffer of constants and a buffer of corners: a triangle over the lower left half.
    Parameter parameter = {};
    parameter.type = 2; // a constant buffer
    const RootDesc root_desc = {1, &parameter, 0, nullptr, 1};
    void *blob = nullptr, *errors = nullptr, *root = nullptr, *state = nullptr;
    say("a root signature is written", D3D12SerializeRootSignature(&root_desc, 1, &blob, &errors) == 0 && blob && !errors);
    say("and read", root_of(blob, &root) == 0 && root);
    const Element element = {"POSITION", 0, 2, 0, 0, 0, 0};
    GraphicsDesc pipeline = usual(root);
    pipeline.vertex = {vertex_shader, sizeof vertex_shader}, pipeline.pixel = {pixel_shader, sizeof pixel_shader}, pipeline.input = {&element, 1};
    say("a pipeline", call<10>(device, &pipeline, &IID_State, &state) == 0 && state);
    static const float corners[3][4] = {{-1, -1, 0.5f, 1}, {-1, 1, 0.5f, 1}, {1, -1, 0.5f, 1}}, red[4] = {1, 0, 0, 1};
    void *vertices = make_buffer(UPLOAD, sizeof corners, corners), *colour = make_buffer(UPLOAD, 256);
    float *constants = nullptr;
    call<8>(colour, 0u, (void *)nullptr, &constants);
    memcpy(constants, red, sizeof red); // it stays mapped, as in most games
    const Viewport area = {0, 0, 32, 32, 0, 1};
    const Rect all = {0, 0, 32, 32};
    const struct { u64 at; u32 size, step; } corner_view = {call<11, u64>(vertices), sizeof corners, 16};
    auto begin = [&](void *with) {
        call<48, void>(list, view, grey, 0u, (void *)nullptr);
        call<46, void>(list, 1u, &view, 0u, (void *)nullptr);
        call<21, void>(list, 1u, &area);
        call<22, void>(list, 1u, &all);
        call<25, void>(list, with);
    };
    begin(state);
    call<30, void>(list, root);
    call<38, void>(list, 0u, call<11, u64>(colour));
    call<20, void>(list, 4u);
    call<44, void>(list, 0u, 1u, &corner_view);
    call<12, void>(list, 3u, 1u, 0u, 0u);
    read_target();
    say("a red triangle on grey", pixel(2, 29) == 0xff0000ff && pixel(29, 2) == 0xff808080);

    // Shaders of the newer compiler, which need no buffers: a yellow square and, with the second instance, a blue one.
    void *newer = nullptr;
    pipeline.vertex = {vs_numbered, sizeof vs_numbered}, pipeline.pixel = {ps_coloured, sizeof ps_coloured}, pipeline.input = {nullptr, 0};
    say("a pipeline with newer shaders", call<10>(device, &pipeline, &IID_State, &newer) == 0 && newer);
    begin(newer);
    call<30, void>(list, root);
    call<20, void>(list, 5u);
    call<12, void>(list, 4u, 2u, 0u, 0u);
    read_target();
    say("two squares", pixel(2, 2) == 0xff00ffff && pixel(18, 2) == 0xffff0000 && pixel(10, 2) == 0xff808080);
    say("let go", !release(newer) && !release(state) && !release(root) && !release(vertices) && !release(colour));
}

static void computing()
{
    // One table with every view of the shader, written with version 1.1.
    const DescriptorRange ranges[2] = {{0, 1, 1, 0, 0, 0}, {1, 4, 1, 0, 0, 0xffffffffu}};
    Parameter parameter = {};
    parameter.table.count = 2, parameter.table.ranges = ranges;
    const VersionedRoot desc = {2, {1, &parameter, 0, nullptr, 0}};
    void *blob = nullptr, *root = nullptr, *state = nullptr;
    say("a root signature of version 1.1", D3D12SerializeVersionedRootSignature(&desc, &blob, nullptr) == 0 && root_of(blob, &root) == 0);
    const ComputeDesc pipeline = {root, {cs_all, sizeof cs_all}, 0, {nullptr, 0}, 0};
    say("a compute pipeline", call<11>(device, &pipeline, &IID_State, &state) == 0 && state);
    static const float halves[8] = {2, 2.5f, 3, 3.5f, 4, 4.5f, 5, 5.5f};
    void *in = make_buffer(UPLOAD, sizeof halves, halves), *raw = make_buffer(1, 64, nullptr, 4), *typed = make_buffer(1, 32, nullptr, 4), *counted = make_buffer(1, 4112, nullptr, 4);
    void *painted = make(1, {3, 0, 8, 8, 1, 1, RGBA8, 1, 0, 0, 4}, UNORDERED), *down = make_buffer(READBACK, 32);
    Descriptors *views = make_heap(0, 5, 1);
    u32 step = call<15>(device, 0u);
    auto at = [&](u32 i) { return CpuHandle{views->Cpu().at + i * step}; };
    const struct { u32 format, kind, mapping; u64 first; u32 count, stride, flags; } read = {41, 1, 0x1688, 0, 8, 0, 0};
    struct Written { u32 format, kind; u64 first; u32 count, stride; u64 counter; u32 flags; } write = {39, 1, 0, 12, 0, 0, 1};
    call<18, void>(device, in, &read, at(0));
    call<19, void>(device, raw, (void *)nullptr, &write, at(1));
    call<19, void>(device, painted, (void *)nullptr, (void *)nullptr, at(2));
    write = {42, 1, 0, 8, 0, 0, 0};
    call<19, void>(device, typed, (void *)nullptr, &write, at(3));
    write = {0, 1, 0, 8, 4, 4096, 0};
    call<19, void>(device, counted, counted, &write, at(4));
    call<28, void>(list, 1u, &views);
    call<29, void>(list, root);
    call<25, void>(list, state);
    call<31, void>(list, 0u, views->Gpu());
    call<14, void>(list, 1u, 1u, 1u);
    const Barrier written = {2, 0, typed, 0, 0, 0};
    call<26, void>(list, 1u, &written);
    change(typed, UNORDERED, COPY_FROM);
    call<15, void>(list, down, 0ull, typed, 0ull, 32ull);
    run();
    u32 *got = nullptr;
    call<8>(down, 0u, (void *)nullptr, &got);
    bool right = got != nullptr;
    for (u32 i = 0; right && i < 8; ++i) right = got[i] == 4 + i;
    say("eight numbers computed", right);
    say("let go", !release(in) && !release(raw) && !release(typed) && !release(counted) && !release(painted) && !release(down) && !release(views) && !release(state) && !release(root));
}

static u32 __stdcall later(void *gate)
{
    Sleep(20);
    call<10>(gate, 0x100000001ull);
    return 0;
}
static void waiting()
{
    void *gate = nullptr;
    say("a fence", call<36>(device, 0x100000000ull, 0u, &IID_Fence, &gate) == 0 && call<8, u64>(gate) == 0x100000000ull);
    HANDLE thread = CreateThread(nullptr, 0, later, gate, 0, nullptr);
    say("a wait without an event ends", call<9>(gate, 0x100000001ull, (HANDLE) nullptr) == 0 && call<8, u64>(gate) == 0x100000001ull);
    WaitForSingleObject(thread, 0xffffffffu);
    CloseHandle(thread);
    call<9>(gate, 0x100000002ull, event);
    say("an event stays off before its value", WaitForSingleObject(event, 5) == TIMED_OUT);
    call<14>(queue, gate, 0x100000002ull);
    say("and goes on with it", WaitForSingleObject(event, 10000) == 0);
    release(gate);
}

static void asking()
{
    void *times = nullptr, *results = make_buffer(READBACK, 24), *samples = nullptr;
    const u32 of_times[3] = {1, 2, 0}, of_samples[3] = {0, 1, 0};
    say("a heap of times", call<39>(device, of_times, &IID_Queries, &times) == 0 && times);
    say("a heap of counts", call<39>(device, of_samples, &IID_Queries, &samples) == 0 && samples);
    if (!times || !samples) return;
    u64 frequency = 0, before = 0, after = 0, own = 0, later = 0;
    say("the clock of the GPU", call<16>(queue, &frequency) == 0 && frequency >= 1000000 && call<17>(queue, &before, &own) == 0);
    call<53, void>(list, times, 2u, 0u);
    call<52, void>(list, samples, 0u, 0u);
    call<53, void>(list, samples, 0u, 0u);
    call<53, void>(list, times, 2u, 1u);
    call<54, void>(list, times, 2u, 0u, 2u, results, 0ull);
    call<54, void>(list, samples, 0u, 0u, 1u, results, 16ull);
    run();
    call<17>(queue, &after, &later);
    u64 *got = nullptr;
    call<8>(results, 0u, (void *)nullptr, &got);
    say("two times in order, inside those that the program took", got && before <= got[0] && got[0] <= got[1] && got[1] <= after);
    say("the program's own clock does not go back", later >= own); // a virtual clock stands still while the program works
    say("nothing drawn counts as nothing", got && !got[2]);
    release(results), release(times), release(samples);
}

static void refusing()
{
    void *none = (void *)1;
    const u32 queries[3] = {2, 1, 0}; // pipeline statistics, which Metal does not count
    say("a heap of queries that cannot be counted is refused", call<39>(device, queries, &IID_Queries, &none) == NOT_THERE && !none);
    none = (void *)1;
    if (!WIDE) say("a reader of root signatures is refused", D3D12CreateRootSignatureDeserializer(&none, 4, &IID_Deserializer, &none) == NOT_THERE && !none);
    else say("a reader of root signatures refuses what is none", D3D12CreateRootSignatureDeserializer(&none, 4, &IID_Deserializer, &none) != 0 && !none);
    call<59, void>(list, (void *)nullptr, 1u, (void *)nullptr, 0ull, (void *)nullptr, 0ull);
    say("a list with a refused call does not close", call<9>(list) == WRONG); // it names no signature
    call<8>(allocator);
    say("and can be started again", call<10>(list, allocator, (void *)nullptr) == 0);
}

static void swapping()
{
    WindowClass type = {0, (void *)DefWindowProcA, 0, 0, nullptr, nullptr, nullptr, nullptr, nullptr, "d3d12"};
    RegisterClassA(&type);
    HANDLE window = CreateWindowExA(0, "d3d12", "d3d12", 0x10cf0000, 0, 0, 320, 240, nullptr, nullptr, nullptr, nullptr);
    void *factory = nullptr, *first = nullptr, *chain = nullptr, *adapter = nullptr;
    say("a factory", CreateDXGIFactory(&IID_Factory4, &factory) == 0 && factory);
    if (!factory) return;
    ID(IID_Factory7, 0xa4966eed, 0x76db, 0x44da, 0x84, 0xc1, 0xee, 0x9a, 0x7a, 0xfb, 0x20, 0xa8);
    ID(IID_Adapter, 0x2411e7e1, 0x12ac, 0x4ccf, 0xbd, 0x14, 0x97, 0x98, 0xe8, 0x53, 0x4d, 0xc0);
    void *seven = nullptr;
    say("the factory of version 7", call<0>(factory, &IID_Factory7, &seven) == 0 && seven && call<29>(seven, 0u, 2u, &IID_Adapter, &adapter) == 0 && adapter);
    u32 cookie = 0;
    if (seven && call<30>(seven, event, &cookie) == 0) say("tells of new adapters, and stops", call<31>(seven, cookie) == 0);
    release(adapter), release(seven), adapter = nullptr;
    u64 luid = 0;
    u32 found[78] = {};
    call<43, void *>(device, &luid);
    ID(IID_Adapter1, 0x29038f61, 0x3839, 0x4626, 0x91, 0xfd, 0x08, 0x68, 0x79, 0x01, 0x1a, 0x05);
    say("the adapter with the device's number", call<26>(factory, luid, &IID_Adapter1, &adapter) == 0 && adapter && call<10>(adapter, found) == 0 && found[WIDE ? 74 : 71] == (u32)luid);
    release(adapter);
    ChainDesc desc = {320, 200, RGBA8, 0, 1, 0, 0x20, 2, 0, 4, 0, 0x40};
    HANDLE hwnd = nullptr;
    say("a swap chain", call<15>(factory, queue, window, &desc, (void *)nullptr, (void *)nullptr, &first) == 0 && first && call<0>(first, &IID_Chain3, &chain) == 0 && chain);
    if (!chain) return;
    say("it knows its window", call<20>(chain, &hwnd) == 0 && hwnd == window);
    HANDLE ready = call<33, HANDLE>(chain);
    const float colour[4] = {0, 0.5f, 0, 1};
    bool shown = ready != nullptr;
    for (u32 frame = 0; frame < 6; ++frame) {
        if (frame == 3) shown &= call<13>(chain, 0u, 160u, 100u, 0u, 0x40u) == 0;
        shown &= WaitForSingleObject(ready, 5000) == 0;
        u32 now = call<36>(chain);
        void *back = nullptr;
        shown &= now == frame % 3 % 2 && call<9>(chain, now, &IID_Resource, &back) == 0 && back;
        if (!back) break;
        ResourceDesc size = {};
        call<10, void *>(back, &size);
        shown &= size.width == (frame < 3 ? 320u : 160u);
        change(back, 0, TARGET);
        call<20, void>(device, back, (void *)nullptr, targets->Cpu());
        call<48, void>(list, targets->Cpu(), colour, 0u, (void *)nullptr);
        change(back, TARGET, 0);
        run();
        release(back);
        shown &= call<8>(chain, frame & 1, 0u) == 0;
    }
    say("shown six times, in two sizes", shown);
    static void *shown_again;
    shown_again = chain;
    time_is_for_others("another thread has the time between pictures", [] { return call<8>(shown_again, 0u, 0u) == 0; });
    CloseHandle(ready);
    release(chain), release(first), release(factory);
}

#include "d3d12_newer.h"
#include "d3d12_text.h"
#include "d3d12_spaces.h"

extern "C" void __stdcall start()
{
    void *debug = nullptr, *same = nullptr;
    say("a debug layer", D3D12GetDebugInterface(&IID_Debug, &debug) == 0 && debug);
    call<3, void>(debug);
    release(debug);
    say("a device", D3D12CreateDevice(nullptr, 0xb000, &IID_Device, &device) == 0 && device);
    if (!device) ExitProcess(1);
    const u32 levels[2] = {0xc000, 0xb000};
    struct { u32 count; const u32 *asked; u32 best; } level = {2, levels, 0};
    say("its feature level", call<13>(device, 2u, &level, sizeof level) == 0 && level.best == 0xb000 && call<13>(device, 2u, &level, WIDE ? 32u : 24u) == WRONG);
    say("asked for as an object it is the same", call<0>(device, &IID_Object, &same) == 0 && same == device);
    release(same);
    const u32 queue_desc[4] = {};
    say("a queue", call<8>(device, queue_desc, &IID_Queue, &queue) == 0 && queue);
    say("an allocator", call<9>(device, 0u, &IID_Allocator, &allocator) == 0 && allocator);
    say("a list", call<12>(device, 0u, 0u, allocator, (void *)nullptr, &IID_List, &list) == 0 && list);
    say("a fence", call<36>(device, 0ull, 0u, &IID_Fence, &fence) == 0 && fence);
    event = CreateEventA(nullptr, 0, 0, nullptr);
    call<7>(queue, &IID_Device, &same);
    say("a queue knows its device", same == device);
    release(same);
    drawing();
    computing();
    sharing();
    in_spaces();
    picked_textures();
    waiting();
    newer();
    asking();
    refusing();
    swapping();
    say("everything is let go", !release(target) && !release(reading) && !release(targets) && !release(list) && !release(allocator) && !release(fence) && !release(queue) && !release(device));
    ExitProcess(failures);
}
