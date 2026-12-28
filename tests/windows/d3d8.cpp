// A 32-bit Windows program that uses Direct3D 8 in the ways games do, with and without shaders, and reads back what was drawn.
// Methods are called by their place in the interface's table, so this also checks the order of the tables.
#include "report.h"
#include "own_object.h"

struct Guid { u32 a; unsigned short b, c; unsigned char d[8]; };
static const Guid IID_Unknown = {0, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
static const Guid IID_BaseTexture = {0xb4211cfa, 0x51b9, 0x4a9f, {0xab, 0x78, 0xdb, 0x99, 0xb2, 0xbb, 0x67, 0x8e}};
static const Guid IID_Texture = {0xe4cdd575, 0x2866, 0x4f01, {0xb1, 0x2e, 0x7e, 0xec, 0xe1, 0xec, 0x93, 0x58}};
static const Guid MINE = {0x12345678, 1, 2, {3, 4, 5, 6, 7, 8, 9, 10}};

struct WindowClass { u32 style; void *procedure; int extra, more; HANDLE instance, icon, cursor, brush; const char *menu, *name; };
struct Present { u32 width, height, format, count, samples, effect; HANDLE window; int windowed, auto_depth; u32 depth_format, flags, refresh, interval; };
struct Creation { u32 adapter, type; HANDLE focus; u32 behavior; };
struct Mode { u32 width, height, refresh, format; };
struct Identifier { char driver[512], description[512]; long long version; u32 vendor, device, subsystem, revision; Guid id; u32 whql; };
struct SurfaceDesc { u32 format, type, usage, pool, size, samples, width, height; };
struct BufferDesc { u32 format, type, usage, pool, size, fvf; };
struct Locked { int pitch; unsigned char *bits; };
struct LockedBox { int row, slice; unsigned char *bits; };
struct Rect { int left, top, right, bottom; };
struct Box { u32 left, top, right, bottom, front, back; };
struct Point { int x, y; };
struct Light { u32 type; float diffuse[4], specular[4], ambient[4], position[3], direction[3], range, falloff, a0, a1, a2, theta, phi; };
struct Material { float diffuse[4], ambient[4], specular[4], emissive[4], power; };
struct Screen { float x, y, z, w; u32 colour; float u, v; };
struct Vertex { float x, y, z; u32 colour; float u, v; };
struct Solid { float x, y, z, nx, ny, nz; };
static_assert(sizeof(Present) == 52 && sizeof(Identifier) == 1072 && sizeof(Light) == 104, "as on Windows");

API void *__stdcall Direct3DCreate8(u32);
API long __stdcall ValidatePixelShader(const u32 *, const void *, int, char **);
API long __stdcall ValidateVertexShader(const u32 *, const u32 *, const void *, int, char **);
API unsigned short __stdcall RegisterClassA(const WindowClass *);
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API u32 __stdcall DefWindowProcA(HANDLE, u32, u32, u32);
API HANDLE __stdcall LoadLibraryA(const char *);
API void *__stdcall GetProcAddress(HANDLE, const char *);

enum : u32 { XRGB = 22, ARGB = 21, RGB565 = 23, DXT1 = 0x31545844, D24S8 = 75, INDEX16 = 101, VIDEO = 0, MANAGED = 1, SYSTEM = 2 };
enum : u32 { STRIP = 5, TRIANGLES = 4, FVF_SCREEN = 0x144, FVF_VERTEX = 0x142, FVF_SOLID = 0x12 };
enum : u32 { RED = 0xffff0000, GREEN = 0xff00ff00, BLUE = 0xff0000ff, WHITE = 0xffffffff, BLACK = 0xff000000, YELLOW = 0xffffff00 };

template <int Slot, class R = long, class... A> static R call(void *object, A... arguments) { return (*(R(__stdcall ***)(void *, A...))object)[Slot](object, arguments...); }
static u32 release(void *object) { return call<2, u32>(object); }

static void *d3d, *device;
static HANDLE window;

static bool near_to(u32 found, u32 wanted, int steps = 2)
{
    for (int shift = 0; shift < 24; shift += 8) {
        int apart = (int)(found >> shift & 255) - (int)(wanted >> shift & 255);
        if (apart > steps || apart < -steps) return say_number("        found  ", found), say_number("        wanted ", wanted), false;
    }
    return true;
}
// One pixel of a surface, or of the back buffer: copied to a surface in the program's memory, as for a screenshot.
static u32 pixel(int x, int y, void *of = nullptr)
{
    void *back = of, *image = nullptr;
    SurfaceDesc desc = {};
    Locked locked = {};
    if (!of) call<16>(device, 0u, 0u, &back);
    call<8>(back, &desc);
    call<27>(device, desc.width, desc.height, desc.format, &image);
    call<28>(device, back, (const Rect *)nullptr, 0u, image, (const Point *)nullptr);
    call<9>(image, &locked, (const Rect *)nullptr, 0x10u);
    u32 value = locked.bits ? *(u32 *)(locked.bits + y * locked.pitch + x * 4) : 0xdead0000;
    call<10>(image);
    release(image);
    if (!of) release(back);
    return value & 0xffffff;
}
static void clear(u32 colour) { call<36>(device, 0u, (const void *)nullptr, 3u, colour, 1.0f, 0u); }
static void state(u32 which, u32 value) { call<50>(device, which, value); }
static void stage(u32 number, u32 which, u32 value) { call<63>(device, number, which, value); }
static void quad(float left, float top, float right, float bottom, u32 colour)
{
    const Screen corners[] = {{left - .5f, top - .5f, .5f, 1, colour, 0, 0}, {right - .5f, top - .5f, .5f, 1, colour, 1, 0},
                              {left - .5f, bottom - .5f, .5f, 1, colour, 0, 1}, {right - .5f, bottom - .5f, .5f, 1, colour, 1, 1}};
    call<76>(device, (u32)FVF_SCREEN);
    call<72>(device, (u32)STRIP, 2u, corners, (u32)sizeof corners[0]);
}
static const Vertex whole[] = {{-1, 1, 0, WHITE, 0, 0}, {1, 1, 0, WHITE, 1, 0}, {-1, -1, 0, WHITE, 0, 1}, {1, -1, 0, WHITE, 1, 1}};
static void draw_whole() { call<72>(device, (u32)STRIP, 2u, whole, (u32)sizeof whole[0]); }

static void begin()
{
    WindowClass kind = {0, (void *)DefWindowProcA, 0, 0, 0, 0, 0, 0, nullptr, "d3d8"};
    RegisterClassA(&kind);
    window = CreateWindowExA(0, "d3d8", "d3d8", 0x80000000u, 0, 0, 64, 64, 0, 0, 0, nullptr);
    d3d = Direct3DCreate8(220);
    say("Direct3DCreate8", d3d != nullptr);
    if (!d3d) ExitProcess(failures);
    Identifier id = {};
    Mode mode = {};
    u32 caps[53] = {};
    say("one adapter with a name", call<4, u32>(d3d) == 1 && call<5>(d3d, 0u, 2u, &id) == 0 && id.description[0] && id.whql <= 1);
    say("display modes", call<6, u32>(d3d, 0u) > 1 && call<7>(d3d, 0u, 0u, &mode) == 0 && mode.width >= 640 && mode.format == XRGB);
    say("caps", call<13>(d3d, 0u, 1u, caps) == 0 && caps[49] == 0xfffe0101 && caps[51] == 0xffff0104);
    say("formats", call<10>(d3d, 0u, 1u, (u32)XRGB, 0u, 3u, (u32)DXT1) == 0 && call<12>(d3d, 0u, 1u, (u32)XRGB, (u32)XRGB, (u32)D24S8) == 0);
    say("a monitor", call<14, HANDLE>(d3d, 0u) != nullptr);
    Present present = {64, 64, XRGB, 0, 0, 1, window, 1, 1, D24S8, 0, 0, 0};
    long result = call<15>(d3d, 0u, 1u, window, 0x40u, &present, &device);
    say("CreateDevice", result == 0 && device);
    if (!device) ExitProcess(failures);
    Creation made = {};
    void *owner = nullptr;
    say("the device knows its window", call<9>(device, &made) == 0 && made.focus == window && made.behavior & 0x40);
    say("the device knows its maker", call<6>(device, &owner) == 0 && owner == d3d);
    if (owner) release(owner);
    state(137, 0), state(22, 1), state(7, 0); // no lights, culling or depth
}

static void fixed_function()
{
    const Rect corner = {0, 0, 8, 8};
    call<34>(device);
    clear(0xff102030);
    call<36>(device, 1u, &corner, 1u, (u32)RED, 1.0f, 0u);
    say("Clear, and Clear of a part", pixel(2, 2) == 0xff0000 && pixel(40, 40) == 0x102030);
    quad(0, 0, 32, 32, GREEN);
    say("vertices on the screen", pixel(16, 16) == 0x00ff00 && pixel(33, 33) == 0x102030);

    float half[16] = {.5f, 0, 0, 0, 0, .5f, 0, 0, 0, 0, 1, 0, .5f, 0, 0, 1}, read[16] = {}, same[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    clear(BLACK);
    call<37>(device, 256u, half);
    call<38>(device, 256u, read);
    call<76>(device, (u32)FVF_VERTEX);
    draw_whole();
    say("the world transform", read[12] == .5f && pixel(48, 32) == 0xffffff && pixel(24, 32) == 0);
    call<37>(device, 256u, same);

    static const Solid facing[] = {{-1, 1, 0, 0, 0, -1}, {1, 1, 0, 0, 0, -1}, {-1, -1, 0, 0, 0, -1}, {1, -1, 0, 0, 0, -1}};
    Light light = {3, {1, .5f, 0, 1}, {}, {}, {}, {0, 0, 1}, 0, 0, 0, 0, 0, 0, 0};
    Material material = {{1, 1, 1, 1}, {}, {}, {0, 0, 1, 1}, 0};
    int on = 0;
    state(137, 1), state(139, 0);
    call<44>(device, 0u, &light), call<46>(device, 0u, 1), call<42>(device, &material);
    call<47>(device, 0u, &on);
    call<76>(device, (u32)FVF_SOLID);
    call<72>(device, (u32)STRIP, 2u, facing, (u32)sizeof facing[0]);
    say("a light on a material", on && near_to(pixel(32, 32), 0xff80ff));
    state(137, 0), call<46>(device, 0u, 0);
    call<35>(device);
}

static void *texture_of(u32 size, const u32 *colours)
{
    void *texture = nullptr;
    Locked locked = {};
    call<20>(device, size, size, 1u, 0u, (u32)ARGB, (u32)MANAGED, &texture);
    call<16>(texture, 0u, &locked, (const Rect *)nullptr, 0u);
    for (u32 y = 0; y < size && locked.bits; ++y) memcpy(locked.bits + y * locked.pitch, colours + y * size, size * 4);
    call<17>(texture, 0u);
    return texture;
}

static void textures()
{
    static const u32 four[] = {RED, GREEN, BLUE, WHITE};
    void *texture = texture_of(2, four), *set = nullptr, *base = nullptr, *surface = nullptr, *container = nullptr, *unknown = nullptr;
    Locked locked = {};
    call<61>(device, 0u, texture);
    stage(0, 16, 1); // the sampler's states are the stage's
    quad(0, 0, 64, 64, WHITE);
    say("a texture", pixel(16, 16) == 0xff0000 && pixel(48, 16) == 0x00ff00 && pixel(16, 48) == 0x0000ff && pixel(48, 48) == 0xffffff);
    const Rect last = {1, 1, 2, 2};
    call<16>(texture, 0u, &locked, &last, 0u);
    *(u32 *)locked.bits = YELLOW;
    call<17>(texture, 0u);
    quad(0, 0, 64, 64, WHITE);
    say("a lock of a part changes that part only", pixel(48, 48) == 0xffff00 && pixel(16, 48) == 0x0000ff && pixel(48, 16) == 0x00ff00);

    // Games cast what GetTexture gives to the kind they know it is.
    call<60>(device, 0u, &set);
    say("GetTexture gives the texture", set == texture && call<10, u32>(set) == 3 && call<16>(set, 0u, &locked, (const Rect *)nullptr, 0x10u) == 0 && *(u32 *)locked.bits == RED);
    call<17>(set, 0u);
    release(set);
    say("it is one object by every name", call<0>(texture, &IID_BaseTexture, &base) == 0 && base == texture && call<0>(texture, &IID_Texture, &unknown) == 0 && unknown == texture);
    release(base), release(unknown);
    call<15>(texture, 0u, &surface);
    say("a level knows its texture", call<7>(surface, &IID_BaseTexture, &container) == 0 && container == texture);
    release(container);
    container = nullptr;
    say("and by the general name", call<7>(surface, &IID_Unknown, &container) == 0 && container == texture);
    release(container), release(surface);
    u32 value = 77, size = 4, out = 0;
    say("private data", call<4>(texture, &MINE, &value, 4u, 0u) == 0 && call<5>(texture, &MINE, &out, &size) == 0 && out == 77 && size == 4);
    call<61>(device, 0u, (void *)nullptr);
    say("the texture goes", release(texture) == 0);

    // Red blocks, then the lower right one green.
    void *blocks = nullptr;
    const Rect lower = {4, 4, 8, 8};
    call<20>(device, 8u, 8u, 1u, 0u, (u32)DXT1, (u32)MANAGED, &blocks);
    call<16>(blocks, 0u, &locked, (const Rect *)nullptr, 0u);
    for (int y = 0; y < 2; ++y) for (int x = 0; x < 2; ++x) ((u32 *)(locked.bits + y * locked.pitch))[x * 2] = 0xf800f800, ((u32 *)(locked.bits + y * locked.pitch))[x * 2 + 1] = 0;
    call<17>(blocks, 0u);
    call<16>(blocks, 0u, &locked, &lower, 0u);
    *(u32 *)locked.bits = 0x07e007e0;
    call<17>(blocks, 0u);
    call<61>(device, 0u, blocks);
    quad(0, 0, 64, 64, WHITE);
    say("compressed blocks", pixel(16, 48) == 0xff0000 && pixel(48, 16) == 0xff0000 && pixel(48, 48) == 0x00ff00);
    call<61>(device, 0u, (void *)nullptr);
    release(blocks);
}

static void other_textures()
{
    struct Deep { float x, y, z, w, u, v, r; };
    const Deep down[] = {{-.5f, -.5f, 0, 1, 0, -1, 0}, {63.5f, -.5f, 0, 1, 0, -1, 0}, {-.5f, 63.5f, 0, 1, 0, -1, 0}, {63.5f, 63.5f, 0, 1, 0, -1, 0}};
    Deep second[4];
    void *cube = nullptr, *volume = nullptr;
    stage(0, 1, 2); // the texture's colour alone
    call<22>(device, 4u, 1u, 0u, (u32)XRGB, (u32)MANAGED, &cube);
    for (u32 face = 0; face < 6; ++face) {
        Locked locked = {};
        call<16>(cube, face, 0u, &locked, (const Rect *)nullptr, 0u);
        for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x) ((u32 *)(locked.bits + y * locked.pitch))[x] = face == 3 ? GREEN : RED;
        call<17>(cube, face, 0u);
    }
    call<61>(device, 0u, cube);
    call<76>(device, 0x10104u);
    call<72>(device, (u32)STRIP, 2u, down, (u32)sizeof down[0]);
    say("a cube's face", pixel(32, 32) == 0x00ff00);
    call<61>(device, 0u, (void *)nullptr);
    release(cube);

    LockedBox box = {};
    const Box one = {1, 1, 3, 3, 1, 2};
    call<21>(device, 4u, 4u, 2u, 1u, 0u, (u32)XRGB, (u32)MANAGED, &volume);
    call<16>(volume, 0u, &box, (const Box *)nullptr, 0u);
    for (int z = 0; z < 2; ++z) for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x) ((u32 *)(box.bits + z * box.slice + y * box.row))[x] = z ? BLUE : RED;
    call<17>(volume, 0u);
    call<16>(volume, 0u, &box, &one, 0u);
    for (int y = 0; y < 2; ++y) for (int x = 0; x < 2; ++x) ((u32 *)(box.bits + y * box.row))[x] = YELLOW;
    call<17>(volume, 0u);
    for (int i = 0; i < 4; ++i) second[i] = down[i], second[i].u = (float)(i & 1), second[i].v = (float)(i >> 1), second[i].r = .75f;
    call<61>(device, 0u, volume);
    call<72>(device, (u32)STRIP, 2u, second, (u32)sizeof second[0]);
    say("a volume's second slice, and a box of it", pixel(32, 32) == 0xffff00 && pixel(4, 4) == 0x0000ff && pixel(60, 32) == 0x0000ff);
    call<61>(device, 0u, (void *)nullptr);
    release(volume);
    stage(0, 1, 4);
}

static void buffers()
{
    static const struct { float x, y, z; u32 colour; } corners[] = {{0, 0, 0, RED}, {-1, 1, 0, GREEN}, {1, 1, 0, GREEN}, {-1, -1, 0, GREEN}, {1, -1, 0, GREEN}};
    static const unsigned short order[] = {0, 1, 2, 2, 1, 3};
    void *vertices = nullptr, *indices = nullptr, *found = nullptr;
    unsigned char *memory = nullptr, *inner = nullptr;
    u32 stride = 0, base = 0;
    BufferDesc desc = {};
    call<23>(device, (u32)sizeof corners, 0x208u, 0x42u, (u32)VIDEO, &vertices);
    call<24>(device, (u32)sizeof order, 8u, (u32)INDEX16, (u32)MANAGED, &indices);
    say("a buffer describes itself", call<13>(vertices, &desc) == 0 && desc.size == sizeof corners && desc.fvf == 0x42);
    call<11>(vertices, 0u, 0u, &memory, 0x2000u);
    memcpy(memory, corners, sizeof corners);
    call<11>(vertices, 16u, 16u, &inner, 0x1000u);
    say("a lock within a lock is the same memory", inner == memory + 16);
    call<12>(vertices), call<12>(vertices);
    call<11>(indices, 0u, 0u, &memory, 0u);
    memcpy(memory, order, sizeof order);
    call<12>(indices);
    call<83>(device, 0u, vertices, 16u);
    call<85>(device, indices, 1u);
    say("GetStreamSource and GetIndices", call<84>(device, 0u, &found, &stride) == 0 && found == vertices && stride == 16 && release(found) && call<86>(device, &found, &base) == 0 &&
                                              found == indices && base == 1 && release(found));
    clear(BLACK);
    call<76>(device, 0x42u);
    call<71>(device, (u32)TRIANGLES, 0u, 4u, 0u, 2u);
    say("DrawIndexedPrimitive", pixel(2, 2) == 0x00ff00 && pixel(61, 61) == 0x00ff00);
    clear(BLACK);
    call<70>(device, (u32)STRIP, 1u, 2u);
    say("DrawPrimitive", pixel(32, 32) == 0x00ff00);
    clear(BLACK);
    call<73>(device, (u32)TRIANGLES, 0u, 5u, 2u, order, (u32)INDEX16, &corners[1], 16u);
    say("DrawIndexedPrimitiveUP", pixel(2, 2) == 0x00ff00 && pixel(61, 61) == 0x00ff00);
    call<83>(device, 0u, (void *)nullptr, 0u), call<85>(device, (void *)nullptr, 0u);
    release(vertices), release(indices);
}

// Tokens: a parameter has its top bit set, its kind in bits 28 to 30, and the components it writes or reads.
enum : u32 { TEMP = 0x80000000, INPUT = 0x90000000, CONSTANT = 0xa0000000, TEXTURE = 0xb0000000, POSITION = 0xc0000000, COLOUR = 0xd0000000, COORDINATES = 0xe0000000,
             ALL = 0x000f0000, AS_IS = 0x00e40000, ONE_MINUS = 0x06000000 };
static void shaders()
{
    static const u32 layout[] = {0x20000000, 0x40020000, 0x40040005, 0x40010007, 0xffffffff}; // stream 0: v0 float3, v5 colour, v7 float2
    static const u32 vertex_code[] = {0xfffe0101, 20, POSITION | ALL, INPUT | AS_IS, CONSTANT | AS_IS, 1, COLOUR | ALL, INPUT | AS_IS | 5, 1, COORDINATES | ALL, INPUT | AS_IS | 7, 0xffff};
    static const u32 pixel_code[] = {0xffff0101, 66, TEXTURE | ALL, 5, TEMP | ALL, TEXTURE | AS_IS, CONSTANT | AS_IS, 0xffff};                        // tex t0; mul r0, t0, c0
    static const u32 newer_code[] = {0xffff0104, 66, TEMP | ALL, TEXTURE | AS_IS, 5, TEMP | ALL, TEMP | AS_IS | ONE_MINUS, CONSTANT | AS_IS, 0xffff}; // texld r0, t0; mul r0, 1 - r0, c0
    static const float rows[] = {.5f, 0, 0, -.5f, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}, tint[] = {1, .5f, 1, 1};
    static const u32 texel[] = {0xff80ff40};
    void *texture = texture_of(1, texel);
    u32 vertex = 0, pixel_1_1 = 0, pixel_1_4 = 0, now = 0, size = 0, read[16] = {};
    float back[4] = {};
    say("CreateVertexShader", call<75>(device, layout, vertex_code, &vertex, 0u) == 0 && vertex & 1);
    say("CreatePixelShader", call<87>(device, pixel_code, &pixel_1_1) == 0 && pixel_1_1 && call<87>(device, newer_code, &pixel_1_4) == 0 && pixel_1_4 != pixel_1_1);
    say("shader constants", call<79>(device, 0u, rows, 4u) == 0 && call<91>(device, 0u, tint, 1u) == 0 && call<80>(device, 0u, back, 1u) == 0 && back[0] == .5f && back[3] == -.5f);
    call<76>(device, vertex), call<88>(device, pixel_1_1), call<61>(device, 0u, texture);
    clear(BLACK);
    draw_whole();
    say("vs_1_1 and ps_1_1", near_to(pixel(16, 32), 0x808040) && pixel(48, 32) == 0);
    call<88>(device, pixel_1_4);
    clear(BLACK);
    draw_whole();
    say("vs_1_1 and ps_1_4", near_to(pixel(16, 32), 0x7f00bf) && pixel(48, 32) == 0);
    say("GetVertexShader and GetPixelShader", call<77>(device, &now) == 0 && now == vertex && call<89>(device, &now) == 0 && now == pixel_1_4);
    bool same = call<82>(device, vertex, (void *)nullptr, &size) == 0 && size == sizeof vertex_code && call<82>(device, vertex, read, &size) == 0;
    for (u32 i = 0; i < sizeof vertex_code / 4; ++i) same &= read[i] == vertex_code[i];
    say("GetVertexShaderFunction", same);
    call<88>(device, 0u), call<76>(device, (u32)FVF_VERTEX), call<61>(device, 0u, (void *)nullptr);
    say("DeleteVertexShader and DeletePixelShader", call<78>(device, vertex) == 0 && call<90>(device, pixel_1_1) == 0 && call<90>(device, pixel_1_4) == 0);
    release(texture);

    static const u32 too_new[] = {0xffff0200, 0xffff};
    char *message = nullptr;
    say("ValidateVertexShader", ValidateVertexShader(vertex_code, layout, nullptr, 1, &message) == 0 && message && !*message);
    message = nullptr;
    say("ValidatePixelShader", ValidatePixelShader(too_new, nullptr, 1, &message) < 0 && message && *message);
}

static void states()
{
    u32 block = 0, value = 0;
    state(60, RED);
    call<52>(device), state(60, GREEN);
    say("a state block", call<53>(device, &block) == 0 && call<51>(device, 60u, &value) == 0 && value == RED && call<54>(device, block) == 0 &&
                             call<51>(device, 60u, &value) == 0 && value == GREEN && call<56>(device, block) == 0);
}

static void targets()
{
    void *texture = nullptr, *surface = nullptr, *back = nullptr, *depth = nullptr, *chain = nullptr, *image = nullptr;
    Locked locked = {};
    call<20>(device, 16u, 16u, 1u, 1u, (u32)XRGB, (u32)VIDEO, &texture);
    call<15>(texture, 0u, &surface);
    call<32>(device, &back), call<33>(device, &depth);
    say("SetRenderTarget", back && depth && call<31>(device, surface, (void *)nullptr) == 0);
    clear(BLUE);
    call<36>(device, 0u, (const void *)nullptr, 1u, (u32)BLUE, 1.0f, 0u);
    quad(0, 0, 8, 16, YELLOW);
    say("drawing on a texture", pixel(4, 8, surface) == 0xffff00 && pixel(12, 8, surface) == 0x0000ff);
    call<31>(device, back, depth);
    release(surface), release(texture);

    // Many games draw their 2D parts like this.
    const Rect parts[] = {{0, 0, 4, 4}, {4, 4, 8, 8}};
    const Point places[] = {{10, 10}, {40, 40}};
    call<27>(device, 8u, 8u, (u32)XRGB, &image);
    call<9>(image, &locked, (const Rect *)nullptr, 0u);
    for (int y = 0; y < 8; ++y) for (int x = 0; x < 8; ++x) ((u32 *)(locked.bits + y * locked.pitch))[x] = y < 4 ? RED : GREEN;
    call<10>(image);
    clear(BLACK);
    say("CopyRects", call<28>(device, image, parts, 2u, back, places) == 0 && pixel(11, 11) == 0xff0000 && pixel(41, 41) == 0x00ff00 && pixel(20, 20) == 0);
    release(image), release(depth), release(back);

    Present second = {24, 24, XRGB, 1, 0, 1, window, 1, 0, 0, 0, 0, 0};
    say("a second swap chain", call<13>(device, &second, &chain) == 0 && call<4>(chain, 0u, 0u, &back) == 0 && call<3>(chain, (const Rect *)nullptr, (const Rect *)nullptr, (HANDLE)0, (void *)nullptr) == 0);
    release(back), release(chain);
}

static void kept_objects()
{
    void *buffer = nullptr, *got = nullptr;
    OwnObject own = {own_table, 1, 0};
    u32 size = 4;
    call<23>(device, 64u, 0u, 0u, (u32)MANAGED, &buffer);
    say("a buffer keeps the program's own object", call<4, u32>(buffer, &MINE, &own, 4u, 1u) == 0 && own.count == 2);
    say("the size of an object is 4", call<4, u32>(buffer, &MINE, &own, 8u, 1u) == 0x8876086cu && own.count == 2);
    say("the same object comes back", call<5, u32>(buffer, &MINE, &got, &size) == 0 && got == &own && size == 4 && own.count == 3);
    size = 1;
    say("too little room for it", call<5, u32>(buffer, &MINE, &got, &size) == 0x88760867u && size == 4 && own.count == 3);
    say("forgotten", call<6, u32>(buffer, &MINE) == 0 && own.count == 2 && release(buffer) == 0);
}

static void finish_up()
{
    Present smaller = {32, 16, XRGB, 1, 0, 1, window, 1, 0, 0, 0, 0, 0};
    void *surface = nullptr;
    SurfaceDesc desc = {};
    say("Present", call<15>(device, (const Rect *)nullptr, (const Rect *)nullptr, (HANDLE)0, (void *)nullptr) == 0);
    say("Reset", call<3>(device) == 0 && call<14>(device, &smaller) == 0 && call<16>(device, 0u, 0u, &surface) == 0 && call<8>(surface, &desc) == 0 && desc.width == 32 && desc.height == 16);
    release(surface);
    say("the device goes", release(device) == 0);
    say("Direct3D goes", release(d3d) == 0);
    HANDLE library = LoadLibraryA("d3d8.dll");
    auto *create = library ? (void *(__stdcall *)(u32))GetProcAddress(library, "Direct3DCreate8") : nullptr;
    void *again = create ? create(120) : nullptr; // what a program made with DirectX 8.0 asks for
    say("Direct3DCreate8 found while running", again != nullptr);
    if (again) release(again);
}

extern "C" void __stdcall start()
{
    begin();
    fixed_function();
    textures();
    other_textures();
    buffers();
    shaders();
    states();
    targets();
    kept_objects();
    finish_up();
    ExitProcess(failures);
}
