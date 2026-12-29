// DirectDraw, DirectInput and DirectSound: the kit's own objects.
#include "objects.h"
API int DirectDrawCreateEx(void *, void **, const Guid *, void *);
API int DirectDrawCreate(void *, void **, void *);
API int DirectDrawEnumerateA(int (*)(Guid *, char *, char *, void *), void *);
API int DirectInput8Create(HANDLE, u32, const Guid *, void **, void *);
API int DirectSoundCreate(void *, void **, void *);
static const Guid IID_DirectDraw7 = {0x15e65ec0, 0x3b9c, 0x11d2, {0xb9, 0x2f, 0x00, 0x60, 0x97, 0x97, 0xea, 0x5b}};
static const Guid IID_Input8A = {0xbf798030, 0x483a, 0x4da2, {0xaa, 0x99, 0x5d, 0x64, 0xed, 0x36, 0x97, 0x00}};
static const Guid KEYBOARD = {0x6f1d2b61, 0xd5a0, 0x11cf, {0xbf, 0xc7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
struct Format { u32 size, flags, code, bits, red, green, blue, alpha; };
struct SurfaceDesc { // DDSURFACEDESC2
    u32 size, flags, height, width; int pitch; u32 back_buffers, mips, alpha_depth, reserved; u8 *bits; u32 keys[8]; Format format; u32 caps[4], stage;
};
struct WaveFormat { u16 kind, channels; u32 rate, bytes; u16 align, bits, more; };
struct SoundDesc { u32 size, flags, bytes, reserved; WaveFormat *format; Guid algorithm; };
struct InputInstance { u32 size; Guid instance, product; u32 type; char name[260], product_name[260]; Guid driver; u16 page, usage; };
static_assert(sizeof(SurfaceDesc) == 136 && sizeof(SoundDesc) == 40, "as on 64-bit Windows");

static int displays, inputs;
static int on_display(Guid *, char *text, char *name, void *context) { return displays += text && name && context == &displays, 1; }
static int on_input(const InputInstance *found, void *context) { return inputs += found->size == sizeof *found && context == &inputs, 1; }

extern "C" void start()
{
    HANDLE window = make_window(320, 200);
    void *draw = nullptr, *front = nullptr, *back = nullptr;
    say("a callback for each display", DirectDrawEnumerateA(on_display, &displays) == 0 && displays >= 1);
    say("DirectDraw 7", DirectDrawCreateEx(nullptr, &draw, &IID_DirectDraw7, nullptr) == 0 && call<20>(draw, window, 8u) == 0);
    SurfaceDesc desc = {sizeof desc, 1};
    desc.caps[0] = 0x200;
    say("the screen", call<6>(draw, &desc, &front, (void *)nullptr) == 0);
    desc.flags = 7 | 0x1000, desc.width = 64, desc.height = 48, desc.caps[0] = 0x840;
    desc.format = {sizeof(Format), 0x40, 0, 32, 0xff0000, 0xff00, 0xff, 0};
    say("a picture in memory", call<6>(draw, &desc, &back, (void *)nullptr) == 0);
    u32 fill[32] = {128}; // DDBLTFX, whose colour is at 104
    static_assert(sizeof fill == 128, "as on 64-bit Windows");
    fill[26] = 0x123456;
    const Rect part = {8, 8, 24, 16};
    say("Blt fills a part", call<5>(back, (Rect *)nullptr, (void *)nullptr, (Rect *)nullptr, 0x1000400u, fill) == 0 && (fill[26] = 0xff8000, call<5>(back, &part, (void *)nullptr, (Rect *)nullptr, 0x1000400u, fill) == 0));
    SurfaceDesc seen = {sizeof seen};
    say("Lock gives the memory", call<25>(back, (Rect *)nullptr, &seen, 1u, (HANDLE) nullptr) == 0 && seen.bits && seen.width == 64 && seen.pitch >= 256);
    if (seen.bits) {
        auto at = [&](int x, int y) { return *(u32 *)(seen.bits + y * seen.pitch + 4 * x) & 0xffffff; };
        say("with what was drawn", at(0, 0) == 0x123456 && at(8, 8) == 0xff8000 && at(23, 15) == 0xff8000 && at(24, 16) == 0x123456);
        call<32>(back, (Rect *)nullptr);
    }
    HANDLE dc = nullptr;
    say("a device context for it", call<17>(back, &dc) == 0 && dc && call<26>(back, dc) == 0);
    void *same = nullptr;
    say("it knows its DirectDraw", call<36>(back, &same) == 0 && same && release(same));
    release(back), release(front), release(draw);

    void *input = nullptr, *keys = nullptr;
    say("DirectInput", DirectInput8Create(GetModuleHandleA(nullptr), 0x800, &IID_Input8A, &input, nullptr) == 0);
    say("a callback for each device", call<4>(input, 0u, on_input, &inputs, 1u) == 0 && inputs >= 2);
    say("the keyboard", call<3>(input, &KEYBOARD, &keys, (void *)nullptr) == 0 && call<13>(keys, window, 6u) == 0);
    release(keys), release(input);

    void *sound = nullptr, *buffer = nullptr;
    WaveFormat format = {1, 1, 22050, 44100, 2, 16, 0};
    SoundDesc about = {sizeof about, 0x80 | 0x8000, 4096, 0, &format, {}};
    say("DirectSound", DirectSoundCreate(nullptr, &sound, nullptr) == 0 && call<6>(sound, window, 2u) == 0 && call<3>(sound, &about, &buffer, (void *)nullptr) == 0);
    void *a = nullptr, *b = nullptr;
    u32 a_size = 0, b_size = 0;
    say("two parts of a buffer, eight arguments", call<11>(buffer, 4000u, 200u, &a, &a_size, &b, &b_size, 0u) == 0 && a_size == 96 && b_size == 104 && (u8 *)a - (u8 *)b == 4000 &&
        call<19>(buffer, a, a_size, b, b_size) == 0);
    int volume = 0;
    say("its volume", call<15>(buffer, -600) == 0 && call<6>(buffer, &volume) == 0 && volume == -600);
    release(buffer), release(sound);
    ExitProcess(failures);
}
