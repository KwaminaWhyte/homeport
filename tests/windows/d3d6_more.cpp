// A 32-bit Windows program that uses the rest of Direct3D 6: compressed textures, Optimize, mipmaps, a window and a full screen.
enum { SIX = 1 };
#include "d3d5_and_6_more.h"
#include "optimized.h"

static void its_texture(void *texture) { call<38>(device, 0u, texture), call<40>(device, 0u, 16u, 1u), call<40>(device, 0u, 17u, 1u); }
static void nearest_level(bool on) { call<40>(device, 0u, 18u, on ? 2u : 1u); }
static void blending(bool on) { state(BLEND, on), state(SOURCE_BLEND, 5), state(DEST_BLEND, 6); }
static bool load(void *to, void *from)
{
    void *a = nullptr, *b = nullptr;
    bool done = query(to, TEXTURE2, &a) && query(from, TEXTURE2, &b) && call<5>(a, b) == 0;
    release(a), release(b);
    return done;
}

static void optimize()
{
    void *made = nullptr;
    VertexBufferDesc desc = {16, 0, FVF_LVERTEX, 4};
    call<9>(d3d, &desc, &made, 0u, (void *)nullptr);
    if (!optimized(made, device)) return;
    start_scene(), wipe(64, 64);
    say("it still draws", call<34>(device, (u32)STRIP, made, 0u, 4u, 0u) == 0 && pixel(32, 32) == 0xffffff);
    stop_scene();
    release(made);
}

extern "C" void __stdcall start()
{
    begin("d3d6");
    in_every_version();
    compressed<Desc>(WAYS, draw, target, blending, load);
    optimize();
    finish_full_screen();
}
