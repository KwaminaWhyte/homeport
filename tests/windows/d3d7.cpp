// A 32-bit Windows program that uses Direct3D 7 in the ways games do, and reads back what was drawn.
#include "d3d7.h"
#include "between_pictures.h"

static void drawing()
{
    const Rect corner = {0, 0, 8, 8};
    say("BeginScene", call<5>(device) == 0);
    clear(0xff102030);
    call<10>(device, 1u, &corner, 1u, (u32)RED, 1.0f, 0u);
    say("Clear, and Clear of a part", pixel(2, 2) == 0xff0000 && pixel(40, 40) == 0x102030);
    const Screen triangle[] = {{0, 0, .5f, 1, GREEN, 0, 0, 0}, {60, 0, .5f, 1, GREEN, 0, 0, 0}, {0, 60, .5f, 1, GREEN, 0, 0, 0}};
    say("a triangle", call<25>(device, (u32)TRIANGLES, (u32)FVF_TLVERTEX, triangle, 3u, 0u) == 0 && pixel(10, 10) == 0xff00 && pixel(50, 50) == 0x102030);

    Lit lit[4] = {{-1, 1, 0, 0, WHITE, 0, 0, 0}, {1, 1, 0, 0, WHITE, 0, 1, 0}, {-1, -1, 0, 0, WHITE, 0, 0, 1}, {1, -1, 0, 0, WHITE, 0, 1, 1}};
    Matrix half = {{.5f, 0, 0, 0, 0, .5f, 0, 0, 0, 0, 1, 0, .5f, 0, 0, 1}}, read = {};
    clear(BLACK);
    call<11>(device, 1u, &half), call<12>(device, 1u, &read);
    call<25>(device, (u32)STRIP, (u32)FVF_LVERTEX, lit, 4u, 0u);
    say("the world transform", read.m[12] == .5f && pixel(48, 32) == 0xffffff && pixel(24, 32) == 0);
    call<11>(device, 1u, &SAME);

    const u16 order[] = {0, 1, 2, 2, 1, 3};
    clear(BLACK);
    say("indices", call<26>(device, (u32)TRIANGLES, (u32)FVF_LVERTEX, lit, 4u, order, 6u, 0u) == 0 && pixel(5, 5) == 0xffffff && pixel(60, 60) == 0xffffff);

    Viewport left = {0, 0, 32, 64, 0, 1}, all = {0, 0, 64, 64, 0, 1};
    clear(BLACK);
    call<13>(device, &left);
    call<25>(device, (u32)STRIP, (u32)FVF_LVERTEX, lit, 4u, 0u);
    say("a smaller viewport", pixel(16, 32) == 0xffffff && pixel(48, 32) == 0);
    call<13>(device, &all);

    clear(BLACK);
    state(Z_ENABLE, 1), state(Z_FUNCTION, 4);
    quad(0, 0, 64, 64, RED, .3f), quad(0, 0, 32, 64, GREEN, .6f), quad(32, 0, 64, 64, BLUE, .1f);
    say("depth", pixel(16, 32) == 0xff0000 && pixel(48, 32) == 0xff);
    state(Z_ENABLE, 0);

    clear(0xff0000ff);
    state(BLEND, 1), state(SOURCE_BLEND, 5), state(DEST_BLEND, 6);
    quad(0, 0, 64, 64, 0x80ff0000);
    say("blending", near_to(pixel(32, 32), 0x80007f));
    state(BLEND, 0);
    clear(BLACK);
    state(ALPHA_TEST, 1), state(ALPHA_REF, 0x80), state(ALPHA_FUNCTION, 7);
    quad(0, 0, 32, 64, 0x40ffffff), quad(32, 0, 64, 64, 0xc0ffffff);
    say("the alpha test", pixel(16, 32) == 0 && pixel(48, 32) == 0xffffff);
    state(ALPHA_TEST, 0);
    u32 value = 0;
    say("GetRenderState", call<21>(device, (u32)ALPHA_REF, &value) == 0 && value == 0x80);
}

static void lighting()
{
    Light light = {3, {1, .5f, 0, 1}, {}, {}, {}, {0, 0, 1}, 1000, 0, 1, 0, 0, 0, 0}, read = {};
    Material material = {{1, 1, 1, 1}, {0, 1, 0, 1}, {}, {0, 0, 1, 1}, 0}, same = {};
    int on = 0;
    clear(BLACK);
    state(LIGHTING, 1), state(AMBIENT, 0);
    say("lights", call<18>(device, 0u, &light) == 0 && call<44>(device, 0u, 1) == 0 && call<45>(device, 0u, &on) == 0 && on && call<19>(device, 0u, &read) == 0
        && read.diffuse[1] == .5f && read.direction[2] == 1);
    say("materials", call<16>(device, &material) == 0 && call<17>(device, &same) == 0 && same.emissive[2] == 1);
    call<25>(device, (u32)STRIP, (u32)FVF_VERTEX, WHOLE, 4u, 0u);
    say("a lit square", near_to(pixel(32, 32), 0xff80ff));
    state(AMBIENT, 0xff004000);
    call<44>(device, 0u, 0);
    call<25>(device, (u32)STRIP, (u32)FVF_VERTEX, WHOLE, 4u, 0u);
    say("ambient light alone", near_to(pixel(32, 32), 0x0040ff));
    state(LIGHTING, 0), state(AMBIENT, 0);
}

static void textured(const char *name, const Format &format, const void *four, u32 row, u32 wanted_first, u32 wanted_last)
{
    void *texture = make_surface(draw, 2, 2, TEXTURE | VIDEO_MEMORY, &format);
    bool ready = texture && fill_pixels(texture, four, row, 2) && call<35>(device, 0u, texture) == 0;
    clear(BLACK);
    quad(0, 0, 64, 64, WHITE);
    say(name, ready && near_to(pixel(16, 16), wanted_first, 8) && near_to(pixel(48, 48), wanted_last, 8));
    call<35>(device, 0u, (void *)nullptr);
    release(texture);
}
static void textures()
{
    static const u16 five_six[] = {0xf800, 0x7e0, 0x1f, 0xffe0}, five[] = {0x7c00, 0x3e0, 0x1f, 0x7fe0}, one_five[] = {0xfc00, 0x83e0, 0x801f, 0x7fff}, four[] = {0xff00, 0xf0f0, 0xf00f, 0x8fff};
    static const u32 eight[] = {RED, GREEN, BLUE, 0x80ffffff};
    stage(0, 16, 1), stage(0, 17, 1); // the nearest texel
    textured("a 565 texture", RGB565, five_six, 4, 0xff0000, 0xffff00);
    textured("a 555 texture", RGB555, five, 4, 0xff0000, 0xffff00);
    state(BLEND, 1), state(SOURCE_BLEND, 5), state(DEST_BLEND, 6);
    textured("a 1555 texture", ARGB1555, one_five, 4, 0xff0000, 0);
    textured("a 4444 texture", ARGB4444, four, 4, 0xff0000, 0x888888);
    textured("an 8888 texture", ARGB8888, eight, 8, 0xff0000, 0x808080);
    state(BLEND, 0);

    u32 colours[256] = {}; // red is first in a palette
    colours[1] = 0x0000ff, colours[2] = 0x00ff00;
    static const u8 numbers[] = {1, 1, 1, 2};
    void *palette = nullptr, *paletted = make_surface(draw, 2, 2, TEXTURE | VIDEO_MEMORY, &PALETTE8);
    bool ready = paletted && call<5>(draw, 0x44u, colours, &palette, (void *)nullptr) == 0 && call<31>(paletted, palette) == 0 && fill_pixels(paletted, numbers, 2, 2);
    clear(BLACK);
    call<35>(device, 0u, paletted);
    quad(0, 0, 64, 64, WHITE);
    say("a texture with a palette", ready && pixel(16, 16) == 0xff0000 && pixel(48, 48) == 0xff00);
    colours[1] = 0xff0000;
    if (palette) call<6>(palette, 0u, 1u, 1u, colours + 1);
    quad(0, 0, 64, 64, WHITE);
    say("its palette changes", pixel(16, 16) == 0xff);
    call<35>(device, 0u, (void *)nullptr);
    release(paletted), release(palette);

    void *keyed = make_surface(draw, 2, 2, TEXTURE | VIDEO_MEMORY, &RGB565);
    const u32 key[2] = {0x7e0, 0x7e0};
    ready = keyed && fill_pixels(keyed, five_six, 4, 2) && call<29>(keyed, 8u, key) == 0;
    clear(0xff102030);
    call<35>(device, 0u, keyed), state(COLOR_KEY, 1);
    quad(0, 0, 64, 64, WHITE);
    say("a colour key", ready && pixel(16, 16) == 0xff0000 && pixel(48, 16) == 0x102030);
    state(COLOR_KEY, 0), call<35>(device, 0u, (void *)nullptr);
    release(keyed);

    void *levels = make_surface(draw, 4, 4, TEXTURE | VIDEO_MEMORY, &XRGB8888, 3), *level = nullptr, *last = nullptr;
    static const u32 reds[] = {RED, RED, RED, RED, RED, RED, RED, RED, RED, RED, RED, RED, RED, RED, RED, RED}, greens[] = {GREEN, GREEN, GREEN, GREEN};
    const u32 below[4] = {TEXTURE | MIPMAP};
    ready = levels && call<12>(levels, below, &level) == 0 && call<12>(level, below, &last) == 0 && fill_pixels(levels, reds, 16, 4) && fill_pixels(level, greens, 8, 2) && fill_pixels(last, &eight[2], 4, 1);
    Desc desc = {};
    desc.size = sizeof desc;
    say("mipmaps are attached", ready && call<22>(last, &desc) == 0 && desc.width == 1 && desc.height == 1);
    call<35>(device, 0u, levels), stage(0, 18, 2);
    clear(BLACK);
    quad(0, 0, 4, 4, WHITE), quad(8, 0, 10, 2, WHITE), quad(16, 0, 17, 1, WHITE);
    say("each has its size", pixel(1, 1) == 0xff0000 && pixel(8, 0) == 0xff00 && pixel(16, 0) == 0xff);
    void *its = nullptr;
    say("GetTexture", call<34>(device, 0u, &its) == 0 && its == levels);
    release(its), release(last), release(level);
    call<35>(device, 0u, (void *)nullptr), stage(0, 18, 1);
    release(levels);
    u32 passes = 0;
    say("ValidateDevice", call<38>(device, &passes) == 0 && passes == 1);
}

static void buffers()
{
    void *source = nullptr, *moved = nullptr;
    BufferDesc desc = {16, 0, FVF_LVERTEX, 4}, screen = {16, 0, FVF_TLVERTEX, 4}, read = {16};
    const Lit lit[4] = {{-1, 1, 0, 0, YELLOW, 0, 0, 0}, {1, 1, 0, 0, YELLOW, 0, 1, 0}, {-1, -1, 0, 0, YELLOW, 0, 0, 1}, {1, -1, 0, 0, YELLOW, 0, 1, 1}};
    say("CreateVertexBuffer", call<5>(d3d, &desc, &source, 0u) == 0 && call<5>(d3d, &screen, &moved, 0u) == 0 && source && moved);
    if (!source || !moved) return;
    say("GetVertexBufferDesc", call<6>(source, &read) == 0 && read.fvf == FVF_LVERTEX && read.count == 4);
    void *memory = nullptr;
    u32 size = 0;
    say("its memory", call<3>(source, 1u, &memory, &size) == 0 && memory && size >= sizeof lit);
    if (memory) memcpy(memory, lit, sizeof lit);
    call<4>(source);
    clear(BLACK);
    say("DrawPrimitiveVB", call<31>(device, (u32)STRIP, source, 0u, 4u, 0u) == 0 && pixel(32, 32) == 0xffff00);
    const u16 order[] = {0, 1, 2, 2, 1, 3};
    clear(BLACK);
    say("DrawIndexedPrimitiveVB", call<32>(device, (u32)TRIANGLES, source, 0u, 4u, order, 6u, 0u) == 0 && pixel(32, 32) == 0xffff00);
    say("ProcessVertices", call<5>(moved, 1u, 0u, 4u, source, 0u, device, 0u) == 0);
    memory = nullptr;
    say("what it made", call<3>(moved, 0x11u, &memory, (u32 *)nullptr) == 0 && memory && ((Screen *)memory)[3].x == 64 && ((Screen *)memory)[3].y == 64 && ((Screen *)memory)[0].colour == YELLOW);
    call<4>(moved);
    clear(BLACK);
    say("it can be drawn", call<31>(device, (u32)STRIP, moved, 0u, 4u, 0u) == 0 && pixel(32, 32) == 0xffff00);
    release(source), release(moved);

    static const float places[] = {-1, 1, 0, 1, 1, 0, -1, -1, 0, 1, -1, 0};
    static const u32 colours[] = {BLUE, 0, BLUE, 0, BLUE, 0, BLUE, 0};
    Strided strided = {};
    strided.position = {places, 12}, strided.diffuse = {colours, 8};
    clear(BLACK);
    say("strided vertices", call<29>(device, (u32)STRIP, 0x42u, &strided, 4u, 0u) == 0 && pixel(32, 32) == 0xff);
    clear(BLACK);
    say("with indices", call<30>(device, (u32)TRIANGLES, 0x42u, &strided, 4u, order, 6u, 0u) == 0 && pixel(32, 32) == 0xff);
    const float centers[] = {0, 0, .5f, 9, 0, .5f}, radii[] = {.1f, .1f};
    u32 seen[2] = {9, 0};
    say("ComputeSphereVisibility", call<33>(device, centers, radii, 2u, 0u, seen) == 0 && !seen[0] && seen[1]);
}

static void state_blocks()
{
    u32 block = 0, all = 0, value = 0;
    say("BeginStateBlock", call<22>(device) == 0);
    state(ALPHA_REF, 7);
    say("EndStateBlock", call<23>(device, &block) == 0 && block);
    state(ALPHA_REF, 9);
    say("CreateStateBlock", call<42>(device, 1u, &all) == 0 && all && all != block);
    call<39>(device, block), call<21>(device, (u32)ALPHA_REF, &value);
    say("ApplyStateBlock", value == 7);
    call<39>(device, all), call<21>(device, (u32)ALPHA_REF, &value);
    say("the whole state", value == 9);
    state(ALPHA_REF, 11), call<40>(device, block), state(ALPHA_REF, 0), call<39>(device, block), call<21>(device, (u32)ALPHA_REF, &value);
    say("CaptureStateBlock", value == 11);
    say("DeleteStateBlock", call<41>(device, block) == 0 && call<41>(device, all) == 0);
}

static void both_kinds()
{
    // 2D on the same target, between two 3D parts of a frame, and a window's part of the screen.
    Effects fill = {100};
    fill.color = 0xff00ff;
    const Rect part = {8, 8, 24, 24};
    clear(BLACK);
    quad(0, 0, 64, 64, GREEN);
    say("a 2D fill over 3D", call<5>(target, &part, (void *)nullptr, (const Rect *)nullptr, 0x1000400u, &fill) == 0 && pixel(16, 16) == 0xff00ff && pixel(40, 40) == 0xff00);
    quad(16, 16, 48, 48, BLUE);
    say("3D over 2D", pixel(20, 20) == 0xff && pixel(10, 10) == 0xff00ff);
    HANDLE dc = nullptr;
    say("GetDC", call<17>(target, &dc) == 0 && dc && call<26>(target, dc) == 0);
    say("EndScene", call<6>(device) == 0);

    Desc desc = {};
    desc.size = sizeof desc, desc.flags = HAS_CAPS, desc.caps = PRIMARY;
    void *screen = nullptr, *clipper = nullptr;
    say("the screen and a clipper", call<6>(draw, &desc, &screen, (void *)nullptr) == 0 && call<4>(draw, 0u, &clipper, (void *)nullptr) == 0 && call<8>(clipper, 0u, window) == 0
        && call<28>(screen, clipper) == 0);
    const Rect at = {0, 0, 64, 64};
    say("the picture is shown in the window", screen && call<5>(screen, &at, target, (const Rect *)nullptr, 0x1000000u, (const void *)nullptr) == 0);
    release(clipper), release(screen);
}

static void full_screen()
{
    release(device), device = nullptr;
    release(depth), depth = nullptr;
    release(target), target = nullptr;
    say("full screen", call<20>(draw, window, 0x11u) == 0 && call<21>(draw, 640u, 480u, 32u, 0u, 0u) == 0);
    Desc desc = {};
    desc.size = sizeof desc, desc.flags = HAS_CAPS | HAS_BACK_BUFFERS, desc.caps = PRIMARY | FLIP | COMPLEX | TARGET, desc.back_buffers = 1;
    void *screen = nullptr;
    const u32 back[4] = {BACK_BUFFER};
    say("a screen with a back buffer", call<6>(draw, &desc, &screen, (void *)nullptr) == 0 && call<12>(screen, back, &target) == 0 && target);
    if (!target) return;
    depth = make_surface(draw, 640, 480, Z_BUFFER | VIDEO_MEMORY, &DEPTH16);
    say("a device for it", call<3>(target, depth) == 0 && call<4>(d3d, &TNL, target, &device) == 0 && device);
    if (!device) return;
    Viewport all = {0, 0, 640, 480, 0, 1};
    call<13>(device, &all), state(LIGHTING, 0), state(CULL, 1), state(Z_ENABLE, 0);
    bool right = true;
    for (u32 frame = 0; frame < 6; ++frame) {
        u32 colour = frame & 1 ? RED : GREEN;
        call<5>(device);
        clear(BLACK);
        quad(100, 100, 300, 300, colour);
        call<6>(device);
        right = right && pixel(200, 200) == (colour & 0xffffff) && call<11>(screen, (void *)nullptr, 1u) == 0;
    }
    say("frames are drawn and shown", right);
    say("the last one is on the screen", pixel_of(screen, 200, 200) == 0xff0000 && pixel_of(screen, 400, 400) == 0);
    static void *flipped;
    flipped = screen;
    time_is_for_others("another thread has the time between pictures", [] {
        call<5>(device), clear(BLACK), call<6>(device);
        return call<11>(flipped, (void *)nullptr, 1u) == 0;
    });
    release(device), device = nullptr;
    release(target), release(depth), release(screen);
    call<19>(draw);
}

extern "C" void __stdcall start()
{
    begin();
    drawing();
    lighting();
    textures();
    buffers();
    state_blocks();
    both_kinds();
    full_screen();
    release(d3d);
    say("the last reference", release(draw) == 0);
    ExitProcess(failures);
}
