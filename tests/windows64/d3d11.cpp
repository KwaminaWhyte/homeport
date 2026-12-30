// Direct3D 11 and DXGI: a triangle through shaders, a swap chain, and the methods that Windows' tables have more than 100 of.
#include "objects.h"
#include "shaders.h"
struct BufferDesc { u32 size, usage, bind, cpu, misc, stride; };
struct TextureDesc { u32 width, height, mips, array, format, samples, quality, usage, bind, cpu, misc; };
struct Initial { const void *data; u32 pitch, slice; };
struct Mapped { u8 *data; u32 row, depth; };
struct Element { const char *name; u32 index, format, slot, offset, kind, step; };
struct Viewport { float x, y, width, height, near_, far_; };
struct SwapDesc { u32 width, height, rate, per, format, scan, scaling, samples, quality, usage, buffers; HANDLE window; int windowed; u32 effect, flags; };
struct AdapterDesc { wchar_t name[128]; u32 vendor, device, system, revision; u64 video, own, shared; u32 low; int high; };
static const Guid IID_Texture2D = {0x6f15aaf2, 0xd208, 0x4e89, {0x9a, 0xb4, 0x48, 0x95, 0x35, 0xd3, 0x4f, 0x9c}};
static const Guid IID_DxgiDevice = {0x54ec77fa, 0x1377, 0x44e6, {0x8c, 0x32, 0x88, 0xfd, 0x5f, 0x44, 0xc8, 0x4c}};
static const Guid IID_Factory = {0x7b7166ec, 0x21c7, 0x44ae, {0xb2, 0x1a, 0xc9, 0xae, 0x32, 0x1a, 0xe3, 0x69}};
static const Guid IID_Output6 = {0x068346e8, 0xaaec, 0x4b84, {0xad, 0xd7, 0x13, 0x7f, 0x51, 0x3f, 0x77, 0xa1}};
static const Guid IID_Nobody = {0x12345678, 0x1234, 0x4b84, {1, 2, 3, 4, 5, 6, 7, 8}}; // no such interface
struct OutputDesc1 { wchar_t name[32]; int left, top, right, bottom, attached; u32 rotation; HANDLE monitor; u32 bits, colours; float red[2], green[2], blue[2], white[2], least, most, most_whole; };
enum : u32 { DEFAULT = 0, DYNAMIC = 2, STAGING = 3, CPU_WRITE = 0x10000, CPU_READ = 0x20000, READ = 1, DISCARD = 4, VERTEX_BUFFER = 1, CONSTANT_BUFFER = 4, TARGET = 0x20, DEPTH = 0x40, RGBA8 = 28 };
API int D3D11CreateDevice(void *, u32, void *, u32, const u32 *, u32, u32, void **, u32 *, void **);
API int D3DCompile(const char *, u64, const char *, const void *, void *, const char *, const char *, u32, u32, void **, void **);
API int CreateDXGIFactory(const Guid *, void **);

static void *device, *context, *reading;
static void *make_buffer(BufferDesc desc, const void *data)
{
    const Initial initial = {data, 0, 0};
    void *buffer = nullptr;
    call<3>(device, &desc, &initial, &buffer);
    return buffer;
}
static u32 pixel(void *picture, u32 x, u32 y)
{
    call<46, void>(context, reading, 0u, 0u, 0u, 0u, picture, 0u, (void *)nullptr); // CopySubresourceRegion, nine arguments
    Mapped m = {};
    if (call<14>(context, reading, 0u, (u32)READ, 0u, &m)) return 0xdead;
    const u32 value = *(u32 *)(m.data + y * m.row + 4 * x);
    call<15, void>(context, reading, 0u);
    return value;
}

#include "../windows/shaders_from_text.h"

extern "C" void start()
{
    u32 level = 0;
    say("a device", D3D11CreateDevice(nullptr, 1, nullptr, 0, nullptr, 0, 7, &device, &level, &context) == 0 && device && context && level >= 0xa000);
    if (!device) ExitProcess(1);
    void *owner = nullptr;
    call<3, void>(context, &owner);
    say("a context knows its device", owner == device && release(owner) >= 1);

    void *picture = nullptr, *view = nullptr, *depth = nullptr, *depth_view = nullptr;
    TextureDesc desc = {32, 32, 1, 1, RGBA8, 1, 0, DEFAULT, TARGET, 0, 0};
    call<5>(device, &desc, (void *)nullptr, &picture);
    desc.usage = STAGING, desc.bind = 0, desc.cpu = CPU_READ;
    call<5>(device, &desc, (void *)nullptr, &reading);
    desc.usage = DEFAULT, desc.bind = DEPTH, desc.cpu = 0, desc.format = 40;
    call<5>(device, &desc, (void *)nullptr, &depth);
    say("views to draw to", call<9>(device, picture, (void *)nullptr, &view) == 0 && call<10>(device, depth, (void *)nullptr, &depth_view) == 0);

    static const float corners[3][4] = {{-1, -1, 0.5f, 1}, {-1, 1, 0.5f, 1}, {1, -1, 0.5f, 1}}, red[4] = {1, 0, 0, 1}, blue[4] = {0, 0, 1, 1}, black[4] = {0, 0, 0, 1};
    void *vertices = make_buffer({sizeof corners, DEFAULT, VERTEX_BUFFER, 0, 0, 0}, corners);
    void *colour = make_buffer({16, DYNAMIC, CONSTANT_BUFFER, CPU_WRITE, 0, 0}, red);
    const Element element = {"POSITION", 0, 2, 0, 0, 0, 0};
    void *layout = nullptr, *vertex = nullptr, *shader = nullptr;
    say("shaders", call<11>(device, &element, 1u, vertex_shader, (u64)sizeof vertex_shader, &layout) == 0 && call<12>(device, vertex_shader, (u64)sizeof vertex_shader, (void *)nullptr, &vertex) == 0 &&
        call<15>(device, pixel_shader, (u64)sizeof pixel_shader, (void *)nullptr, &shader) == 0);
    say("a shader that is none is refused, and nothing is made", call<15>(device, red, (u64)16, (void *)nullptr, (void **)&owner) < 0);

    const Viewport all = {0, 0, 32, 32, 0, 1};
    const u32 stride = 16, offset = 0;
    call<44, void>(context, 1u, &all);
    call<33, void>(context, 1u, &view, depth_view);
    call<17, void>(context, layout);
    call<18, void>(context, 0u, 1u, &vertices, &stride, &offset);
    call<24, void>(context, 4u);
    call<11, void>(context, vertex, (void *)nullptr, 0u);
    call<9, void>(context, shader, (void *)nullptr, 0u);
    call<16, void>(context, 0u, 1u, &colour);
    call<50, void>(context, view, black);
    call<53, void>(context, depth_view, 1u, 1.0f, (u8)0); // a number with a point after three others
    call<13, void>(context, 3u, 0u);
    say("a red triangle on black", pixel(picture, 2, 29) == 0xff0000ff && pixel(picture, 29, 2) == 0xff000000);
    Mapped m = {};
    call<14>(context, colour, 0u, (u32)DISCARD, 0u, &m);
    if (m.data) memcpy(m.data, blue, 16);
    call<15, void>(context, colour, 0u);
    call<50, void>(context, view, black);
    call<13, void>(context, 3u, 0u);
    say("nothing is drawn at the same depth", pixel(picture, 2, 29) == 0xff000000);
    call<53, void>(context, depth_view, 1u, 0.75f, (u8)0);
    call<13, void>(context, 3u, 0u);
    say("and it is before one further away", pixel(picture, 2, 29) == 0xffff0000);
    void *set = nullptr;
    call<74, void>(context, &set, (void *)nullptr, (u32 *)nullptr);
    say("the shader that is set", set == shader);
    release(set);
    Viewport found = {};
    u32 count = 1;
    call<95, void>(context, &count, &found);
    say("and the part to draw in", count == 1 && found.width == 32 && found.far_ == 1);

    Own own = {own_table, 1, 0};
    say("Windows keeps an object of the program's", call<6>(colour, &MINE, &own) == 0 && own.count == 2 && call<6>(colour, &MINE, (void *)nullptr) == 0 && own.count == 1);

    void *dxgi = nullptr, *adapter = nullptr, *factory = nullptr, *chain = nullptr, *back = nullptr;
    AdapterDesc about = {};
    say("the card and its name", call<0>(device, &IID_DxgiDevice, &dxgi) == 0 && call<7>(dxgi, &adapter) == 0 && call<8>(adapter, &about) == 0 && about.name[0] && about.name[1] && about.vendor);
    say("what made it", call<6>(adapter, &IID_Factory, &factory) == 0 && factory);
    void *output = nullptr, *newest = nullptr, *none = &adapter;
    if (call<7>(adapter, 0u, &output) == 0) { // where there is a screen
        OutputDesc1 screen = {};
        screen.most_whole = -1;
        say("a screen's newest interface", call<0>(output, &IID_Output6, &newest) == 0 && newest && call<27>(newest, &screen) == 0 && screen.right > screen.left && screen.bits >= 8
            && screen.name[0] && screen.most_whole != -1);
        release(newest), release(output);
    }
    say("an interface that nobody has", (u32)call<0>(adapter, &IID_Nobody, &none) == 0x80004002 && !none);
    void *other = nullptr;
    say("a factory of its own", CreateDXGIFactory(&IID_Factory, &other) == 0 && other && call<8>(other, make_window(32, 32), 0u) == 0);
    release(other);
    SwapDesc swap = {32, 32, 60, 1, RGBA8, 0, 0, 1, 0, 0x20, 2, make_window(32, 32), 1, 0, 0};
    say("a swap chain", call<10>(factory, device, &swap, &chain) == 0 && chain);
    if (chain) {
        void *screen = nullptr;
        SwapDesc told = {};
        say("its picture", call<9>(chain, 0u, &IID_Texture2D, &back) == 0 && call<9>(device, back, (void *)nullptr, &screen) == 0);
        say("it knows its window", call<12>(chain, &told) == 0 && told.window == swap.window && told.width == 32);
        call<50, void>(context, screen, blue);
        say("drawn on and shown", pixel(back, 5, 5) == 0xffff0000 && call<8>(chain, 0u, 0u) == 0);
        release(screen), release(back), release(chain);
    }
    release(factory), release(adapter), release(dxgi);
    from_text::check();
    call<110, void>(context);
    void *const objects[] = {picture, view, depth, depth_view, reading, vertices, colour, layout, vertex, shader, context};
    for (void *object : objects) release(object);
    release(device);
    say("everything is let go", true);
    ExitProcess(failures);
}
