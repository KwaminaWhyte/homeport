// The test of Direct3D 5 and 6, whose devices have the same methods at other places: SIX says which one it is.
#pragma once
#include "old_direct3d.h"

template <bool> struct Kind { using Desc = ::Desc; };
template <> struct Kind<false> { using Desc = Desc1; };
using ItsDesc = Kind<SIX>::Desc;
enum { FROM_SWAP = SIX ? -1 : 0 }; // version 6 has no SwapTextureHandles, so the rest comes one place earlier
enum : u32 { VERTICES = SIX ? FVF_VERTEX : 1u, LIT_VERTICES = SIX ? FVF_LVERTEX : 2u, SCREEN_VERTICES = SIX ? FVF_TLVERTEX : 3u };
static void *draw, *d3d, *device, *target, *depth, *viewport, *background;

static u32 pixel(int x, int y) { return pixel_of<ItsDesc>(target, x, y); }
static void state(u32 which, u32 value) { call<23 + FROM_SWAP>(device, which, value); }
static void light_state(u32 which, u32 value) { call<25 + FROM_SWAP>(device, which, value); }
static bool clear(int width = 64, int height = 64) { const Rect all = {0, 0, width, height}; return call<12>(viewport, 1u, &all, 3u) == 0; }
static bool primitive(u32 type, u32 kind, const void *vertices, u32 count) { return call<29 + FROM_SWAP>(device, type, kind, vertices, count, 0u) == 0; }
static bool quad(float left, float top, float right, float bottom, u32 colour, float z = .5f)
{
    Screen four[4];
    corners(four, left, top, right, bottom, colour, z);
    return primitive(STRIP, SCREEN_VERTICES, four, 4);
}

static bool make_device()
{
    if (SIX) return call<8>(d3d, &HAL, target, &device, (void *)nullptr) == 0 && device;
    return call<8>(d3d, &HAL, target, &device) == 0 && device;
}
static void begin(const char *name)
{
    void *first = nullptr;
    make_window(name);
    say("DirectDrawCreate", DirectDrawCreate(nullptr, &first, nullptr) == 0 && first);
    if (SIX) say("IDirectDraw4", query(first, DRAW4, &draw)), release(first);
    else draw = first;
    call<20>(draw, window, 8u);
    say("its Direct3D", query(draw, SIX ? D3D6 : D3D5, &d3d));
    if (!d3d) ExitProcess(failures);
    Heard devices = {}, formats = {};
    say("EnumDevices", call<3>(d3d, (void *)hear_old_device, &devices) == 0 && devices.calls >= 2 && devices.names && devices.hardware && devices.whole);
    say("FindDevice", find_hardware(d3d, 7));
    target = make_surface<ItsDesc>(draw, 64, 64, OFFSCREEN | TARGET | VIDEO_MEMORY, &XRGB8888);
    depth = make_surface<ItsDesc>(draw, 64, 64, Z_BUFFER | VIDEO_MEMORY, &DEPTH16);
    say("a target and its depth", target && depth && call<3>(target, depth) == 0);
    say("CreateDevice", make_device());
    if (!device) ExitProcess(failures);
    const u32 size = SIX ? 252 : 204;
    OldDeviceDesc hardware = {size}, software = {size};
    hardware.last[0] = 77;
    say("GetCaps", call<3>(device, &hardware, &software) == 0 && hardware.size == size && hardware.max_width >= 1024 && (SIX || hardware.last[0] == 77));
    void *owner = nullptr, *its = nullptr, *current = nullptr;
    say("the device knows its maker", call<12 + FROM_SWAP>(device, &owner) == 0 && owner == d3d);
    say("and its target", call<16 + FROM_SWAP>(device, &its) == 0 && its == target);
    release(owner), release(its);
    say("a viewport", call<6>(d3d, &viewport, (void *)nullptr) == 0 && viewport && call<6 + FROM_SWAP>(device, viewport) == 0);
    OldViewport all = {44, 0, 0, 64, 64, -1, 1, 2, 2, 0, 1}, read = {44};
    say("its place", call<17>(viewport, &all) == 0 && call<16>(viewport, &read) == 0 && read.width == 64 && read.c == 2);
    say("the current one", call<13 + FROM_SWAP>(device, viewport) == 0 && call<14 + FROM_SWAP>(device, &current) == 0 && current == viewport);
    release(current);
    state(CULL, 1), state(Z_ENABLE, 0);
    for (u32 which = 1; which <= 3; ++which) call<26 + FROM_SWAP>(device, which, &SAME);
}

static void drawing()
{
    void *material = nullptr, *light = nullptr;
    OldMaterial blue = {80, {0, 0, 1, 1}};
    u32 blue_handle = 0, handle = 0;
    say("materials", call<5>(d3d, &background, (void *)nullptr) == 0 && call<3>(background, &blue) == 0 && call<5>(background, device, &blue_handle) == 0 && blue_handle);
    say("the background", call<8>(viewport, blue_handle) == 0);
    say("BeginScene", call<10 + FROM_SWAP>(device) == 0);
    say("Clear", clear() && pixel(32, 32) == 0xff);
    say("vertices on the screen", quad(0, 0, 32, 64, RED) && pixel(16, 32) == 0xff0000 && pixel(48, 32) == 0xff);

    Matrix half = {{.5f, 0, 0, 0, 0, .5f, 0, 0, 0, 0, 1, 0, .5f, 0, 0, 1}}, read = {};
    clear();
    call<26 + FROM_SWAP>(device, 1u, &half), call<27 + FROM_SWAP>(device, 1u, &read);
    say("vertices with their colour are moved", primitive(STRIP, LIT_VERTICES, WHITE_WHOLE, 4) && read.m[12] == .5f && pixel(48, 32) == 0xffffff && pixel(24, 32) == 0xff);
    Screen moved[4] = {};
    TransformData transform = {52, WHITE_WHOLE, 32, moved, 32};
    u32 outside = 9;
    say("TransformVertices", call<6>(viewport, 4u, &transform, 2u, &outside) == 0 && moved[0].x == 32 && moved[3].x == 64 && moved[3].y == 48 && !outside);
    call<26 + FROM_SWAP>(device, 1u, &SAME);

    clear();
    say("indices", call<30 + FROM_SWAP>(device, (u32)TRIANGLES, (u32)LIT_VERTICES, WHITE_WHOLE, 4u, SQUARE, 6u, 0u) == 0 && pixel(5, 5) == 0xffffff && pixel(60, 60) == 0xffffff);
    clear();
    bool right = call<17 + FROM_SWAP>(device, (u32)STRIP, (u32)LIT_VERTICES, 0u) == 0;
    for (const Lit &vertex : WHITE_WHOLE) {
        Lit again = vertex; // each has gone when the next one comes
        again.colour = GREEN;
        right = call<19 + FROM_SWAP>(device, &again) == 0 && right;
    }
    say("Begin, Vertex and End", call<21 + FROM_SWAP>(device, 0u) == 0 && right && pixel(32, 32) == 0xff00);
    clear();
    right = call<18 + FROM_SWAP>(device, (u32)TRIANGLES, (u32)LIT_VERTICES, WHITE_WHOLE, 4u, 0u) == 0;
    for (u32 index : SQUARE) right = call<20 + FROM_SWAP>(device, 0xabcd0000u | index) == 0 && right; // a WORD on the stack: the upper half is anything
    say("BeginIndexed, Index and End", call<21 + FROM_SWAP>(device, 0u) == 0 && right && pixel(5, 5) == 0xffffff && pixel(60, 60) == 0xffffff);

    OldLight sun = SUN;
    say("a material and a light", call<5>(d3d, &material, (void *)nullptr) == 0 && call<3>(material, &GREY) == 0 && call<5>(material, device, &handle) == 0 && handle
        && call<4>(d3d, &light, (void *)nullptr) == 0 && call<4>(light, &sun) == 0 && call<13>(viewport, light) == 0);
    light_state(1, handle), light_state(2, 0);
    clear();
    say("a lit square", primitive(STRIP, VERTICES, WHOLE, 4) && near_to(pixel(32, 32), 0xff80ff));
    call<14>(viewport, light), light_state(2, 0xff004000);
    say("ambient light alone", primitive(STRIP, VERTICES, WHOLE, 4) && near_to(pixel(32, 32), 0x0040ff));
    release(light), release(material);

    clear();
    state(Z_ENABLE, 1), state(Z_FUNCTION, 4);
    quad(0, 0, 64, 64, RED, .3f), quad(0, 0, 32, 64, GREEN, .6f);
    say("depth", pixel(16, 32) == 0xff0000);
    state(Z_ENABLE, 0);
    clear();
    state(BLEND, 1), state(SOURCE_BLEND, 5), state(DEST_BLEND, 6);
    quad(0, 0, 64, 64, 0x80ff0000);
    say("blending", near_to(pixel(32, 32), 0x80007f));
    state(BLEND, 0);
}

static void its_texture(void *texture); // sets it, or takes it away
static bool textured(const char *name, const Format &format, const void *four, u32 row, u32 wanted_first, u32 wanted_last, const u32 *key = nullptr)
{
    void *surface = make_surface<ItsDesc>(draw, 2, 2, TEXTURE | VIDEO_MEMORY, &format), *texture = nullptr, *palette = nullptr;
    bool ready = surface && fill_pixels<ItsDesc>(surface, four, row, 2) && query(surface, TEXTURE2, &texture);
    if (ready && format.bits == 8) {
        u32 colours[256] = {}; // red is first in a palette
        colours[1] = 0x0000ff, colours[2] = 0x00ff00;
        ready = call<5>(draw, 0x44u, colours, &palette, (void *)nullptr) == 0 && call<31>(surface, palette) == 0;
    }
    if (ready && key) ready = call<29>(surface, 8u, key) == 0;
    clear();
    if (ready) its_texture(texture), quad(0, 0, 64, 64, WHITE);
    ready = ready && near_to(pixel(16, 16), wanted_first, 8) && near_to(pixel(48, 48), wanted_last, 8);
    say(name, ready);
    its_texture(nullptr);
    release(texture), release(surface), release(palette);
    return ready;
}
static void textures()
{
    static const u16 five_six[] = {0xf800, 0x7e0, 0x1f, 0xffe0}, five[] = {0x7c00, 0x3e0, 0x1f, 0x7fe0}, one_five[] = {0xfc00, 0x83e0, 0x801f, 0x7fff}, four[] = {0xff00, 0xf0f0, 0xf00f, 0x8fff};
    static const u32 eight[] = {RED, GREEN, BLUE, 0x80ffffff}, key[2] = {0xffe0, 0xffe0};
    static const u8 numbers[] = {1, 1, 1, 2};
    textured("a 565 texture", RGB565, five_six, 4, 0xff0000, 0xffff00);
    textured("a 555 texture", RGB555, five, 4, 0xff0000, 0xffff00);
    textured("a texture with a palette", PALETTE8, numbers, 2, 0xff0000, 0x00ff00);
    state(BLEND, 1), state(SOURCE_BLEND, 5), state(DEST_BLEND, 6);
    textured("a 1555 texture", ARGB1555, one_five, 4, 0xff0000, 0xff);
    textured("a 4444 texture", ARGB4444, four, 4, 0xff0000, 0x8888ff);
    textured("an 8888 texture", ARGB8888, eight, 8, 0xff0000, 0x8080ff);
    state(BLEND, 0);
    state(COLOR_KEY, 1);
    textured("a colour key", RGB565, five_six, 4, 0xff0000, 0xff, key);
    state(COLOR_KEY, 0);
}
static void finish()
{
    Effects fill = {100};
    fill.color = 0xff00ff;
    const Rect part = {8, 8, 24, 24};
    quad(0, 0, 64, 64, GREEN);
    say("a 2D fill over 3D", call<5>(target, &part, (void *)nullptr, (const Rect *)nullptr, 0x1000400u, &fill) == 0 && pixel(16, 16) == 0xff00ff && pixel(40, 40) == 0xff00);
    quad(16, 16, 48, 48, BLUE);
    say("3D over 2D", pixel(20, 20) == 0xff && pixel(10, 10) == 0xff00ff);
    say("EndScene", call<11 + FROM_SWAP>(device) == 0);
    say("DeleteViewport", call<7 + FROM_SWAP>(device, viewport) == 0);
    release(background), release(viewport), release(device), release(depth), release(target), release(d3d);
    say("the last reference", release(draw) == 0);
    ExitProcess(failures);
}
