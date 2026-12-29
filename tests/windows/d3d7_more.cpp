// A 32-bit Windows program that uses the rest of Direct3D 7: cube maps, compressed textures, clip planes, and vertices from separate
// lists that the library moves and lights.
#include "d3d7.h"
#include "old_pictures.h"
#include "optimized.h"

static bool attach(void *surface, u32 width, u32 height)
{
    if (call<4>(d3d, &HAL, surface, &device) || !device) return false;
    Viewport all = {0, 0, width, height, 0, 1};
    call<13>(device, &all), state(LIGHTING, 0), state(CULL, 1), state(Z_ENABLE, 0);
    return true;
}
static void detach() { release(device), device = nullptr; }
static void start_scene() { call<5>(device); }
static void stop_scene() { call<6>(device); }
static void wipe(u32, u32) { clear(BLACK); }
static void square(float left, float top, float right, float bottom, u32 colour) { quad(left, top, right, bottom, colour); }
static void texture_of(void *surface) { call<35>(device, 0u, surface), stage(0, 16, 1), stage(0, 17, 1), stage(0, 18, surface ? 2 : 1); }
static const Ways WAYS = {attach, detach, wipe, start_scene, stop_scene, square, texture_of};
static void blending(bool on) { state(BLEND, on), state(SOURCE_BLEND, 5), state(DEST_BLEND, 6); }
static bool load(void *to, void *from) { return careful<43>(device, to, nullptr, from, nullptr, 0u) == 0; }

static void clip_planes()
{
    enum : u32 { PLANES = 152 };
    Fenced<Fields<4>> plane, read;
    plane.value = {1, 0, 0, 0}, read.value = {9, 9, 9, 9};
    say("SetClipPlane", careful<46>(device, 1u, &plane.value) == 0 && plane.kept());
    say("GetClipPlane", careful<47>(device, 1u, &read.value) == 0 && read.kept() && same_bytes(&plane.value, &read.value, 16));
    start_scene(), clear(BLACK);
    state(PLANES, 2);
    call<25>(device, (u32)STRIP, (u32)FVF_LVERTEX, WHITE_WHOLE, 4u, 0u);
    state(PLANES, 0);
    stop_scene();
    say("only one side of it is drawn", pixel(48, 32) == 0xffffff && pixel(16, 32) == 0);
}

static void info()
{
    for (u32 id = 1; id <= 3; ++id) { // texture manager, D3D texture manager, texturing
        Fenced<Fields<16>> about;
        memset(&about.value, 0x55, sizeof about.value);
        const Fields<16> before = about.value;
        u32 answer = careful<48>(device, id, &about.value, (u32)sizeof about.value);
        say_number("        GetInfo answers ", answer);
        say("GetInfo keeps to its room", about.kept() && (answer == 0 || same_bytes(&before, &about.value, sizeof before)) && (int)answer >= 0);
    }
}

static void strided()
{
    static const float places[] = {-1, 1, .5f, 1, 1, .5f, -1, -1, .5f, 1, -1, .5f}, normals[] = {0, 0, -1};
    static const u32 colours[] = {YELLOW, 0, YELLOW, 0, YELLOW, 0, YELLOW, 0};
    void *made = nullptr, *memory = nullptr;
    VertexBufferDesc desc = {16, 0, FVF_TLVERTEX, 6};
    say("a buffer for vertices on the screen", call<5>(d3d, &desc, &made, 0u) == 0 && made && call<3>(made, 1u, &memory, (u32 *)nullptr) == 0 && memory);
    if (!memory) return;
    memset(memory, 0x55, 6 * 32), call<4>(made);
    Fenced<Strided> parts;
    parts.value = {};
    parts.value.position = {places, 12}, parts.value.diffuse = {colours, 8};
    const Strided before = parts.value;
    say("ProcessVerticesStrided", careful<8>(made, 1u, 1u, 4u, &parts.value, 0x42u, device, 0u) == 0 && parts.kept() && same_bytes(&before, &parts.value, sizeof before));
    memory = nullptr;
    call<3>(made, 0x11u, &memory, (u32 *)nullptr);
    const Screen *moved = (const Screen *)memory;
    say("where they went", moved && moved[1].x == 0 && moved[1].y == 0 && moved[1].z == .5f && moved[4].x == 64 && moved[4].y == 64 && moved[4].colour == YELLOW);
    say("and only they", moved && word_of(moved[0].x) == 0x55555555 && word_of(moved[0].v) == 0x55555555 && word_of(moved[5].x) == 0x55555555);
    call<4>(made);
    start_scene(), clear(BLACK);
    say("they can be drawn", call<31>(device, (u32)STRIP, made, 1u, 4u, 0u) == 0 && pixel(32, 32) == 0xffff00);

    Light light = {3, {1, .5f, 0, 1}, {}, {}, {}, {0, 0, 1}, 1000, 0, 1, 0, 0, 0, 0};
    Material material = {{1, 1, 1, 1}, {}, {}, {0, 0, 1, 1}, 0};
    call<18>(device, 0u, &light), call<44>(device, 0u, 1), call<16>(device, &material), state(LIGHTING, 1);
    parts.value = {};
    parts.value.position = {places, 12}, parts.value.normal = {normals, 0}; // the same one for all
    say("with light", careful<8>(made, 0x401u, 0u, 4u, &parts.value, 0x12u, device, 0u) == 0);
    state(LIGHTING, 0), call<44>(device, 0u, 0);
    clear(BLACK);
    call<31>(device, (u32)STRIP, made, 0u, 4u, 0u);
    say("the light is in the vertices", near_to(pixel(32, 32), 0xff80ff));
    stop_scene();
    release(made);
}

static void optimize()
{
    void *made = nullptr;
    VertexBufferDesc desc = {16, 0, FVF_LVERTEX, 4};
    call<5>(d3d, &desc, &made, 0u);
    if (!optimized(made, device)) return;
    start_scene(), clear(BLACK);
    say("it still draws", call<31>(device, (u32)STRIP, made, 0u, 4u, 0u) == 0 && pixel(32, 32) == 0xffffff);
    stop_scene();
    release(made);
}

static void cube_map()
{
    enum : u32 { CUBE = 0x200, FIRST_FACE = 0x400, ALL_FACES = 0xfc00, FVF_CUBE = 0x10104 };
    static const u32 colours[] = {RED, GREEN, BLUE, WHITE, YELLOW, 0xff00ffff};
    static const float ways[][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    Desc desc = {};
    desc.size = sizeof desc, desc.flags = HAS_CAPS | HAS_HEIGHT | HAS_WIDTH | HAS_FORMAT, desc.height = desc.width = 8, desc.format = XRGB8888;
    desc.caps = TEXTURE | COMPLEX | VIDEO_MEMORY, desc.caps2 = CUBE | ALL_FACES;
    void *cube = nullptr;
    say("a cube map", call<6>(draw, &desc, &cube, (void *)nullptr) == 0 && cube);
    if (!cube) return;
    bool found = true;
    for (u32 i = 0; i < 6; ++i) {
        u32 pixels[64];
        for (u32 &one : pixels) one = colours[i];
        const u32 caps[4] = {TEXTURE, CUBE | FIRST_FACE << i};
        void *face = i ? nullptr : cube;
        found = (!i || call<12>(cube, caps, &face) == 0) && face && fill_pixels(face, pixels, 32, 8) && found;
        if (i) release(face);
    }
    say("its six faces", found);
    say("SetTexture", call<35>(device, 0u, cube) == 0);
    stage(0, 16, 1), stage(0, 17, 1);
    start_scene(), clear(BLACK);
    bool right = true;
    for (u32 i = 0; i < 6; ++i) {
        const float *way = ways[i], left = (float)i * 10, across = left + 10;
        const struct { float x, y, z, w, u, v, r; } four[] = {{left, 0, 0, 1, way[0], way[1], way[2]}, {across, 0, 0, 1, way[0], way[1], way[2]}, {left, 10, 0, 1, way[0], way[1], way[2]}, {across, 10, 0, 1, way[0], way[1], way[2]}};
        right = call<25>(device, (u32)STRIP, (u32)FVF_CUBE, four, 4u, 0u) == 0 && right;
    }
    for (u32 i = 0; i < 6; ++i) right = near_to(pixel((int)i * 10 + 5, 5), colours[i] & 0xffffff) && right;
    say("each way shows its face", right);
    call<35>(device, 0u, (void *)nullptr), stop_scene();
    say("the cube is let go", release(cube) == 0);
}

extern "C" void __stdcall start()
{
    begin();
    clip_planes();
    info();
    strided();
    optimize();
    cube_map();
    compressed<Desc>(WAYS, draw, target, blending, load);
    mipmaps<Desc>(WAYS, draw, target);
    in_a_window<Desc>(WAYS, draw, target);
    detach();
    release(depth), release(target);
    full_screen<Desc>(WAYS, draw, 16);
    full_screen<Desc>(WAYS, draw, 32);
    int left = 0;
    const u32 one_too_many[] = {word_of(d3d), 0};
    call_and_measure((*(void ***)d3d)[1], one_too_many, 2, &left), release(d3d); // AddRef takes one
    say("the stack is as it was after each call", stack_kept && left == 4);
    release(d3d);
    say("the last reference", release(draw) == 0);
    ExitProcess(failures);
}
