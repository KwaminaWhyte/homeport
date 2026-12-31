// A 32-bit Windows program that uses Direct3D 11 in the ways games do, and reads back what was drawn and computed.
#include "report.h"
#include "shaders.h"
#include "own_object.h"

struct Guid { u32 a; unsigned short b, c; unsigned char d[8]; };
static const Guid IID_Texture2D = {0x6f15aaf2, 0xd208, 0x4e89, {0x9a, 0xb4, 0x48, 0x95, 0x35, 0xd3, 0x4f, 0x9c}};
static const Guid IID_Resource = {0xdc8e63f3, 0xd12b, 0x4952, {0xb4, 0x7b, 0x5e, 0x45, 0x02, 0x6a, 0x86, 0x2d}};
static const Guid IID_DxgiDevice = {0x54ec77fa, 0x1377, 0x44e6, {0x8c, 0x32, 0x88, 0xfd, 0x5f, 0x44, 0xc8, 0x4c}};
static const Guid MINE = {0x12345678, 1, 2, {3, 4, 5, 6, 7, 8, 9, 10}};

struct BufferDesc { u32 size, usage, bind, cpu, misc, stride; };
struct TextureDesc { u32 width, height, mips, array, format, samples, quality, usage, bind, cpu, misc; };
struct VolumeDesc { u32 width, height, depth, mips, format, usage, bind, cpu, misc; };
struct Initial { const void *data; u32 pitch, slice; };
struct Mapped { unsigned char *data; u32 row, depth; };
struct Element { const char *name; u32 index, format, slot, offset, kind, step; };
struct StreamOut { u32 stream; const char *name; u32 index; unsigned char first, count, slot; };
struct Viewport { float x, y, width, height, near_, far_; };
struct SwapDesc { u32 width, height, rate, per, format, scan, scaling, samples, quality, usage, buffers; HANDLE window; int windowed; u32 effect, flags; };
enum : u32 { DEFAULT = 0, DYNAMIC = 2, STAGING = 3, CPU_WRITE = 0x10000, CPU_READ = 0x20000, READ = 1, WRITE = 2, READ_WRITE = 3, DISCARD = 4, NO_OVERWRITE = 5 };
enum : u32 { VERTEX_BUFFER = 1, CONSTANT_BUFFER = 4, RENDER_TARGET = 0x20, UNORDERED = 0x80, RGBA8 = 28, FLOAT4 = 2, BC1 = 71, KEEP = 0xffffffffu };

API u32 __stdcall D3D11CreateDevice(void *, u32, void *, u32, const u32 *, u32, u32, void **, u32 *, void **);
API int __stdcall D3DCompile(const char *, u32, const char *, const void *, void *, const char *, const char *, u32, u32, void **, void **);
API u32 __stdcall CreateDXGIFactory(const Guid *, void **);
struct WindowClass { u32 style; void *procedure; int extra, more; HANDLE instance, icon, cursor, brush; const char *menu, *name; };
API unsigned short __stdcall RegisterClassA(const WindowClass *);
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API u32 __stdcall DefWindowProcA(HANDLE, u32, u32, u32);

template <int Slot, class R = u32, class... A> static R call(void *object, A... arguments)
{
    return (*(R(__stdcall ***)(void *, A...))object)[Slot](object, arguments...);
}
static u32 release(void *object) { return call<2>(object); }

static void *device, *context;
#include "reflected_structs.h"

static void *make_buffer(BufferDesc desc, const void *data = nullptr)
{
    Initial initial = {data, 0, 0};
    void *buffer = nullptr;
    call<3>(device, &desc, data ? &initial : nullptr, &buffer);
    return buffer;
}
static Mapped map(void *on, void *resource, u32 how)
{
    Mapped mapped = {};
    call<14>(on, resource, 0u, how, 0u, &mapped);
    return mapped;
}
static void unmap(void *on, void *resource) { call<15, void>(on, resource, 0u); }

// Objects kept with a resource, under a name: the program's own ones, and the kit's.
static void kept_objects()
{
    const u32 MORE_DATA = 0x887a0003u, NOT_FOUND = 0x887a0002u;
    OwnObject own = {own_table, 1, 0};
    void *buffer = make_buffer({64, DEFAULT, VERTEX_BUFFER, 0, 0, 0}), *other = make_buffer({64, DEFAULT, VERTEX_BUFFER, 0, 0, 0});
    say("a resource keeps the program's own object", call<6>(buffer, &MINE, &own) == 0 && own.count == 2);
    struct { void *object; u32 guard; } got = {nullptr, 0x5a5a5a5a};
    u32 size = 0;
    say("its size is 4 bytes", call<4>(buffer, &MINE, &size, (void *)nullptr) == 0 && size == 4 && own.count == 2);
    size = 2;
    say("too little room for it", call<4>(buffer, &MINE, &size, &got) == MORE_DATA && size == 4 && own.count == 2 && !got.object);
    size = 4;
    say("the same object comes back, held once more", call<4>(buffer, &MINE, &size, &got) == 0 && size == 4 && got.object == &own &&
        got.guard == 0x5a5a5a5a && own.count == 3);
    own_release(&own);
    say("an object of the kit's instead lets it go", call<6>(buffer, &MINE, other) == 0 && own.count == 1);
    size = 4;
    got.object = nullptr;
    say("and comes back as itself", call<4>(buffer, &MINE, &size, &got) == 0 && got.object == other && release(other) == 2);
    say("no object forgets it", call<6>(buffer, &MINE, (void *)nullptr) == 0 && call<4>(buffer, &MINE, &size, &got) == NOT_FOUND && release(other) == 0);
    const u32 eight[2] = {1, 2};
    u32 back[2] = {};
    size = 8;
    say("eight bytes of data stay data", call<5>(buffer, &MINE, 8u, eight) == 0 && call<4>(buffer, &MINE, &size, back) == 0 && size == 8 && back[0] == 1 && back[1] == 2);
    call<6>(buffer, &MINE, &own);
    release(buffer);
    say("a resource that goes lets its object go", own.count == 1);
    call<36>(device, &MINE, &own);
    size = 4;
    say("a device keeps one too", own.count == 2 && call<34>(device, &MINE, &size, &got) == 0 && got.object == &own && own.count == 3);
    call<36>(device, &MINE, (void *)nullptr);
    void *same = nullptr;
    say("the device's own functions work on it", (*(u32(__stdcall ***)(void *, const Guid *, void **))device)[0](&own, &MINE, &same) == 0 && same == &own && own.asked == 1 && own.count == 3);
}

static void buffers()
{
    void *staging = make_buffer({64, STAGING, 0, CPU_READ | CPU_WRITE, 0, 0});
    Mapped m = map(context, staging, WRITE);
    for (int i = 0; i < 64; ++i) m.data[i] = (unsigned char)(i * 3);
    unmap(context, staging);
    m = map(context, staging, READ);
    bool same = true;
    for (int i = 0; i < 64; ++i) same &= m.data[i] == (unsigned char)(i * 3);
    unmap(context, staging);
    say("what Map WRITE wrote is there", same);
    m = map(context, staging, WRITE);
    m.data[5] = 200;
    unmap(context, staging);
    m = map(context, staging, READ_WRITE);
    say("a small write keeps the rest", m.data[5] == 200 && m.data[6] == 18 && m.data[63] == 189);
    unmap(context, staging);

    void *owner = nullptr;
    call<3, void>(staging, &owner);
    say("a buffer knows its device", owner == device);
    release(owner);
    owner = nullptr;
    call<3, void>(context, &owner);
    say("a context knows its device", owner == device);
    release(owner);

    u32 kind = 0;
    BufferDesc desc = {};
    call<7, void>(staging, &kind);
    call<10, void>(staging, &desc);
    say("a buffer describes itself", kind == 1 && desc.size == 64 && desc.usage == STAGING);

    // Two of them mapped one after the other are in places of their own, as memory that is only borrowed is not.
    void *pair[2];
    unsigned char *places[2];
    for (int i = 0; i < 2; ++i) {
        pair[i] = make_buffer({0x40000, DYNAMIC, VERTEX_BUFFER, CPU_WRITE, 0, 0});
        m = map(context, pair[i], DISCARD);
        places[i] = m.data;
        memset(m.data, i + 1, 0x40000);
        unmap(context, pair[i]);
    }
    say("a mapped buffer is the card's own memory", places[0] && places[1] && (places[0] + 0x40000 <= places[1] || places[1] + 0x40000 <= places[0]));
    m = map(context, pair[0], NO_OVERWRITE);
    say("adding to a buffer finds what was there", m.data == places[0] && m.data[0] == 1 && m.data[0x3ffff] == 1);
    unmap(context, pair[0]);
    release(pair[0]), release(pair[1]);

    u32 value = 77, size = 4, out = 0;
    say("private data", call<5>(staging, &MINE, 4u, &value) == 0 && call<4>(staging, &MINE, &size, &out) == 0 && out == 77 && size == 4);
    release(staging);
}

static void textures()
{
    // Compressed: 16 rows of blocks, not 64 rows.
    TextureDesc desc = {64, 64, 1, 1, BC1, 1, 0, STAGING, 0, CPU_READ | CPU_WRITE, 0};
    void *a = nullptr, *b = nullptr;
    call<5>(device, &desc, (void *)nullptr, &a);
    call<5>(device, &desc, (void *)nullptr, &b);
    Mapped m = map(context, a, WRITE);
    for (u32 y = 0; y < 16; ++y) {
        for (u32 x = 0; x < 128; ++x) m.data[y * m.row + x] = (unsigned char)(x + y);
    }
    unmap(context, a);
    call<47, void>(context, b, a);
    m = map(context, b, READ);
    bool same = m.row >= 128;
    for (u32 y = 0; same && y < 16; ++y) {
        for (u32 x = 0; x < 128; ++x) same &= m.data[y * m.row + x] == (unsigned char)(x + y);
    }
    unmap(context, b);
    say("a compressed texture, mapped and copied", same);
    release(a), release(b);

    VolumeDesc volume = {8, 4, 5, 1, RGBA8, STAGING, 0, CPU_READ | CPU_WRITE, 0};
    call<6>(device, &volume, (void *)nullptr, &a);
    m = map(context, a, WRITE);
    for (u32 z = 0; z < 5; ++z) *(u32 *)(m.data + z * m.depth + 3 * m.row + 28) = 1000 + z;
    unmap(context, a);
    m = map(context, a, READ);
    same = true;
    for (u32 z = 0; z < 5; ++z) same &= *(u32 *)(m.data + z * m.depth + 3 * m.row + 28) == 1000 + z;
    unmap(context, a);
    say("every layer of a texture with depth", same);
    release(a);
}

struct Scene { void *target, *view, *reading, *vertices, *colour, *layout, *vertex, *pixel; };
static Scene scene;

static void set_colour(void *on, float r, float g, float b)
{
    Mapped m = map(on, scene.colour, DISCARD);
    const float colour[4] = {r, g, b, 1};
    memcpy(m.data, colour, sizeof colour);
    unmap(on, scene.colour);
}
static void draw(void *on)
{
    const Viewport all = {0, 0, 32, 32, 0, 1};
    const u32 stride = 16, offset = 0;
    call<44, void>(on, 1u, &all);
    call<33, void>(on, 1u, &scene.view, (void *)nullptr);
    call<17, void>(on, scene.layout);
    call<18, void>(on, 0u, 1u, &scene.vertices, &stride, &offset);
    call<24, void>(on, 4u); // triangles
    call<11, void>(on, scene.vertex, (void *)nullptr, 0u);
    call<9, void>(on, scene.pixel, (void *)nullptr, 0u);
    call<16, void>(on, 0u, 1u, &scene.colour);
    call<13, void>(on, 3u, 0u);
}
static u32 pixel(u32 x, u32 y)
{
    call<47, void>(context, scene.reading, scene.target);
    Mapped m = map(context, scene.reading, READ);
    u32 value = m.data ? *(u32 *)(m.data + y * m.row + 4 * x) : 0;
    unmap(context, scene.reading);
    return value;
}
static void clear(float grey)
{
    const float colour[4] = {grey, grey, grey, 1};
    call<50, void>(context, scene.view, colour);
}

static void drawing()
{
    TextureDesc desc = {32, 32, 1, 1, RGBA8, 1, 0, DEFAULT, RENDER_TARGET, 0, 0};
    call<5>(device, &desc, (void *)nullptr, &scene.target);
    desc.usage = STAGING, desc.bind = 0, desc.cpu = CPU_READ;
    call<5>(device, &desc, (void *)nullptr, &scene.reading);
    say("a view to draw to", call<9>(device, scene.target, (void *)nullptr, &scene.view) == 0 && scene.view);

    void *resource = nullptr, *asked = nullptr;
    call<7, void>(scene.view, &resource);
    TextureDesc found = {};
    if (resource) call<10, void>(resource, &found); // games use it as the texture it is
    say("a view gives its texture back", resource == scene.target && found.width == 32 && found.format == RGBA8);
    release(resource);
    call<0>(scene.target, &IID_Resource, &asked);
    say("a texture asked for as a resource is the same", asked == scene.target);
    release(asked);
    struct { u32 format, dimension, slice, more; } view = {};
    call<8, void>(scene.view, &view);
    say("a view describes itself", view.format == RGBA8 && view.dimension == 4);

    // A triangle over the lower left half.
    static const float corners[3][4] = {{-1, -1, 0.5f, 1}, {-1, 1, 0.5f, 1}, {1, -1, 0.5f, 1}};
    scene.vertices = make_buffer({sizeof corners, DYNAMIC, VERTEX_BUFFER, CPU_WRITE, 0, 0});
    scene.colour = make_buffer({16, DYNAMIC, CONSTANT_BUFFER, CPU_WRITE, 0, 0});
    Mapped m = map(context, scene.vertices, DISCARD);
    memcpy(m.data, corners, 32);
    unmap(context, scene.vertices);
    m = map(context, scene.vertices, NO_OVERWRITE);
    memcpy(m.data + 32, corners[2], 16);
    unmap(context, scene.vertices);
    const Element element = {"POSITION", 0, FLOAT4, 0, 0, 0, 0};
    say("shaders", call<11>(device, &element, 1u, vertex_shader, sizeof vertex_shader, &scene.layout) == 0 &&
        call<12>(device, vertex_shader, sizeof vertex_shader, (void *)nullptr, &scene.vertex) == 0 &&
        call<15>(device, pixel_shader, sizeof pixel_shader, (void *)nullptr, &scene.pixel) == 0);
    clear(0);
    set_colour(context, 1, 0, 0);
    draw(context);
    say("a red triangle on black", pixel(2, 29) == 0xff0000ff && pixel(29, 2) == 0xff000000);

    void *shader = nullptr;
    call<74, void>(context, &shader, (void *)nullptr, (u32 *)nullptr);
    say("the shader that is set", shader == scene.pixel);
    release(shader);

    // How many pixels a draw covered.
    const u32 occlusion[2] = {1, 0};
    void *query = nullptr;
    call<24>(device, occlusion, &query);
    call<27, void>(context, query);
    draw(context);
    call<28, void>(context, query);
    u32 seen[2] = {}, size = call<7>(query), waited = 0;
    while (call<29>(context, query, seen, 8u, 0u) == 1 && ++waited < 10000) Sleep(1);
    say("a query counts pixels", size == 8 && seen[0] > 400 && seen[0] < 600 && !seen[1]);
    release(query);

    // Counts of all ones leave alone what is set.
    clear(0);
    set_colour(context, 0, 1, 0);
    draw(context);
    call<34, void>(context, KEEP, (void *)nullptr, (void *)nullptr, 1u, 0u, (void *)nullptr, (void *)nullptr);
    void *still = nullptr;
    call<89, void>(context, 1u, &still, (void *)nullptr);
    say("keeping the views that are set", still == scene.view && pixel(2, 29) == 0xff00ff00);
    if (still) release(still);
}

static void deferred()
{
    void *later = nullptr, *list = nullptr;
    bool made = call<27>(device, 0u, &later) == 0 && later;
    say("a deferred context", made && call<112>(later) == 1 && call<112>(context) == 0);
    if (!made) return;
    set_colour(later, 0, 0, 1);
    draw(later);
    say("a command list", call<114>(later, 0, &list) == 0 && list);
    clear(0);
    say("nothing is drawn before it is played", pixel(2, 29) == 0xff000000);
    call<58, void>(context, list, 1);
    say("a list played draws its triangle", pixel(2, 29) == 0xffff0000 && pixel(29, 2) == 0xff000000);
    release(list), release(later);
}

static void computing()
{
    void *numbers = make_buffer({64, DEFAULT, UNORDERED, 0, 0x40 /* structured */, 4});
    void *reading = make_buffer({64, STAGING, 0, CPU_READ, 0, 0}), *view = nullptr, *shader = nullptr, *set = nullptr;
    say("a view to compute into", call<8>(device, numbers, (void *)nullptr, &view) == 0 && view);
    say("a compute shader", call<18>(device, compute_shader, sizeof compute_shader, (void *)nullptr, &shader) == 0 && shader);
    if (!view || !shader) return;
    call<69, void>(context, shader, (void *)nullptr, 0u);
    call<68, void>(context, 0u, 1u, &view, (u32 *)nullptr);
    call<106, void>(context, 0u, 1u, &set);
    say("the view that is set", set == view);
    if (set) release(set);
    call<41, void>(context, 4u, 1u, 1u);
    void *none = nullptr;
    call<68, void>(context, 0u, 1u, &none, (u32 *)nullptr);
    call<47, void>(context, reading, numbers);
    Mapped m = map(context, reading, READ);
    bool right = m.data != nullptr;
    for (u32 i = 0; right && i < 16; ++i) right = ((u32 *)m.data)[i] == 3 * i;
    unmap(context, reading);
    say("sixteen numbers computed", right);
    release(shader), release(view), release(reading), release(numbers);
}

// Macs have no geometry shaders and no stream output. DXVK takes the shader all the same, and a draw with it must not harm
// the rest of the picture. Stream output is refused, and the program must get nothing then.
static void not_on_a_mac()
{
    void *shader = (void *)1;
    u32 answer = call<13>(device, geometry_shader, sizeof geometry_shader, (void *)nullptr, &shader);
    say_number("geometry shader: ", answer);
    say("a geometry shader is made or refused", answer & 0x80000000u ? !shader : shader != nullptr);
    if (!(answer & 0x80000000u)) {
        clear(0);
        set_colour(context, 1, 1, 1);
        call<23, void>(context, shader, (void *)nullptr, 0u);
        call<24, void>(context, 1u); // points
        call<13, void>(context, 3u, 0u);
        call<111, void>(context);
        call<23, void>(context, (void *)nullptr, (void *)nullptr, 0u);
        set_colour(context, 1, 0, 1);
        draw(context);
        say("drawing goes on after a draw with one", pixel(2, 29) == 0xffff00ff);
        release(shader);
    }
    shader = (void *)1;
    const StreamOut out = {0, "SV_Position", 0, 0, 4, 0};
    const u32 stride = 16;
    answer = call<14>(device, vertex_shader, sizeof vertex_shader, &out, 1u, &stride, 1u, 0u, (void *)nullptr, &shader);
    say_number("stream output: ", answer);
    say("stream output is made or refused", answer & 0x80000000u ? !shader : shader != nullptr);
    if (shader) release(shader);
}

#include "shaders_from_text.h"

static void swapping()
{
    WindowClass type = {0, (void *)DefWindowProcA, 0, 0, nullptr, nullptr, nullptr, nullptr, nullptr, "d3d11"};
    RegisterClassA(&type);
    HANDLE window = CreateWindowExA(0, "d3d11", "d3d11", 0x10cf0000, 0, 0, 320, 240, nullptr, nullptr, nullptr, nullptr);
    void *dxgi = nullptr, *adapter = nullptr, *factory = nullptr, *chain = nullptr, *back = nullptr, *view = nullptr;
    call<0>(device, &IID_DxgiDevice, &dxgi);
    call<7>(dxgi, &adapter);
    static const Guid factory_id = {0x7b7166ec, 0x21c7, 0x44ae, {0xb2, 0x1a, 0xc9, 0xae, 0x32, 0x1a, 0xe3, 0x69}};
    call<6>(adapter, &factory_id, &factory);
    SwapDesc desc = {320, 240, 60, 1, RGBA8, 0, 0, 1, 0, 0x20, 2, window, 1, 0, 0};
    say("a swap chain", window && factory && call<10>(factory, device, &desc, &chain) == 0 && chain);
    if (!chain) return;
    const float grey[4] = {0.5f, 0.5f, 0.5f, 1};
    bool shown = true;
    static const u32 sizes[] = {320, 640, 200};
    for (u32 size : sizes) {
        if (size != 320) shown &= call<13>(chain, 2u, size, size / 2, (u32)RGBA8, 0u) == 0;
        shown &= call<9>(chain, 0u, &IID_Texture2D, &back) == 0 && call<9>(device, back, (void *)nullptr, &view) == 0;
        TextureDesc found = {};
        call<10, void>(back, &found);
        shown &= found.width == size;
        call<50, void>(context, view, grey);
        release(view), release(back);
        shown &= call<8>(chain, 0u, 0u) == 0;
    }
    say("shown, and shown again in two other sizes", shown);
    SwapDesc now = {};
    say("the swap chain describes itself", call<12>(chain, &now) == 0 && now.width == 200 && now.height == 100 && now.window == window);
    release(chain), release(factory), release(adapter), release(dxgi);
}

extern "C" void __stdcall start()
{
    u32 level = 0;
    say("a device", D3D11CreateDevice(nullptr, 1, nullptr, 0, nullptr, 0, 7, &device, &level, &context) == 0 && device && context);
    if (!device) ExitProcess(1);
    say_number("feature level: ", level);
    say("feature level 10 or later", level >= 0xa000 && call<37>(device) == level && call<38>(device) == 0);
    buffers();
    kept_objects();
    textures();
    drawing();
    deferred();
    computing();
    from_text::check();
    reflected_structs();
    not_on_a_mac();
    swapping();
    call<110, void>(context);
    for (void *&object : (void *(&)[8])scene) release(object);
    release(context), release(device);
    say("everything is let go", true);
    ExitProcess(failures);
}
