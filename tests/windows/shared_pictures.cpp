// Direct3D 11: a picture that one device draws and another reads, with and without a keyed mutex. For 32 and 64 bits.
#include "report.h"
typedef unsigned char Byte;
struct Guid { u32 a; unsigned short b, c; Byte d[8]; };
struct TextureDesc { u32 width, height, mips, array, format, samples, quality, usage, bind, cpu, misc; };
struct Mapped { Byte *data; u32 row, depth; };
template <int Slot, class R = int, class... A> static R call(void *object, A... arguments) { return (*(R(__stdcall ***)(void *, A...))object)[Slot](object, arguments...); }
static u32 release(void *object) { return object ? call<2, u32>(object) : 0; }
API int __stdcall D3D11CreateDevice(void *, u32, void *, u32, const u32 *, u32, u32, void **, u32 *, void **);

static const Guid IID_Texture2D = {0x6f15aaf2, 0xd208, 0x4e89, {0x9a, 0xb4, 0x48, 0x95, 0x35, 0xd3, 0x4f, 0x9c}};
static const Guid IID_Resource = {0x035f3ab4, 0x482e, 0x4e50, {0xb4, 0x1f, 0x8a, 0x7f, 0x8b, 0xd8, 0x96, 0x0b}};
static const Guid IID_KeyedMutex = {0x9d8e1289, 0xd7b3, 0x465f, {0x81, 0x26, 0x25, 0x0e, 0x34, 0x9a, 0xf8, 0x5d}};
enum : u32 { RGBA8 = 28, NV12 = 103, STAGING = 3, CPU_READ = 0x20000, TARGET = 0x20, SHADER = 8, SHARED = 2, KEYED = 0x100, SIDE = 256 };

typedef unsigned long long Key;
struct Side { void *device, *context, *reading; };
static Side draws, reads;
static bool open(Side &side)
{
    u32 level = 0;
    if (D3D11CreateDevice(nullptr, 1, nullptr, 0, nullptr, 0, 7, &side.device, &level, &side.context)) return false;
    const TextureDesc desc = {SIDE, SIDE, 1, 1, RGBA8, 1, 0, STAGING, 0, CPU_READ, 0};
    return call<5>(side.device, &desc, (void *)nullptr, &side.reading) == 0;
}
static void *shared_picture(u32 format, u32 misc)
{
    const TextureDesc desc = {SIDE, SIDE, 1, 1, format, 1, 0, 0, format == NV12 ? SHADER : TARGET | SHADER, 0, misc};
    void *picture = nullptr;
    return call<5>(draws.device, &desc, (void *)nullptr, &picture) ? nullptr : picture;
}
static HANDLE handle_of(void *picture)
{
    void *resource = nullptr;
    HANDLE handle = nullptr;
    if (call<0>(picture, &IID_Resource, &resource) == 0) call<8>(resource, &handle), release(resource);
    return handle;
}
static void *opened(HANDLE handle)
{
    void *picture = nullptr;
    return call<28>(reads.device, handle, &IID_Texture2D, &picture) ? nullptr : picture;
}
static void fill(void *view, u32 colour)
{
    const float parts[4] = {(float)(colour & 255) / 255, (float)(colour >> 8 & 255) / 255, (float)(colour >> 16 & 255) / 255, 1};
    call<50, void>(draws.context, view, parts);
}
// All of it is one colour: the first and the last one drawn.
static u32 colour_of(Side &side, void *picture)
{
    call<47, void>(side.context, side.reading, picture);
    Mapped m = {};
    if (call<14>(side.context, side.reading, 0u, 1u, 0u, &m)) return 0xdead;
    const u32 first = *(u32 *)m.data, last = *(u32 *)(m.data + (SIDE - 1) * m.row + 4 * (SIDE - 1));
    call<15, void>(side.context, side.reading, 0u);
    return first == last ? first : 0xbad;
}

static void without_a_mutex()
{
    void *picture = shared_picture(RGBA8, SHARED), *view = nullptr;
    say("a picture to share", picture && call<9>(draws.device, picture, (void *)nullptr, &view) == 0);
    const HANDLE handle = picture ? handle_of(picture) : nullptr;
    void *other = opened(handle);
    say("it has a handle, and the other device opens it", handle && other && other != picture);
    void *none = &none;
    say("a handle that is none is refused", (u32)call<28>(reads.device, (HANDLE)0x40000001, &IID_Texture2D, &none) == 0x80070057 && !none);
    if (!other) return;
    TextureDesc told = {};
    call<10, void>(other, &told);
    say("with the size and format it was made with", told.width == SIDE && told.format == RGBA8 && told.misc == SHARED);
    u32 wrong = 0;
    for (u32 i = 0; i < 100; ++i) {
        const u32 colour = 0xff000000 | (i * 0x010203 & 0xffffff);
        fill(view, colour ^ 0xffffff), fill(view, colour);
        call<111, void>(draws.context); // Flush
        wrong += colour_of(reads, other) != colour;
    }
    say("a hundred times it shows what was drawn last", wrong == 0);
    release(view);
    release(picture);
    say("it lives on when the one that made it has let go", colour_of(reads, other) == (0xff000000 | (99 * 0x010203 & 0xffffff)));
    release(other);
    say("and is gone with the last", !opened(handle));
}

static void *of_drawer, *of_reader, *drawn_view, *read_picture;
static u32 __stdcall draw_all(void *)
{
    u32 failed = 0;
    for (u32 i = 0; i < 50; ++i) {
        failed += call<8>(of_drawer, (Key)0, FOREVER) != 0;
        fill(drawn_view, 0xff000000 | i * 5);
        failed += call<9>(of_drawer, (Key)7) != 0;
    }
    return failed;
}
static void with_a_mutex()
{
    void *picture = shared_picture(RGBA8, KEYED);
    say("a picture with a keyed mutex", picture && call<9>(draws.device, picture, (void *)nullptr, &drawn_view) == 0 && call<0>(picture, &IID_KeyedMutex, &of_drawer) == 0);
    if (!picture || !of_drawer) return;
    read_picture = opened(handle_of(picture));
    say("the other device has the same", read_picture && call<0>(read_picture, &IID_KeyedMutex, &of_reader) == 0);
    if (!of_reader) return;
    say("with a key that nobody gave the time runs out", (u32)call<8>(of_reader, (Key)7, 20u) == TIMED_OUT);
    say("nobody lets go of what he does not have", call<9>(of_reader, (Key)7) < 0);
    HANDLE thread = CreateThread(nullptr, 0, draw_all, nullptr, 0, nullptr);
    u32 wrong = 0;
    for (u32 i = 0; i < 50; ++i) {
        wrong += call<8>(of_reader, (Key)7, FOREVER) != 0;
        wrong += colour_of(reads, read_picture) != (0xff000000 | i * 5);
        wrong += call<9>(of_reader, (Key)0) != 0;
    }
    WaitForSingleObject(thread, FOREVER);
    say("two threads take turns, and each picture arrives", wrong == 0);
    release(of_drawer), release(of_reader), release(drawn_view), release(read_picture), release(picture);
}

// What a film is decoded to: a plane of light and one of colours.
static void of_a_film()
{
    void *picture = shared_picture(NV12, SHARED);
    if (!picture) return say("a picture in NV12", false);
    static Byte light[SIDE * SIDE * 3 / 2];
    for (u32 i = 0; i < sizeof light; ++i) light[i] = i < SIDE * SIDE ? (Byte)(i / SIDE) : (Byte)(i & 1 ? 200 : 100);
    call<48, void>(draws.context, picture, 0u, (void *)nullptr, light, (u32)SIDE, (u32)sizeof light);
    call<111, void>(draws.context);
    void *other = opened(handle_of(picture)), *reading = nullptr;
    const TextureDesc desc = {SIDE, SIDE, 1, 1, NV12, 1, 0, STAGING, 0, CPU_READ, 0};
    Mapped m = {};
    bool same = other && call<5>(reads.device, &desc, (void *)nullptr, &reading) == 0;
    if (same) call<47, void>(reads.context, reading, other);
    same = same && call<14>(reads.context, reading, 0u, 1u, 0u, &m) == 0;
    for (u32 y = 0; same && y < SIDE * 3 / 2; ++y) for (u32 x = 0; x < SIDE; ++x) same &= m.data[y * m.row + x] == light[y * SIDE + x];
    say("a picture in NV12, light and colours", same);
    release(reading), release(other), release(picture);
}

extern "C" void __stdcall start()
{
    say("two devices", open(draws) && open(reads));
    if (failures) ExitProcess(failures);
    without_a_mutex();
    with_a_mutex();
    of_a_film();
    Side *const both[] = {&draws, &reads};
    for (Side *side : both) release(side->reading), release(side->context), release(side->device);
    ExitProcess(failures);
}
