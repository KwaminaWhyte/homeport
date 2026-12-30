// Direct3D 10 and 10.1: a triangle through shaders, what the device tells of itself, and what d3d10.dll says of shaders.
#include "objects.h"
#include "shaders.h"
struct BufferDesc { u32 size, usage, bind, cpu, misc; };
struct TextureDesc { u32 width, height, mips, array, format, samples, quality, usage, bind, cpu, misc; };
struct Initial { const void *data; u32 pitch, slice; };
struct Mapped { u8 *data; u32 row; };
struct Element { const char *name; u32 index, format, slot, offset, kind, step; };
struct Viewport { int x, y; u32 width, height; float near_, far_; };
struct SwapDesc { u32 width, height, rate, per, format, scan, scaling, samples, quality, usage, buffers; HANDLE window; int windowed; u32 effect, flags; };
struct TypeDesc { u32 kind, type, rows, columns, elements, members, offset, after; };
struct VariableDesc { const char *name; u32 start, size, flags; const void *first; u32 after; };
struct ParameterDesc { const char *name; u32 index, place, system, type; u8 mask, used; };
struct ShaderDesc { u32 version; const char *creator; u32 flags, buffers, binds, inputs, outputs, more[21], after; };
#define TEN(name, first) static const Guid name = {first, 0x342c, 0x4106, {0xa1, 0x9f, 0x4f, 0x27, 0x04, 0xf6, 0x89, 0xf0}}
TEN(IID_Texture2D, 0x9b7e4c04);
TEN(IID_Device, 0x9b7e4c0f);
TEN(IID_Device1, 0x9b7e4c8f);
TEN(IID_Multithread, 0x9b7e4e00);
static const Guid IID_Device11 = {0xdb6f6ddb, 0xac77, 0x4e88, {0x82, 0x53, 0x81, 0x9d, 0xf9, 0xbb, 0xf1, 0x40}};
enum : u32 { DEFAULT = 0, DYNAMIC = 2, STAGING = 3, CPU_WRITE = 0x10000, CPU_READ = 0x20000, READ = 1, DISCARD = 4, VERTEX_BUFFER = 1, CONSTANT_BUFFER = 4, TARGET = 0x20, DEPTH = 0x40, RGBA8 = 28, AFTER = 0x7e57 };
API int D3D10CreateDevice(void *, u32, void *, u32, u32, void **);
API int D3D10CreateDeviceAndSwapChain(void *, u32, void *, u32, u32, SwapDesc *, void **, void **);
API int D3D10CreateDevice1(void *, u32, void *, u32, u32, u32, void **);
API int D3D10CreateBlob(u64, void **);
API int D3D10CompileShader(const char *, u64, const char *, const void *, void *, const char *, const char *, u32, void **, void **);
API int D3D10ReflectShader(const void *, u64, void **);
API int D3D10GetInputSignatureBlob(const void *, u64, void **);
API const char *D3D10GetPixelShaderProfile(void *);

static void *device, *reading;
static bool same(const char *a, const char *b) { while (*a && *a == *b) ++a, ++b; return *a == *b; }
static void *make_buffer(BufferDesc desc, const void *data)
{
    const Initial initial = {data, 0, 0};
    void *buffer = nullptr;
    call<71>(device, &desc, &initial, &buffer);
    return buffer;
}
static u32 pixel(void *picture, u32 x, u32 y)
{
    call<33, void>(device, reading, picture);
    Mapped m = {};
    if (call<10>(reading, 0u, (u32)READ, 0u, &m) < 0) return 0x12345678;
    const u32 got = *(u32 *)(m.data + y * m.row + 4 * x);
    call<11, void>(reading, 0u);
    return got;
}

static void devices()
{
    void *again = nullptr, *newer = nullptr, *eleven = nullptr, *threads = nullptr, *other = nullptr;
    say("a device asked for as itself", call<0>(device, &IID_Device, &again) == 0 && again == device && call<0>(device, &IID_Device1, &newer) == 0 && call<100, u32>(newer) == 0xa000);
    say("a device of Direct3D 11 behind it", call<0>(device, &IID_Device11, &eleven) == 0 && eleven && call<37, u32>(eleven) == 0xa000);
    say("safe with threads", call<0>(device, &IID_Multithread, &threads) == 0 && call<6>(threads) == 1);
    release(threads), release(eleven), release(newer), release(again);
    u32 counters[4] = {7, 7, 7, AFTER};
    call<92, void>(device, counters);
    say("no counters", !counters[0] && !counters[1] && !counters[2] && counters[3] == AFTER);
    say("a 10.1 device", D3D10CreateDevice1(nullptr, 0, nullptr, 0, 0xa100, 0x20, &other) == 0 && other && call<100, u32>(other) == 0xa100);
    say("profiles", other && same(D3D10GetPixelShaderProfile(other), "ps_4_1") && same(D3D10GetPixelShaderProfile(device), "ps_4_0"));
    if (other) release(other);
}
static void drawing()
{
    void *picture = nullptr, *view = nullptr, *depth = nullptr, *depth_view = nullptr;
    TextureDesc desc = {32, 32, 1, 1, RGBA8, 1, 0, DEFAULT, TARGET, 0, 0};
    call<73>(device, &desc, (void *)nullptr, &picture);
    desc.usage = STAGING, desc.bind = 0, desc.cpu = CPU_READ;
    call<73>(device, &desc, (void *)nullptr, &reading);
    desc.usage = DEFAULT, desc.bind = DEPTH, desc.cpu = 0, desc.format = 40;
    call<73>(device, &desc, (void *)nullptr, &depth);
    say("views to draw to", call<76>(device, picture, (void *)nullptr, &view) == 0 && call<77>(device, depth, (void *)nullptr, &depth_view) == 0);
    static const float corners[3][4] = {{-1, -1, 0.5f, 1}, {-1, 1, 0.5f, 1}, {1, -1, 0.5f, 1}}, red[4] = {1, 0, 0, 1}, blue[4] = {0, 0, 1, 1}, black[4] = {0, 0, 0, 1};
    void *vertices = make_buffer({sizeof corners, DEFAULT, VERTEX_BUFFER, 0, 0}, corners);
    void *colour = make_buffer({16, DYNAMIC, CONSTANT_BUFFER, CPU_WRITE, 0}, red);
    const Element element = {"POSITION", 0, 2, 0, 0, 0, 0};
    void *layout = nullptr, *vertex = nullptr, *shader = nullptr;
    say("shaders", call<78>(device, &element, 1u, vertex_shader_4, (u64)sizeof vertex_shader_4, &layout) == 0 && call<79>(device, vertex_shader_4, (u64)sizeof vertex_shader_4, &vertex) == 0
        && call<82>(device, pixel_shader_4, (u64)sizeof pixel_shader_4, &shader) == 0);
    const Viewport all = {0, 0, 32, 32, 0, 1};
    const u32 stride = 16, offset = 0;
    call<30, void>(device, 1u, &all);
    call<24, void>(device, 1u, &view, depth_view);
    call<11, void>(device, layout);
    call<12, void>(device, 0u, 1u, &vertices, &stride, &offset);
    call<18, void>(device, 4u);
    call<7, void>(device, vertex);
    call<5, void>(device, shader);
    call<10, void>(device, 0u, 1u, &colour);
    call<35, void>(device, view, black);
    call<36, void>(device, depth_view, 1u, 1.0f, (u8)0); // a number with a point after three others
    call<9, void>(device, 3u, 0u);
    say("a red triangle on black", pixel(picture, 2, 29) == 0xff0000ff && pixel(picture, 29, 2) == 0xff000000);
    void *data = nullptr;
    say("a buffer is mapped by itself", call<10>(colour, (u32)DISCARD, 0u, &data) == 0 && data);
    if (data) memcpy(data, blue, 16);
    call<11, void>(colour);
    call<36, void>(device, depth_view, 1u, 1.0f, (u8)0);
    call<9, void>(device, 3u, 0u);
    say("and blue", pixel(picture, 2, 29) == 0xffff0000);
    void *set = nullptr, *owner = nullptr;
    call<41, void>(device, &set);
    call<3, void>(shader, &owner);
    say("the shader that is set, and whose it is", set == shader && owner == device);
    release(set), release(owner);
    call<69, void>(device);
    void *const objects[] = {picture, view, depth, depth_view, vertices, colour, layout, vertex, shader};
    for (void *object : objects) release(object);
}
static void showing()
{
    SwapDesc swap = {32, 32, 60, 1, RGBA8, 0, 0, 1, 0, 0x20, 2, make_window(32, 32), 1, 0, 0};
    void *other = nullptr, *chain = nullptr, *back = nullptr, *view = nullptr;
    say("a device with a swap chain", D3D10CreateDeviceAndSwapChain(nullptr, 0, nullptr, 0, 29, &swap, &chain, &other) == 0 && other && chain);
    if (!other || !chain) return;
    static const float green[4] = {0, 1, 0, 1};
    say("its picture", call<9>(chain, 0u, &IID_Texture2D, &back) == 0 && call<76>(other, back, (void *)nullptr, &view) == 0);
    call<35, void>(other, view, green);
    say("shown", call<8>(chain, 0u, 0u) == 0);
    release(view), release(back), release(chain), release(other);
}
static void about_shaders()
{
    void *blob = nullptr, *errors = nullptr, *all = nullptr;
    say("a blob", D3D10CreateBlob(20, &blob) == 0 && call<4, u64>(blob) == 20 && release(blob) == 0);
    say("no compiler for model 4, and it says so", D3D10CompileShader("x", 1, nullptr, nullptr, nullptr, "main", "ps_4_0", 0, &blob, &errors) < 0 && !blob && errors && call<4, u64>(errors) > 20);
    if (errors) release(errors);
    say("a signature", D3D10GetInputSignatureBlob(vertex_shader_4, sizeof vertex_shader_4, &blob) == 0 && call<4, u64>(blob) == sizeof vertex_signature);
    release(blob);
    ShaderDesc shader = {};
    TypeDesc type = {};
    VariableDesc value = {};
    ParameterDesc in = {};
    shader.after = type.after = value.after = AFTER;
    say("what is in a shader", D3D10ReflectShader(pixel_shader_4, sizeof pixel_shader_4, &all) == 0 && call<3>(all, &shader) == 0 && shader.version == 0x40 && shader.buffers == 1 && shader.inputs == 1);
    void *variable = call<1, void *>(call<4, void *>(all, 0u), 0u);
    say("its value", call<0>(variable, &value) == 0 && same(value.name, "colour") && value.size == 16 && call<0>(call<1, void *>(variable), &type) == 0 && type.columns == 4);
    say("what goes in", call<7>(all, 0u, &in) == 0 && same(in.name, "SV_Position") && in.mask == 15);
    say("nothing behind the shorter descriptions", shader.after == AFTER && type.after == AFTER && value.after == AFTER);
    release(all);
}

extern "C" void start()
{
    say("a device", D3D10CreateDevice(nullptr, 0, nullptr, 0, 29, &device) == 0 && device);
    if (!device) ExitProcess(1);
    devices();
    drawing();
    showing();
    about_shaders();
    release(reading);
    release(device);
    say("everything is let go", true);
    ExitProcess(failures);
}
