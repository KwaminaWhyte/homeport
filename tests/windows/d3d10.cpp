// A 32-bit Windows program that uses Direct3D 10 in the ways games do, and reads back what was drawn.
#include "report.h"
#include "shaders.h"

struct Guid { u32 a; unsigned short b, c; unsigned char d[8]; };
#define TEN(name, first) static const Guid name = {first, 0x342c, 0x4106, {0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0}}
TEN(IID_Resource, 0x9b7e4c01);
TEN(IID_Texture2D, 0x9b7e4c04);
TEN(IID_Device, 0x9b7e4c0f);
TEN(IID_Device1, 0x9b7e4c8f);
TEN(IID_Multithread, 0x9b7e4e00);
static const Guid IID_Device11 = {0xdb6f6ddb, 0xac77, 0x4e88, {0x82, 0x53, 0x81, 0x9d, 0xf9, 0xbb, 0xf1, 0x40}};
static const Guid IID_DxgiDevice = {0x54ec77fa, 0x1377, 0x44e6, {0x8c, 0x32, 0x88, 0xfd, 0x5f, 0x44, 0xc8, 0x4c}};
static const Guid MINE = {0x12345678, 1, 2, {3, 4, 5, 6, 7, 8, 9, 10}};

struct BufferDesc { u32 size, usage, bind, cpu, misc; };
struct TextureDesc { u32 width, height, mips, array, format, samples, quality, usage, bind, cpu, misc; };
struct LineDesc { u32 width, mips, array, format, usage, bind, cpu, misc; };
struct VolumeDesc { u32 width, height, depth, mips, format, usage, bind, cpu, misc; };
struct Initial { const void *data; u32 pitch, slice; };
struct Mapped { unsigned char *data; u32 row, depth; };
struct Element { const char *name; u32 index, format, slot, offset, kind, step; };
struct StreamOut { const char *name; u32 index; unsigned char first, count, slot; };
struct Viewport { int x, y; u32 width, height; float near_, far_; };
struct Box { u32 left, top, front, right, bottom, back; };
struct BlendDesc { int cover, enable[8]; u32 from, to, how, from_alpha, to_alpha, how_alpha; unsigned char mask[8]; };
struct DepthDesc { int enable; u32 write, compare; int stencil; unsigned char read_mask, write_mask; u32 front[4], back[4]; };
struct RasterDesc { u32 fill, cull; int front, bias; float clamp, slope; int clip, scissor, samples, lines; };
struct SamplerDesc { u32 filter, u, v, w; float bias; u32 anisotropy, compare; float border[4], least, most; };
struct SwapDesc { u32 width, height, rate, per, format, scan, scaling, samples, quality, usage, buffers; HANDLE window; int windowed; u32 effect, flags; };
enum : u32 { DEFAULT = 0, IMMUTABLE = 1, DYNAMIC = 2, STAGING = 3, CPU_WRITE = 0x10000, CPU_READ = 0x20000, READ = 1, WRITE = 2, READ_WRITE = 3, DISCARD = 4 };
enum : u32 { VERTEX_BUFFER = 1, INDEX_BUFFER = 2, CONSTANT_BUFFER = 4, SHADER_RESOURCE = 8, RENDER_TARGET = 0x20, DEPTH_STENCIL = 0x40 };
enum : u32 { RGBA8 = 28, FLOAT4 = 2, D32 = 40, R16 = 57, BC1 = 71, LEVEL_10_0 = 0xa000, LEVEL_10_1 = 0xa100 };

API u32 __stdcall D3D10CreateDevice(void *, u32, void *, u32, u32, void **);
API u32 __stdcall D3D10CreateDeviceAndSwapChain(void *, u32, void *, u32, u32, SwapDesc *, void **, void **);
API u32 __stdcall D3D10CreateDevice1(void *, u32, void *, u32, u32, u32, void **);
API u32 __stdcall D3D10CreateBlob(u32, void **);
API u32 __stdcall D3D10CompileShader(const char *, u32, const char *, const void *, void *, const char *, const char *, u32, void **, void **);
API u32 __stdcall D3D10ReflectShader(const void *, u32, void **);
API u32 __stdcall D3D10GetInputSignatureBlob(const void *, u32, void **);
API const char *__stdcall D3D10GetPixelShaderProfile(void *);
API HANDLE __stdcall LoadLibraryA(const char *);
API void *__stdcall GetProcAddress(HANDLE, const char *);
struct WindowClass { u32 style; void *procedure; int extra, more; HANDLE instance, icon, cursor, brush; const char *menu, *name; };
API unsigned short __stdcall RegisterClassA(const WindowClass *);
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API u32 __stdcall DefWindowProcA(HANDLE, u32, u32, u32);

template <int Slot, class R = u32, class... A> static R call(void *object, A... arguments)
{
    return (*(R(__stdcall ***)(void *, A...))object)[Slot](object, arguments...);
}
static u32 release(void *object) { return call<2>(object); }
static bool same_text(const char *a, const char *b)
{
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
}
static bool same_bytes(const void *a, const void *b, u32 count)
{
    for (u32 i = 0; i < count; ++i) if (((const unsigned char *)a)[i] != ((const unsigned char *)b)[i]) return false;
    return true;
}

static void *device;

static void *make_buffer(BufferDesc desc, const void *data = nullptr)
{
    Initial initial = {data, 0, 0};
    void *buffer = nullptr;
    call<71>(device, &desc, data ? &initial : nullptr, &buffer);
    return buffer;
}
static unsigned char *map_buffer(void *buffer, u32 how)
{
    unsigned char *data = nullptr;
    call<10>(buffer, how, 0u, &data);
    return data;
}
static Mapped map(void *texture, u32 how, u32 part = 0) // two dimensions: no word on depth, which must stay as it is
{
    Mapped mapped = {nullptr, 0, 0x7e57};
    call<10>(texture, part, how, 0u, &mapped);
    return mapped;
}

static void devices()
{
    void *same = nullptr, *newer = nullptr, *eleven = nullptr, *threads = nullptr, *dxgi = nullptr;
    say("a device asked for as itself", call<0>(device, &IID_Device, &same) == 0 && same == device);
    say("its 10.1 version is the same object", call<0>(device, &IID_Device1, &newer) == 0 && newer == device && call<100>(newer) == LEVEL_10_0);
    say("a device of Direct3D 11 behind it", call<0>(device, &IID_Device11, &eleven) == 0 && eleven && eleven != device && call<37>(eleven) == LEVEL_10_0);
    say("a DXGI device", call<0>(device, &IID_DxgiDevice, &dxgi) == 0 && dxgi);
    say("safe with threads from the start", call<0>(device, &IID_Multithread, &threads) == 0 && call<6>(threads) == 1);
    call<3, void>(threads), call<4, void>(threads);
    say("and not if it is told so", call<5>(threads, 0) == 1 && call<6>(threads) == 0 && call<5>(threads, 1) == 0);
    release(threads), release(dxgi), release(eleven), release(newer);
    say("references are counted", release(same) == 1);
    u32 support = 0, levels = 0;
    say("formats", call<90>(device, (u32)RGBA8, &support) == 0 && support & 0x4000 && call<91>(device, (u32)RGBA8, 1u, &levels) == 0 && levels == 1);
    u32 counters[3] = {7, 7, 7};
    call<92, void>(device, counters);
    say("no counters", !counters[0] && !counters[1] && !(counters[2] & 255));

    void *other = nullptr;
    say("a 10.1 device", D3D10CreateDevice1(nullptr, 0, nullptr, 0, LEVEL_10_1, 0x20, &other) == 0 && other && call<100>(other) == LEVEL_10_1);
    say("profiles", other && same_text(D3D10GetPixelShaderProfile(other), "ps_4_1") && same_text(D3D10GetPixelShaderProfile(device), "ps_4_0"));
    if (other) say("let go", release(other) == 0);
    other = (void *)1;
    say("no software driver", D3D10CreateDevice(nullptr, 3, nullptr, 0, 29, &other) & 0x80000000u && !other);
    HANDLE library = LoadLibraryA("d3d10_1.dll");
    say("loaded while it runs", library && GetProcAddress(library, "D3D10CreateDevice1") && !GetProcAddress(library, "D3D10NoSuchThing"));
}

static void resources()
{
    void *staging = make_buffer({64, STAGING, 0, CPU_READ | CPU_WRITE, 0});
    unsigned char *bytes = map_buffer(staging, WRITE);
    for (int i = 0; bytes && i < 64; ++i) bytes[i] = (unsigned char)(i * 3);
    call<11, void>(staging);
    bytes = map_buffer(staging, WRITE);
    bytes[5] = 200;
    call<11, void>(staging);
    bytes = map_buffer(staging, READ);
    say("a small write keeps the rest", bytes && bytes[5] == 200 && bytes[6] == 18 && bytes[63] == 189);
    call<11, void>(staging);
    void *owner = nullptr, *resource = nullptr;
    call<3, void>(staging, &owner);
    say("a buffer knows its device", owner == device);
    release(owner);
    say("a buffer asked for as a resource is the same", call<0>(staging, &IID_Resource, &resource) == 0 && resource == staging && release(resource) == 1);
    u32 kind = 0, value = 77, size = 4, out = 0;
    BufferDesc desc = {};
    call<7, void>(staging, &kind);
    call<12, void>(staging, &desc);
    say("a buffer describes itself", kind == 1 && desc.size == 64 && desc.usage == STAGING && desc.cpu == (CPU_READ | CPU_WRITE));
    say("private data", call<5>(staging, &MINE, 4u, &value) == 0 && call<4>(staging, &MINE, &size, &out) == 0 && out == 77 && size == 4);
    say("nothing left of it", release(staging) == 0);

    LineDesc line = {16, 1, 2, RGBA8, STAGING, 0, CPU_READ | CPU_WRITE, 0};
    u32 colours[2][16], *found = nullptr;
    for (u32 i = 0; i < 32; ++i) colours[i / 16][i % 16] = 0x01020300 + i;
    const Initial lines[2] = {{colours[0], 64, 0}, {colours[1], 64, 0}};
    void *a = nullptr, *b = nullptr;
    call<72>(device, &line, lines, &a);
    say("the second line of a texture with one dimension", call<10>(a, 1u, (u32)READ, 0u, &found) == 0 && found && same_bytes(found, colours[1], 64));
    call<11, void>(a, 1u);
    release(a);

    // Compressed: 16 rows of blocks, not 64 rows.
    TextureDesc block = {64, 64, 1, 1, BC1, 1, 0, STAGING, 0, CPU_READ | CPU_WRITE, 0};
    call<73>(device, &block, (void *)nullptr, &a);
    call<73>(device, &block, (void *)nullptr, &b);
    Mapped m = map(a, WRITE);
    for (u32 i = 0; i < 16 * 128; ++i) m.data[i / 128 * m.row + i % 128] = (unsigned char)(i % 128 + i / 128);
    call<11, void>(a, 0u);
    call<33, void>(device, b, a);
    m = map(b, READ);
    bool same = m.data && m.row >= 128 && m.depth == 0x7e57;
    for (u32 i = 0; same && i < 16 * 128; ++i) same = m.data[i / 128 * m.row + i % 128] == (unsigned char)(i % 128 + i / 128);
    call<11, void>(b, 0u);
    say("a compressed texture, mapped and copied", same);
    release(a), release(b);

    VolumeDesc volume = {8, 4, 5, 1, RGBA8, STAGING, 0, CPU_READ | CPU_WRITE, 0};
    call<74>(device, &volume, (void *)nullptr, &a);
    m = map(a, WRITE);
    for (u32 z = 0; z < 5; ++z) *(u32 *)(m.data + z * m.depth + 3 * m.row + 28) = 1000 + z;
    call<11, void>(a, 0u);
    m = map(a, READ);
    same = m.data != nullptr;
    for (u32 z = 0; same && z < 5; ++z) same = *(u32 *)(m.data + z * m.depth + 3 * m.row + 28) == 1000 + z;
    call<11, void>(a, 0u);
    say("every layer of a texture with depth", same);
    release(a);

    void *none = (void *)1;
    block.width = 0;
    u32 answer = call<73>(device, &block, (void *)nullptr, &none);
    say_number("a texture with no width: ", answer);
    say("what cannot be made is not made", answer & 0x80000000u && !none);
}

struct Scene { void *target, *view, *reading, *depth, *depth_view, *vertices, *indices, *colour, *layout, *vertex, *pixel; };
static Scene scene;

static void set_colour(float r, float g, float b, float a = 1)
{
    const float colour[4] = {r, g, b, a};
    call<34, void>(device, scene.colour, 0u, (void *)nullptr, colour, 0u, 0u);
}
static void clear(float grey)
{
    const float colour[4] = {grey, grey, grey, 1};
    call<35, void>(device, scene.view, colour);
    call<36, void>(device, scene.depth_view, 1u, 1.0f, 0u);
}
static u32 pixel(u32 x, u32 y)
{
    call<33, void>(device, scene.reading, scene.target);
    Mapped m = map(scene.reading, READ);
    u32 value = m.data ? *(u32 *)(m.data + y * m.row + 4 * x) : 0;
    call<11, void>(scene.reading, 0u);
    return value;
}

static void set_scene()
{
    const Viewport all = {0, 0, 32, 32, 0, 1};
    const u32 stride = 16, offset = 0;
    call<30, void>(device, 1u, &all);
    call<24, void>(device, 1u, &scene.view, scene.depth_view);
    call<11, void>(device, scene.layout);
    call<12, void>(device, 0u, 1u, &scene.vertices, &stride, &offset);
    call<13, void>(device, scene.indices, (u32)R16, 0u);
    call<18, void>(device, 4u); // triangles
    call<7, void>(device, scene.vertex);
    call<5, void>(device, scene.pixel);
    call<10, void>(device, 0u, 1u, &scene.colour);
}

static void drawing()
{
    TextureDesc desc = {32, 32, 1, 1, RGBA8, 1, 0, DEFAULT, RENDER_TARGET, 0, 0};
    call<73>(device, &desc, (void *)nullptr, &scene.target);
    desc.format = D32, desc.bind = DEPTH_STENCIL;
    call<73>(device, &desc, (void *)nullptr, &scene.depth);
    desc.format = RGBA8, desc.usage = STAGING, desc.bind = 0, desc.cpu = CPU_READ;
    call<73>(device, &desc, (void *)nullptr, &scene.reading);
    say("views to draw to", call<76>(device, scene.target, (void *)nullptr, &scene.view) == 0 && call<77>(device, scene.depth, (void *)nullptr, &scene.depth_view) == 0);
    void *resource = nullptr;
    call<7, void>(scene.view, &resource);
    TextureDesc found = {};
    if (resource) call<12, void>(resource, &found); // games use it as the texture it is
    say("a view gives its texture back", resource == scene.target && found.width == 32 && found.format == RGBA8);
    release(resource);

    // Two triangles over the lower left half, the second nearer; the indices pick them.
    static const float corners[6][4] = {{-1, -1, 0.5f, 1}, {-1, 1, 0.5f, 1}, {1, -1, 0.5f, 1}, {-1, -1, 0.25f, 1}, {-1, 1, 0.25f, 1}, {1, -1, 0.25f, 1}};
    static const unsigned short order[3] = {0, 1, 2};
    scene.vertices = make_buffer({sizeof corners, IMMUTABLE, VERTEX_BUFFER, 0, 0}, corners);
    scene.indices = make_buffer({8, DYNAMIC, INDEX_BUFFER, CPU_WRITE, 0});
    memcpy(map_buffer(scene.indices, DISCARD), order, sizeof order);
    call<11, void>(scene.indices);
    scene.colour = make_buffer({16, DEFAULT, CONSTANT_BUFFER, 0, 0});
    const Element element = {"POSITION", 0, FLOAT4, 0, 0, 0, 0};
    void *signature = nullptr;
    say("the signature of a shader", D3D10GetInputSignatureBlob(vertex_shader_4, sizeof vertex_shader_4, &signature) == 0 &&
        call<4>(signature) == sizeof vertex_signature && same_bytes(call<3, void *>(signature), vertex_signature, sizeof vertex_signature));
    say("shaders", call<78>(device, &element, 1u, call<3, void *>(signature), call<4>(signature), &scene.layout) == 0 &&
        call<79>(device, vertex_shader_4, sizeof vertex_shader_4, &scene.vertex) == 0 && call<82>(device, pixel_shader_4, sizeof pixel_shader_4, &scene.pixel) == 0);
    release(signature);

    set_scene();
    clear(0);
    set_colour(1, 0, 0);
    call<9, void>(device, 3u, 0u);
    say("a red triangle on black", pixel(2, 29) == 0xff0000ff && pixel(29, 2) == 0xff000000);
    set_colour(0, 1, 0);
    call<8, void>(device, 3u, 0u, 3);
    say("a nearer one over it, by its indices", pixel(2, 29) == 0xff00ff00);
    set_colour(0, 0, 1);
    call<14, void>(device, 3u, 1u, 0u, 0, 0u);
    say("and none through it", pixel(2, 29) == 0xff00ff00);

    void *shader = nullptr, *buffer = nullptr, *view = nullptr, *depth = nullptr, *index = nullptr;
    u32 stride = 0, offset = 9, format = 0;
    call<41, void>(device, &shader);
    call<46, void>(device, 0u, 1u, &buffer, &stride, &offset);
    say("what is set comes back", shader == scene.pixel && buffer == scene.vertices && stride == 16 && !offset);
    release(shader), release(buffer), buffer = nullptr;
    call<56, void>(device, 1u, &view, &depth);
    call<44, void>(device, 0u, 1u, &buffer);
    call<47, void>(device, &index, &format, &offset);
    say("and the rest of it", view == scene.view && depth == scene.depth_view && buffer == scene.colour && index == scene.indices && format == R16);
    release(view), release(depth), release(buffer), release(index);
    u32 count = 1;
    Viewport port = {};
    call<61, void>(device, &count, &port);
    say("the viewport in whole numbers", count == 1 && port.width == 32 && port.far_ == 1);

    const u32 occlusion[2] = {1, 0};
    void *query = nullptr;
    call<87>(device, occlusion, &query);
    clear(0);
    call<7, void>(query);
    call<9, void>(device, 3u, 0u);
    call<8, void>(query);
    u32 seen[2] = {}, waited = 0;
    while (call<9>(query, seen, 8u, 0u) == 1 && ++waited < 10000) Sleep(1);
    say("a query counts pixels", call<10>(query) == 8 && seen[0] > 400 && seen[0] < 600 && !seen[1]);
    release(query);
}

static void states()
{
    BlendDesc blend = {0, {1, 0, 0, 0, 0, 0, 0, 0}, 5, 6, 1, 2, 1, 1, {15, 15, 15, 15, 15, 15, 15, 15}}, found = {}; // its alpha over what is there
    void *state = nullptr, *set = nullptr;
    const float factor[4] = {1, 1, 1, 1};
    float factor_set[4] = {};
    u32 mask = 0;
    say("a blend state", call<83>(device, &blend, &state) == 0 && state);
    call<7, void>(state, &found);
    say("it describes itself", found.enable[0] == 1 && !found.enable[1] && found.from == 5 && found.to == 6 && found.mask[7] == 15);
    call<25, void>(device, state, factor, 0xffffffffu);
    call<57, void>(device, &set, factor_set, &mask);
    say("and is set", set == state && factor_set[3] == 1 && mask == 0xffffffffu);
    release(set);
    clear(0);
    set_colour(1, 1, 1, 0.5f);
    call<9, void>(device, 3u, 0u);
    u32 grey = pixel(2, 29) & 255;
    say("half of white over black", grey >= 126 && grey <= 129);
    call<25, void>(device, (void *)nullptr, factor, 0xffffffffu);
    release(state);
    say("no state of nothing", call<83>(device, (void *)nullptr, &state) & 0x80000000u && !state);

    RasterDesc raster = {3, 1, 0, 0, 0, 0, 1, 1, 0, 0};
    const int rect[4] = {0, 0, 16, 32};
    call<85>(device, &raster, &state);
    call<29, void>(device, state);
    call<31, void>(device, 1u, rect);
    clear(0);
    set_colour(1, 1, 0);
    call<9, void>(device, 3u, 0u);
    say("cut off by a rectangle", pixel(2, 29) == 0xff00ffff && pixel(20, 30) == 0xff000000);
    call<29, void>(device, (void *)nullptr);
    release(state);

    DepthDesc never = {1, 1, 1, 0, 255, 255, {1, 1, 1, 8}, {1, 1, 1, 8}};
    call<84>(device, &never, &state);
    call<26, void>(device, state, 0u);
    clear(0);
    call<9, void>(device, 3u, 0u);
    say("a depth test that never passes", state && pixel(2, 29) == 0xff000000);
    call<26, void>(device, (void *)nullptr, 0u);
    release(state);
}

static void texturing()
{
    u32 red_green[4 * 4], blue = 0xffff0000;
    for (u32 i = 0; i < 16; ++i) red_green[i] = i % 4 < 2 ? 0xff0000ff : 0xff00ff00;
    u32 smaller[4] = {blue, blue, blue, blue};
    const Initial parts[3] = {{red_green, 16, 0}, {smaller, 8, 0}, {&blue, 4, 0}};
    TextureDesc desc = {4, 4, 0, 1, RGBA8, 1, 0, DEFAULT, SHADER_RESOURCE, 0, 0}; // no count of sizes: all there are
    void *texture = nullptr, *view = nullptr, *sampler = nullptr, *shader = nullptr, *set = nullptr;
    say("a texture with all its sizes", call<73>(device, &desc, parts, &texture) == 0 && texture);
    if (!texture) return;
    call<12, void>(texture, &desc);
    say("three of them", desc.mips == 3);
    call<75>(device, texture, (void *)nullptr, &view);
    SamplerDesc point = {0, 3, 3, 3, 0, 1, 1, {0, 0, 0, 0}, 0, 1000};
    call<86>(device, &point, &sampler);
    say("a shader that samples", call<82>(device, texture_shader_4, sizeof texture_shader_4, &shader) == 0 && view && sampler);
    call<5, void>(device, shader);
    call<4, void>(device, 0u, 1u, &view);
    call<6, void>(device, 0u, 1u, &sampler);
    call<40, void>(device, 0u, 1u, &set);
    say("the texture that is set", set == view);
    release(set);
    clear(0);
    call<9, void>(device, 3u, 0u);
    say("the texture on the triangle", pixel(2, 29) == 0xff0000ff && pixel(20, 30) == 0xff00ff00);
    const Box right = {2, 0, 0, 4, 4, 1};
    u32 white[8];
    for (u32 &one : white) one = 0xffffffff;
    call<34, void>(device, texture, 0u, &right, white, 8u, 0u);
    clear(0);
    call<9, void>(device, 3u, 0u);
    say("half of it changed", pixel(2, 29) == 0xff0000ff && pixel(20, 30) == 0xffffffff);
    call<32, void>(device, scene.target, 0u, 28u, 0u, 0u, texture, 0u, (void *)nullptr);
    say("copied into a corner", pixel(28, 0) == 0xff0000ff && pixel(31, 3) == 0xffffffff && pixel(27, 0) == 0xff000000);
    void *nothing = nullptr;
    call<4, void>(device, 0u, 1u, &nothing);
    call<5, void>(device, scene.pixel);
    release(shader), release(sampler), release(view), release(texture);
}

static void shaders()
{
    void *blob = nullptr, *code = (void *)1, *errors = nullptr, *reflection = nullptr;
    say("a blob", D3D10CreateBlob(100, &blob) == 0 && call<4>(blob) == 100 && call<3, void *>(blob) && release(blob) == 0);
    static const char source[] = "cbuffer Paint { float4 colour; };\nfloat4 vertex(float4 at : POSITION) : SV_Position { return at; }\nfloat4 pixel(float4 at : SV_Position) : SV_Target { return colour.bgra; }\nvoid geometry() {}";
    say("a kind of shader that the compiler does not make, and it says so", D3D10CompileShader(source, sizeof source - 1, nullptr, nullptr, nullptr, "geometry", "gs_4_0", 0, &code, &errors) & 0x80000000u &&
        !code && errors && call<4>(errors) > 10 && call<3, char *>(errors)[0] == 'e');
    if (errors) release(errors);
    void *vertex = nullptr, *own_vertex = nullptr, *own_pixel = nullptr;
    say("shaders from their text", D3D10CompileShader(source, sizeof source - 1, nullptr, nullptr, nullptr, "vertex", "vs_4_0", 0, &vertex, &errors) == 0 && vertex && !errors &&
        D3D10CompileShader(source, sizeof source - 1, nullptr, nullptr, nullptr, "pixel", "ps_4_0", 0, &code, &errors) == 0 && code && !errors);
    if (!vertex || !code) return;
    say("Direct3D takes them", call<79>(device, call<3, void *>(vertex), call<4>(vertex), &own_vertex) == 0 && call<82>(device, call<3, void *>(code), call<4>(code), &own_pixel) == 0);
    set_scene();
    call<7, void>(device, own_vertex), call<5, void>(device, own_pixel);
    clear(0), set_colour(1, 0, 0);
    call<9, void>(device, 3u, 0u);
    say("and draws the same as with those that were compiled before", pixel(2, 29) == 0xffff0000 && pixel(29, 2) == 0xff000000);
    set_scene();
    release(own_vertex), release(own_pixel), release(vertex);

    say("a reflection", D3D10ReflectShader(call<3, void *>(code), call<4>(code), &reflection) == 0 && reflection);
    release(code);
    if (!reflection) return;
    struct { u32 desc[28], after; } shader = {{}, 0x7e57};
    call<3>(reflection, &shader);
    say("its description, and no more than that", shader.desc[3] == 1 && shader.desc[4] == 1 && shader.desc[5] == 1 && shader.desc[6] == 1 && shader.after == 0x7e57);
    void *buffer = call<5, void *>(reflection, "Paint"), *variable = buffer ? call<1, void *>(buffer, 0u) : nullptr, *type = variable ? call<1, void *>(variable) : nullptr;
    struct { const char *name; u32 offset, size, flags; void *value; u32 after[4]; } about = {nullptr, 9, 0, 0, nullptr, {0x7e57, 0x7e57, 0x7e57, 0x7e57}};
    if (variable) call<0>(variable, &about);
    say("a constant's name and place", about.name && same_text(about.name, "colour") && !about.offset && about.size == 16 && about.after[0] == 0x7e57 && about.after[2] == 0x7e57 && about.after[3] == 0x7e57);
    struct { u32 kind, type, rows, columns, elements, members, offset, after; } shape = {0, 0, 0, 0, 0, 0, 0, 0x7e57};
    if (type) call<0>(type, &shape);
    say("and its type", shape.kind == 1 && shape.type == 3 && shape.columns == 4 && shape.after == 0x7e57);
    struct { const char *name; u32 index, reg, system, component; unsigned char mask, used; u32 after; } output = {nullptr, 0, 0, 0, 0, 0, 0, 0x7e57};
    call<8>(reflection, 0u, &output);
    say("what it puts out", output.name && same_text(output.name, "SV_Target") && output.mask == 15 && output.after == 0x7e57);
    release(reflection);
}

// Macs have no geometry shaders and no stream output. A program must hear that when it makes one, and go on without.
static void not_on_a_mac()
{
    void *shader = (void *)1;
    u32 answer = call<80>(device, geometry_shader_4, sizeof geometry_shader_4, &shader);
    say_number("geometry shader: ", answer);
    say("a geometry shader is made or refused", answer & 0x80000000u ? !shader : shader != nullptr);
    if (shader) release(shader);
    shader = (void *)1;
    const StreamOut out = {"SV_Position", 0, 0, 4, 0};
    answer = call<81>(device, vertex_shader_4, sizeof vertex_shader_4, &out, 1u, 16u, &shader);
    say_number("stream output: ", answer);
    say("stream output is made or refused", answer & 0x80000000u ? !shader : shader != nullptr);
    if (shader) release(shader);
    clear(0);
    set_colour(1, 0, 1);
    call<9, void>(device, 3u, 0u);
    say("drawing goes on", pixel(2, 29) == 0xffff00ff);
}

static void swapping()
{
    WindowClass type = {0, (void *)DefWindowProcA, 0, 0, nullptr, nullptr, nullptr, nullptr, nullptr, "d3d10"};
    RegisterClassA(&type);
    HANDLE window = CreateWindowExA(0, "d3d10", "d3d10", 0x10cf0000, 0, 0, 320, 240, nullptr, nullptr, nullptr, nullptr);
    SwapDesc desc = {320, 240, 60, 1, RGBA8, 0, 0, 1, 0, 0x20, 1, window, 1, 0, 0};
    void *chain = nullptr, *own = nullptr, *back = nullptr, *view = nullptr, *reading = nullptr, *asked = nullptr;
    say("a device with a swap chain", D3D10CreateDeviceAndSwapChain(nullptr, 0, nullptr, 0, 29, &desc, &chain, &own) == 0 && chain && own && own != device);
    if (!chain || !own) return;
    say("a swap chain knows its device", call<7>(chain, &IID_Device, &asked) == 0 && asked == own);
    release(asked);
    const float orange[4] = {1, 0.5f, 0, 1};
    bool shown = true;
    static const u32 sizes[] = {320, 640, 200};
    for (u32 size : sizes) {
        if (size != 320) shown &= call<13>(chain, 1u, size, size / 2, (u32)RGBA8, 0u) == 0;
        shown &= call<9>(chain, 0u, &IID_Texture2D, &back) == 0 && call<76>(own, back, (void *)nullptr, &view) == 0;
        TextureDesc found = {};
        call<12, void>(back, &found);
        shown &= found.width == size;
        call<35, void>(own, view, orange);
        found.usage = STAGING, found.bind = 0, found.cpu = CPU_READ, found.misc = 0;
        call<73>(own, &found, (void *)nullptr, &reading);
        call<33, void>(own, reading, back);
        Mapped m = map(reading, READ);
        u32 middle = m.data ? *(u32 *)(m.data + 50 * m.row + 40) : 0; // half may be rounded to 127 or 128
        shown &= middle == 0xff007fff || middle == 0xff0080ff;
        call<11, void>(reading, 0u);
        release(reading), release(view), release(back);
        shown &= call<8>(chain, 0u, 0u) == 0;
    }
    say("shown, read back, and shown again in two other sizes", shown);
    release(chain);
    say("its device goes too", release(own) == 0);
}

extern "C" void __stdcall start()
{
    say("a device", D3D10CreateDevice(nullptr, 0, nullptr, 0, 29, &device) == 0 && device);
    if (!device) ExitProcess(1);
    devices();
    resources();
    drawing();
    states();
    texturing();
    shaders();
    not_on_a_mac();
    swapping();
    call<69, void>(device);
    call<70, void>(device);
    for (void *&object : (void *(&)[11])scene) release(object);
    say("everything is let go", release(device) == 0);
    ExitProcess(failures);
}
