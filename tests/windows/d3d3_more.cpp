// A 32-bit Windows program that uses the rest of Direct3D 3: handles that change places, mipmaps, a window and a full screen.
#include "d3d3.h"
#include "old_pictures.h"

static u32 texture_now;
static void *texture_object;

static bool attach(void *surface, u32 width, u32 height)
{
    if (!query(surface, HAL, &device)) return false;
    OldViewport all = {44, 0, 0, width, height, width / 2.0f, height / 2.0f, 1, 1, 0, 1};
    BufferDesc desc = {20, 1, 0, 1024, nullptr};
    return call<7>(d3d, &viewport, (void *)nullptr) == 0 && call<9>(device, viewport) == 0 && call<5>(viewport, &all) == 0 && call<6>(device, &desc, &buffer, (void *)nullptr) == 0;
}
static void detach()
{
    release(buffer), call<10>(device, viewport), release(viewport), release(device);
    buffer = viewport = device = nullptr;
}
static void start_scene() { call<19>(device); }
static void stop_scene() { call<20>(device); }
static void wipe(u32 width, u32 height) { clear((int)width, (int)height); }
static void square(float left, float top, float right, float bottom, u32 colour)
{
    Screen four[4];
    corners(four, left, top, right, bottom, colour);
    run(four, COPIED, {Extra{RENDER_STATE, CULL, 1}, Extra{RENDER_STATE, Z_ENABLE, 0}, Extra{RENDER_STATE, 1, texture_now}, Extra{RENDER_STATE, 17, 1}, Extra{RENDER_STATE, 18, 3}});
}
static void its_texture(void *surface)
{
    release(texture_object), texture_object = nullptr, texture_now = 0;
    if (surface && query(surface, TEXTURE1, &texture_object)) call<4>(texture_object, device, &texture_now);
}
static const Ways WAYS = {attach, detach, wipe, start_scene, stop_scene, square, its_texture};

static void handles()
{
    static const u32 reds[] = {RED, RED, RED, RED}, greens[] = {GREEN, GREEN, GREEN, GREEN};
    void *one = make_surface<Desc1>(draw, 2, 2, TEXTURE | VIDEO_MEMORY, &XRGB8888), *other = make_surface<Desc1>(draw, 2, 2, TEXTURE | VIDEO_MEMORY, &XRGB8888), *first = nullptr, *second = nullptr;
    u32 its = 0, others = 0, now = 0;
    say("two textures", one && other && fill_pixels<Desc1>(one, reds, 8, 2) && fill_pixels<Desc1>(other, greens, 8, 2) && query(one, TEXTURE1, &first) && query(other, TEXTURE1, &second)
        && call<4>(first, device, &its) == 0 && call<4>(second, device, &others) == 0 && its && others && its != others);
    start_scene(), wipe(64, 64);
    texture_now = its, square(0, 0, 64, 64, WHITE);
    bool before = pixel(32, 32) == 0xff0000;
    say("SwapTextureHandles", careful<5>(device, first, second) == 0 && call<4>(first, device, &now) == 0 && now == others);
    square(0, 0, 64, 64, WHITE);
    say("the same handle shows the other texture", before && pixel(32, 32) == 0xff00);
    texture_now = others, square(0, 0, 64, 64, WHITE);
    say("and the other way round", pixel(32, 32) == 0xff0000);
    texture_now = 0, square(0, 0, 1, 1, WHITE), stop_scene();
    release(first), release(second), release(one), release(other);
}

static int offsets_heard;
static long __stdcall hear_offset(void *, u32) { return ++offsets_heard, 0; }
static void execute_buffers()
{
    Fenced<u32> offset;
    offset.value = 0x55;
    u32 answer = careful<8>(buffer, &offset.value, (void *)hear_offset, (void *)nullptr, 0u);
    say_number("        Validate answers ", answer);
    say("Validate is not there, as documented", answer == 0x80004001 && offset.kept() && offset.value == 0x55 && !offsets_heard);
    answer = careful<9>(buffer, 0u);
    say_number("        Optimize answers ", answer);
    say("nor is Optimize", answer == 0x80004001);
    start_scene(), wipe(64, 64), square(0, 0, 64, 64, YELLOW), stop_scene();
    say("the buffer still draws", pixel(32, 32) == 0xffff00);
}

extern "C" void __stdcall start()
{
    begin();
    light_elements(viewport);
    execute_buffers();
    handles();
    mipmaps<Desc1>(WAYS, draw, target);
    in_a_window<Desc1>(WAYS, draw, target);
    detach();
    release(depth), release(target);
    full_screen<Desc1>(WAYS, draw, 16);
    full_screen<Desc1>(WAYS, draw, 32);
    say("the stack is as it was after each call", stack_kept);
    release(d3d);
    say("the last reference", release(draw) == 0);
    ExitProcess(failures);
}
