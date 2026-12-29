// A 32-bit Windows program that uses the rest of Direct3D 5: handles that change places, mipmaps, a window and a full screen.
enum { SIX = 0 };
#include "d3d5_and_6_more.h"

static void its_texture(void *texture)
{
    u32 handle = 0;
    if (texture) call<3>(texture, device, &handle);
    state(1, handle), state(17, 1), state(18, 1);
}
static void nearest_level(bool on) { state(18, on ? 3 : 1); }

static void handles()
{
    static const u32 reds[] = {RED, RED, RED, RED}, greens[] = {GREEN, GREEN, GREEN, GREEN};
    void *one = make_surface<Desc1>(draw, 2, 2, TEXTURE | VIDEO_MEMORY, &XRGB8888), *other = make_surface<Desc1>(draw, 2, 2, TEXTURE | VIDEO_MEMORY, &XRGB8888), *first = nullptr, *second = nullptr;
    u32 its = 0, others = 0, now = 0;
    say("two textures", one && other && fill_pixels<Desc1>(one, reds, 8, 2) && fill_pixels<Desc1>(other, greens, 8, 2) && query(one, TEXTURE2, &first) && query(other, TEXTURE2, &second)
        && call<3>(first, device, &its) == 0 && call<3>(second, device, &others) == 0 && its && others && its != others);
    start_scene(), wipe(64, 64);
    state(1, its), quad(0, 0, 64, 64, WHITE);
    bool before = pixel(32, 32) == 0xff0000;
    say("SwapTextureHandles", careful<4>(device, first, second) == 0 && call<3>(first, device, &now) == 0 && now == others);
    state(1, 0), state(1, its), quad(0, 0, 64, 64, WHITE);
    say("the same handle shows the other texture", before && pixel(32, 32) == 0xff00);
    state(1, others), quad(0, 0, 64, 64, WHITE);
    say("and the other way round", pixel(32, 32) == 0xff0000);
    state(1, 0), stop_scene();
    release(first), release(second), release(one), release(other);
}

extern "C" void __stdcall start()
{
    begin("d3d5");
    handles();
    in_every_version();
    finish_full_screen();
}
