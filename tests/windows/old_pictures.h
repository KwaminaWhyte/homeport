// Tests that every version of Direct3D 3 to 7 has to pass, each with its own way to draw: mipmaps, compressed textures, a part of
// the screen in a window, and a full screen that flips. D is the description that the version's surfaces take.
#pragma once
#include "careful.h"
#include "old_direct3d.h"

struct Ways {
    bool (*attach)(void *target, u32 width, u32 height); // makes a device for it, ready to draw
    void (*detach)();
    void (*clear)(u32 width, u32 height); // to black, with BeginScene and EndScene in the two below
    void (*start)();
    void (*stop)();
    void (*square)(float left, float top, float right, float bottom, u32 colour);
    void (*texture)(void *surface); // the nearest texel of the nearest level, or none
};

static u32 widened(u32 value, const Format &format)
{
    if (format.bits != 16) return value & 0xffffff;
    return format.green == 0x7e0 ? (value & 0xf800) << 8 | (value & 0x7e0) << 5 | (value & 0x1f) << 3 : (value & 0x7c00) << 9 | (value & 0x3e0) << 6 | (value & 0x1f) << 3;
}
template <class D> static u32 any_pixel(void *surface, int x, int y) // of 16 or 32 bits
{
    D locked = {};
    locked.size = sizeof locked;
    if (call<25>(surface, (const Rect *)nullptr, &locked, 1u, (HANDLE)nullptr) || !locked.pixels) return 0xdead0000;
    const u8 *at = locked.pixels + y * locked.pitch + x * (int)locked.format.bits / 8;
    u32 value = widened(locked.format.bits == 16 ? *(const u16 *)at : *(const u32 *)at, locked.format);
    call<32>(surface, (void *)nullptr);
    return value;
}

template <class D> static void mipmaps(const Ways &ways, void *draw, void *target)
{
    static const u32 reds[] = {RED, RED, RED, RED, RED, RED, RED, RED, RED, RED, RED, RED, RED, RED, RED, RED}, greens[] = {GREEN, GREEN, GREEN, GREEN}, blue = BLUE;
    void *levels = make_surface<D>(draw, 4, 4, TEXTURE | VIDEO_MEMORY, &XRGB8888, 3), *level = nullptr, *last = nullptr, *none = nullptr;
    const u32 below[4] = {TEXTURE | MIPMAP};
    bool ready = levels && call<12>(levels, below, &level) == 0 && call<12>(level, below, &last) == 0 && fill_pixels<D>(levels, reds, 16, 4) && fill_pixels<D>(level, greens, 8, 2) && fill_pixels<D>(last, &blue, 4, 1);
    D desc = {};
    desc.size = sizeof desc;
    say("mipmaps are attached", ready && call<22>(last, &desc) == 0 && desc.width == 1 && desc.height == 1 && call<12>(last, below, &none) != 0 && !none);
    if (!ready) return;
    ways.clear(64, 64), ways.start();
    ways.texture(levels);
    ways.square(0, 0, 4, 4, WHITE), ways.square(8, 0, 10, 2, WHITE), ways.square(16, 0, 17, 1, WHITE);
    ways.stop();
    say("each has its size", near_to(any_pixel<D>(target, 1, 1), 0xff0000) && near_to(any_pixel<D>(target, 8, 0), 0xff00) && near_to(any_pixel<D>(target, 16, 0), 0xff));
    ways.start(), ways.texture(nullptr), ways.stop();
    release(last), release(level), release(levels);
}

// Four blocks of one colour each: red, green, blue and yellow. Those of DXT3 and DXT5 are half transparent in the first.
template <class D> static void compressed(const Ways &ways, void *draw, void *target, void (*blending)(bool), bool (*load)(void *to, void *from))
{
    static const u16 colours[] = {0xf800, 0x07e0, 0x001f, 0xffe0};
    static const char *const names[] = {"a DXT1 texture", "a DXT3 texture", "a DXT5 texture"}, *const loaded[] = {"copied from the program's memory", "copied, DXT3", "copied, DXT5"};
    for (u32 kind = 0; kind < 3; ++kind) {
        const u32 bytes = kind ? 16 : 8;
        const Format format = {32, 4, u32('D' | 'X' << 8 | 'T' << 16 | ("135"[kind]) << 24)};
        u8 blocks[4 * 16] = {};
        for (u32 i = 0; i < 4; ++i) {
            u8 *at = blocks + i * bytes;
            if (kind == 1) memset(at, i ? 0xff : 0x88, 8), at += 8;
            else if (kind == 2) at[0] = i ? 0xff : 0x88, at[1] = 0, at += 8; // the rest are numbers of the first alpha
            *(u16 *)at = colours[i];
            if (!kind && i == 1) *(u16 *)at = 0, *(u16 *)(at + 2) = colours[i], memset(at + 4, 0xff, 4); // the other order has a colour that is not there
        }
        for (u32 way = 0; way < 2; ++way) {
            void *texture = make_surface<D>(draw, 8, 8, TEXTURE | VIDEO_MEMORY, &format), *from = way ? make_surface<D>(draw, 8, 8, TEXTURE | SYSTEM_MEMORY, &format) : nullptr;
            void *written = way ? from : texture;
            D locked = {};
            locked.size = sizeof locked;
            bool ready = texture && written && call<25>(written, (const Rect *)nullptr, &locked, 1u, (HANDLE)nullptr) == 0 && locked.pixels && locked.flags & 0x80000 && locked.pitch == (int)(4 * bytes);
            if (ready) memcpy(locked.pixels, blocks, 4 * bytes), ready = call<32>(written, (void *)nullptr) == 0;
            if (ready && way) ready = load(texture, from);
            ways.clear(64, 64), ways.start();
            if (!kind) ways.square(0, 0, 64, 64, 0xffff00ff); // to be seen through the second block
            if (ready) ways.texture(texture), blending(true), ways.square(0, 0, 64, 64, WHITE), blending(false), ways.texture(nullptr);
            ways.stop();
            say(way ? loaded[kind] : names[kind], ready && near_to(any_pixel<D>(target, 16, 16), kind ? 0x880000 : 0xff0000, 8) && near_to(any_pixel<D>(target, 48, 16), kind ? 0xff00 : 0xff00ff, 8)
                && near_to(any_pixel<D>(target, 16, 48), 0xff, 8) && near_to(any_pixel<D>(target, 48, 48), 0xffff00, 8));
            release(from), release(texture);
        }
    }
}

// The window begins at the first pixel of the screen. The kit makes it larger than was asked, so its size is looked up.
template <class D> static void in_a_window(const Ways &ways, void *draw, void *target)
{
    D desc = {};
    desc.size = sizeof desc, desc.flags = HAS_CAPS, desc.caps = PRIMARY;
    void *screen = nullptr, *clipper = nullptr;
    say("the screen and a clipper", call<6>(draw, &desc, &screen, (void *)nullptr) == 0 && call<4>(draw, 0u, &clipper, (void *)nullptr) == 0 && call<8>(clipper, 0u, window) == 0
        && call<28>(screen, clipper) == 0);
    if (!screen) return;
    ways.clear(64, 64), ways.start(), ways.square(0, 0, 32, 64, RED), ways.square(32, 0, 64, 64, GREEN), ways.stop();
    Rect client = {};
    GetClientRect(window, &client);
    const int width = client.right, height = client.bottom;
    const Rect wide = {0, 0, 2 * width, height}, part = {32, 16, 64, 48}, right = {40, 8, 56, 24}, left = {8, 8, 24, 24};
    say("the picture fills the window", width >= 64 && height >= 64 && call<5>(screen, &client, target, (const Rect *)nullptr, 0x1000000u, (const void *)nullptr) == 0
        && near_to(any_pixel<D>(screen, width / 4, height - 4), 0xff0000, 8) && near_to(any_pixel<D>(screen, width - 4, 4), 0xff00, 8));
    say("one part of it, at another size", call<5>(screen, &part, target, &right, 0x1000000u, (const void *)nullptr) == 0
        && near_to(any_pixel<D>(screen, 33, 17), 0xff00, 8) && near_to(any_pixel<D>(screen, 62, 46), 0xff00, 8) && near_to(any_pixel<D>(screen, 48, 8), 0xff0000, 8)
        && call<5>(screen, &part, target, &left, 0x1000000u, (const void *)nullptr) == 0 && near_to(any_pixel<D>(screen, 48, 32), 0xff0000, 8));
    u32 outside = any_pixel<D>(screen, width + width / 2, height / 2);
    say("nothing goes past the window", call<5>(screen, &wide, target, (const Rect *)nullptr, 0x1000000u, (const void *)nullptr) == 0
        && near_to(any_pixel<D>(screen, width - 4, height / 2), 0xff0000, 8) && any_pixel<D>(screen, width + width / 2, height / 2) == outside && outside != 0xff00);
    call<28>(screen, (void *)nullptr);
    release(clipper), release(screen);
}

template <class D> static void full_screen(const Ways &ways, void *draw, u32 bits)
{
    say(bits == 16 ? "full screen, 16 bits" : "full screen, 32 bits", call<20>(draw, window, 0x11u) == 0
        && (sizeof(D) == 108 ? call<21>(draw, 640u, 480u, bits) : call<21>(draw, 640u, 480u, bits, 0u, 0u)) == 0);
    D desc = {};
    desc.size = sizeof desc, desc.flags = HAS_CAPS | HAS_BACK_BUFFERS, desc.caps = PRIMARY | FLIP | COMPLEX | TARGET, desc.back_buffers = 1;
    void *screen = nullptr, *back = nullptr;
    const u32 its_back[4] = {BACK_BUFFER};
    say("a screen with a back buffer", call<6>(draw, &desc, &screen, (void *)nullptr) == 0 && call<12>(screen, its_back, &back) == 0 && back);
    void *depth = make_surface<D>(draw, 640, 480, Z_BUFFER | VIDEO_MEMORY, &DEPTH16);
    bool ready = back && depth && call<3>(back, depth) == 0 && ways.attach(back, 640, 480);
    say("a device for it", ready);
    if (ready) {
        bool right = true;
        for (u32 frame = 0; frame < 6; ++frame) {
            u32 colour = frame & 1 ? RED : GREEN;
            ways.clear(640, 480), ways.start(), ways.square(100, 100, 300, 300, colour), ways.stop();
            right = right && near_to(any_pixel<D>(back, 200, 200), colour & 0xffffff, 8) && near_to(any_pixel<D>(back, 400, 400), 0) && call<11>(screen, (void *)nullptr, 1u) == 0;
        }
        say("frames are drawn and shown", right);
        say("the last one is on the screen", near_to(any_pixel<D>(screen, 200, 200), 0xff0000, 8) && near_to(any_pixel<D>(screen, 400, 400), 0));
        ways.detach();
    }
    release(depth), release(back);
    say("the screen is let go", release(screen) == 0);
    say("the old mode is back", call<19>(draw) == 0 && call<20>(draw, window, 8u) == 0);
}

// Calls that Microsoft documents as not implemented. Whatever the answer is, nothing of the program's may change.
struct Lighted { float place[3], normal[3]; };
static void light_elements(void *viewport)
{
    struct Data { u32 size; const Lighted *in; u32 in_size; Screen *out; u32 out_size; };
    Fenced<Data> data;
    Fenced<Lighted> in;
    Fenced<Screen> out;
    in.value = {{0, 0, .5f}, {0, 0, -1}}, out.value = {7, 7, 7, 7, 7, 7, 7, 7};
    data.value = {20, &in.value, 24, &out.value, 32};
    const Data before = data.value;
    const Screen untouched = out.value;
    u32 answer = careful<7>(viewport, 1u, &data.value);
    say_number("        LightElements answers ", answer);
    say("LightElements leaves the program's memory alone", data.kept() && in.kept() && out.kept() && same_bytes(&before, &data.value, sizeof before)
        && (answer == 0 || same_bytes(&untouched, &out.value, sizeof untouched)));
    say("and is not there, as documented", answer == 0x80004001);
}
