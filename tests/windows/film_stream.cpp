// A 32-bit Windows program that plays a film through DirectShow's multimedia streaming, one picture after another on a surface of its own.
// The film is red for 0.4 seconds, then blue, with a tone, and has a name that does not tell its kind. Its exit code is the number of failures.
#include "report.h"

typedef unsigned short u16;
typedef unsigned char u8;
struct Guid { u32 a; u16 b, c; u8 d[8]; };
struct Rect { int left, top, right, bottom; };
struct WindowClass { u32 style; void *procedure; int extra, more; HANDLE program, icon, cursor, brush; const char *menu, *name; };
struct PixelFormat { u32 size, flags, code, bits, red, green, blue, alpha; };
struct Desc { u32 size, flags, height, width; int pitch; u32 back_buffers, refresh, alpha_bits, reserved; u8 *pixels; u32 keys[8]; PixelFormat format; u32 caps; };
static_assert(sizeof(Desc) == 108, "as on Windows");
API u16 __stdcall RegisterClassA(const WindowClass *);
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API long __stdcall DefWindowProcA(HANDLE, u32, u32, long);
API long __stdcall DirectDrawCreate(const void *, void **, void *);
API long __stdcall CoInitialize(void *);
API long __stdcall CoCreateInstance(const Guid *, void *, u32, const Guid *, void **);

#define STREAM(a, b, c) {a, b, 0x11d0, {0x8f, 0xde, 0x00, 0xc0, 0x4f, 0xd9, 0x18, c}}
static const Guid CLASS = {0x49c47ce5, 0x9ba4, 0x11d0, {0x82, 0x12, 0x00, 0xc0, 0x4f, 0xc3, 0x2c, 0x45}};
static const Guid MULTI = STREAM(0xbebe595c, 0x9a6f, 0x9d), DRAWN = STREAM(0xf4104fce, 0x9a70, 0x9d);
static const Guid PICTURES = {0xa35ff56a, 0x9fda, 0x11d0, {0x8f, 0xdf, 0x00, 0xc0, 0x4f, 0xd9, 0x18, 0x9d}}, SOUND = {0xa35ff56b, 0x9fda, 0x11d0, {0x8f, 0xdf, 0x00, 0xc0, 0x4f, 0xd9, 0x18, 0x9d}};

template <class... A> static long call(void *object, int slot, A... a) { return (*(long(__stdcall ***)(void *, A...))object)[slot](object, a...); }
static u16 middle(void *surface)
{
    Desc desc = {sizeof desc};
    if (call(surface, 25, nullptr, &desc, 1, nullptr)) return 0;
    u16 pixel = ((const u16 *)(desc.pixels + desc.pitch * (int)(desc.height / 2)))[desc.width / 2];
    call(surface, 32, nullptr);
    return pixel;
}
static bool red(u16 p) { return p >> 11 > 24 && (p >> 5 & 63) < 16 && (p & 31) < 8; }
static bool blue(u16 p) { return p >> 11 < 8 && (p >> 5 & 63) < 16 && (p & 31) > 24; }

extern "C" void __stdcall start()
{
    WindowClass kind = {0, (void *)DefWindowProcA, 0, 0, nullptr, nullptr, nullptr, nullptr, nullptr, "stream"};
    RegisterClassA(&kind);
    HANDLE window = CreateWindowExA(0, "stream", "stream", 0x90000000u, 0, 0, 200, 150, nullptr, nullptr, nullptr, nullptr);
    void *ddraw = nullptr, *surface = nullptr, *multi = nullptr, *stream = nullptr, *drawn = nullptr, *sample = nullptr;
    long long time = -1, duration = 0, from = 0, to = 0;
    CoInitialize(nullptr);
    say("DirectDraw", DirectDrawCreate(nullptr, &ddraw, nullptr) == 0 && call(ddraw, 20, window, 8) == 0);
    say("the class", CoCreateInstance(&CLASS, nullptr, 1, &MULTI, &multi) == 0 && multi);
    if (!ddraw || !multi) ExitProcess(++failures);
    say("no run without a file", call(multi, 7, 1) == (long)0x80040407);
    say("set up", call(multi, 12, 0, 0, nullptr) == 0 && call(multi, 15, ddraw, &PICTURES, 0, nullptr) == 0 && call(multi, 15, nullptr, &SOUND, 1, nullptr) == 0);
    say("a file that is not there", call(multi, 16, L"none.dat", 0) < 0);
    say("the film", call(multi, 16, L".\\film.dat", 0) == 0);
    say("its pictures", call(multi, 4, &PICTURES, &stream) == 0 && stream && call(stream, 0, &DRAWN, &drawn) == 0 && drawn);
    if (!drawn) ExitProcess(++failures);
    Desc desc = {sizeof desc};
    say("their size", call(drawn, 9, &desc, nullptr, nullptr, nullptr) == 0 && desc.width && desc.height && desc.format.bits == 32);
    desc.flags = 0x1007, desc.caps = 0x840, desc.format = {sizeof desc.format, 0x40, 0, 16, 0xf800, 0x7e0, 0x1f, 0};
    say("a surface", call(ddraw, 6, &desc, &surface, nullptr) == 0 && surface);
    Rect whole = {0, 0, (int)desc.width, (int)desc.height}, outside = {0, 0, (int)desc.width + 1, 1};
    say("a place outside it", call(drawn, 13, surface, &outside, 0, &sample) < 0 && !sample);
    say("a sample", call(drawn, 13, surface, &whole, 0, &sample) == 0 && sample);
    if (!sample) ExitProcess(++failures);
    say("no picture before it runs", call(sample, 6, 0, nullptr, nullptr, 0) == (long)0x8004040a);
    u32 began = GetTickCount(), pictures = 0, reds = 0, blues = 0;
    bool in_time = true;
    say("run", call(multi, 7, 1) == 0 && call(multi, 9, &duration) == 0 && duration > 5000000);
    long result = 0;
    while (pictures < 1000 && (result = call(sample, 6, 0, nullptr, nullptr, 0)) == 0) {
        u16 pixel = middle(surface);
        ++pictures, reds += red(pixel), blues += blue(pixel);
        call(multi, 8, &time), call(sample, 4, &from, &to, nullptr);
        if (from > time || to <= from) in_time = false;
    }
    u32 took = GetTickCount() - began, length = (u32)duration / 10000;
    say("the end is told", result == 0x00040003);
    say("red, then blue", reds > 3 && blues > 3 && reds + blues + 2 >= pictures);
    long long each = 0;
    say("no picture before its time", in_time && call(drawn, 14, &each) == 0 && each > 0);
    say("the last one is not early", took + 50 > (pictures - 1) * ((u32)each / 10000));
    say_number("pictures ", pictures), say_number("took ", took), say_number("length ", length), say_number("each ", (u32)each / 10000);
    Sleep(50);
    long long later = 0;
    say("the time goes on after it", call(multi, 8, &later) == 0 && later > time);
    say("back to the start", call(multi, 7, 0) == 0 && call(multi, 10, 0, 0) == 0 && call(multi, 7, 1) == 0 && call(sample, 6, 0, nullptr, nullptr, 0) == 0 && red(middle(surface)));
    say("one that is not waited for", call(sample, 6, 1, nullptr, nullptr, 0) == 0x00040001 && call(sample, 7, 2, FOREVER) == 0);
    call(multi, 7, 0);
    call(sample, 2), call(surface, 2), call(drawn, 2), call(stream, 2);
    say("all is let go", call(multi, 2) == 0);
    ExitProcess(failures);
}
