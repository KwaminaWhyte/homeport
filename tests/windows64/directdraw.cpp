// DirectDraw, DirectInput and DirectSound: the kit's own objects.
#include "objects.h"
API int DirectDrawCreateEx(void *, void **, const Guid *, void *);
API int DirectDrawCreate(void *, void **, void *);
API int DirectDrawEnumerateA(int (*)(Guid *, char *, char *, void *), void *);
API int DirectInput8Create(HANDLE, u32, const Guid *, void **, void *);
API int DirectSoundCreate(void *, void **, void *);
// These libraries give the rest by number alone.
API int DirectSoundCreate8(void *, void **, void *);
API int DirectSoundCaptureCreate(void *, void **, void *);
API int DirectSoundCaptureCreate8(void *, void **, void *);
API u32 XInputGetState(u32, void *);
API u32 XInputSetState(u32, void *);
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

// The same with 16-bit letters, as SDL and others ask for it.
API int CoInitializeEx(void *, u32);
API int CoCreateInstance(const Guid *, void *, u32, const Guid *, void **);
API HANDLE CreateEventA(void *, int, int, const char *);
API u32 WaitForSingleObject(HANDLE, u32);
struct WideInstance { u32 size; Guid instance, product; u32 type; wchar_t name[260], product_name[260]; Guid driver; u16 page, usage; };
struct WideObject { u32 size; Guid type; u32 offset, id, flags; wchar_t name[260]; u32 rest[6]; };
static_assert(sizeof(WideInstance) == 1100 && sizeof(WideObject) == 576, "as on 64-bit Windows");
static int wide_inputs, wide_objects;
static int on_wide_input(const WideInstance *found, void *context) { return wide_inputs += found->size == sizeof *found && found->name[0] && found->name[1] && context == &wide_inputs, 1; }
static int on_wide_object(const WideObject *found, void *context) { return wide_objects += found->size == sizeof *found && context == &wide_objects, 1; }
// An effect in a file: here the addresses are longer than in the file.
struct Effect { u32 size, flags, duration, sample, gain, trigger, repeat, axes; u32 *axis; int *direction; void *envelope; u32 own_size; void *own; u32 delay; };
struct FileEffect { u32 size; Guid guid; Effect *effect; char name[260]; };
static_assert(sizeof(Effect) == 80 && sizeof(FileEffect) == 296, "as on 64-bit Windows");
static int from_file(const FileEffect *found, void *context)
{
    const Effect *e = found->effect;
    *(bool *)context = found->size == sizeof *found && found->name[0] == 'P' && e->size == sizeof *e && e->duration == 70000 && e->axis[0] == 4 && e->direction[0] == -3 && *(int *)e->own == 1234 && !e->envelope;
    return 1;
}
static void wide_input(HANDLE window)
{
    static const Guid INPUT8 = {0x25e609e4, 0xb259, 0x11cf, {0xbf, 0xc7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}}, UNKNOWN = {0, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
    static const Guid INPUT8W = {0xbf798031, 0x483a, 0x4da2, {0xaa, 0x99, 0x5d, 0x64, 0xed, 0x36, 0x97, 0x00}};
    static WideInstance about = {sizeof about}, small = {40};
    void *input = nullptr, *same = nullptr, *keys = nullptr, *direct = nullptr;
    CoInitializeEx(nullptr, 2);
    say("DirectInput for 16-bit letters", CoCreateInstance(&INPUT8, nullptr, 1, &INPUT8W, &input) == 0 && input);
    if (!input) return;
    say("it starts", call<7>(input, GetModuleHandleA(nullptr), 0x800u) == 0);
    say("it is one object", call<0>(input, &UNKNOWN, &same) == 0 && same == input && release(same) == 1);
    say("each device has a wide name", call<4>(input, 0u, on_wide_input, &wide_inputs, 1u) == 0 && wide_inputs >= 2);
    say("the keyboard again", call<3>(input, &KEYBOARD, &keys, (void *)nullptr) == 0 && keys && call<13>(keys, window, 6u) == 0);
    say("what it is", call<15>(keys, &about) == 0 && about.size == sizeof about && about.name[0] && (about.type & 0xff) == 0x13 && call<15>(keys, &small) == (int)0x80070057);
    say("its keys", call<4>(keys, on_wide_object, &wide_objects, 0u) == 0 && wide_objects > 80);
    static const Guid CONSTANT = {0x13541c20, 0x8e33, 0x11d0, {0x9a, 0xd0, 0x00, 0xa0, 0xc9, 0xa0, 0x6e, 0x35}};
    u32 axis = 4;
    int direction = -3, push = 1234;
    Effect effect = {sizeof effect, 0x12, 70000, 0, 5000, 0xffffffffu, 0, 1, &axis, &direction, nullptr, 4, &push, 0};
    FileEffect file = {sizeof file, CONSTANT, &effect, "Push"};
    bool good = false;
    say("an effect goes to a file", call<28>(keys, L"push64.ffe", 1u, &file, 0u) == 0);
    say("and comes back", call<27>(keys, L"push64.ffe", from_file, &good, 0u) == 0 && good);
    say("both go", release(keys) == 0 && release(input) == 0);
    say("the other way to make it", DirectInput8Create(GetModuleHandleA(nullptr), 0x800, &INPUT8W, &direct, nullptr) == 0 && direct && call<5>(direct, &KEYBOARD) == 0 && release(direct) == 0);
}
static void sound_events(void *sound)
{
    static const Guid NOTIFY = {0xb0210783, 0x89cd, 0x11d0, {0xaf, 0x08, 0x00, 0xa0, 0xc9, 0x25, 0xcd, 0x16}};
    struct Place { u32 offset; HANDLE event; };
    WaveFormat format = {1, 2, 44100, 176400, 4, 16, 0};
    SoundDesc about = {sizeof about, 0x18100, 8192, 0, &format, {}};
    void *buffer = nullptr, *notify = nullptr;
    HANDLE played = CreateEventA(nullptr, 0, 0, nullptr);
    const Place places[] = {{4095, played}, {8191, played}};
    say("a buffer with events", call<3>(sound, &about, &buffer, (void *)nullptr) == 0 && call<0>(buffer, &NOTIFY, &notify) == 0 && notify);
    say("the events come", call<3>(notify, 2u, places) == 0 && call<12>(buffer, 0u, 0u, 1u) == 0 && WaitForSingleObject(played, 0xffffffff) == 0 && WaitForSingleObject(played, 0xffffffff) == 0);
    u8 *first = nullptr, *middle = nullptr, *second = nullptr;
    u32 sizes[2] = {};
    const bool locked = call<11>(buffer, 0u, 64u, &first, &sizes[0], &second, &sizes[1], 0u) == 0 && call<19>(buffer, first, 64u, second, 0u) == 0
        && call<11>(buffer, 4096u, 64u, &middle, &sizes[0], &second, &sizes[1], 0u) == 0 && call<19>(buffer, middle, 64u, second, 0u) == 0;
    say("Lock gives the sound itself, so its beginning can be reckoned from any place", locked && first && middle == first + 4096);
    say("they go", call<18>(buffer) == 0 && release(notify) == 1 && release(buffer) == 0);
}

static void by_number()
{
    void *sound = nullptr, *record = (void *)1, *old = (void *)1;
    say("DirectSound 8 by its number", DirectSoundCreate8(nullptr, &sound, nullptr) == 0 && sound && release(sound) == 0);
    say("nothing records", DirectSoundCaptureCreate(nullptr, &old, nullptr) == (int)0x88780078 && !old && DirectSoundCaptureCreate8(nullptr, &record, nullptr) == (int)0x88780078 && !record);
    say("a place is needed", DirectSoundCaptureCreate8(nullptr, nullptr, nullptr) == (int)0x80070057);
    void *const by_name = LoadLibraryA("dsound.dll"); // OpenAL Soft wants all four
    say("what sound libraries look for", GetProcAddress(by_name, "DirectSoundCreate") && GetProcAddress(by_name, "DirectSoundEnumerateW") && GetProcAddress(by_name, "DirectSoundCaptureCreate")
        && GetProcAddress(by_name, "DirectSoundCaptureEnumerateW"));
    say("and SDL2", GetProcAddress(by_name, "DirectSoundCreate8") && GetProcAddress(by_name, "DirectSoundCaptureCreate8"));
    u32 state[4] = {}, motors = 0;
    say("no fifth controller", XInputGetState(4, state) == 160 && XInputSetState(4, &motors) == 160);
    void *sounds = LoadLibraryA("dsound.dll");
    say("found while running", GetProcAddress(sounds, (const char *)1) == (void *)DirectSoundCreate && GetProcAddress(sounds, (const char *)3) && !GetProcAddress(sounds, (const char *)99));
    static const char *const versions[] = {"xinput1_1.dll", "xinput1_2.dll", "xinput1_3.dll", "xinput1_4.dll"};
    static const u64 numbers[] = {2, 3, 4, 5, 7, 8, 100, 101, 103};
    for (const char *name : versions) {
        void *pads = LoadLibraryA(name);
        bool all = pads != nullptr;
        for (const u64 n : numbers) all = all && GetProcAddress(pads, (const char *)n);
        say(name, all);
    }
}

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
    release(buffer);
    sound_events(sound), wide_input(window);
    release(sound);
    by_number();
    ExitProcess(failures);
}
