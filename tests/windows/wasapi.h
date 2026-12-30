// WASAPI as a Windows program uses it, for the 32-bit and the 64-bit test: it finds the device, reads its name, and keeps its
// buffer full each time the event tells. Include it after report.h.
#pragma once

struct Id { u32 a; unsigned short b, c; unsigned char d[8]; };
static const Id DEVICES = {0xbcde0395, 0xe52f, 0x467c, {0x8e, 0x3d, 0xc4, 0x57, 0x92, 0x91, 0x69, 0x2e}};
static const Id DEVICES_IID = {0xa95664d2, 0x9614, 0x4f35, {0xa7, 0x46, 0xde, 0x8d, 0xb6, 0x36, 0x17, 0xe6}};
static const Id ENDPOINT_IID = {0x1be09788, 0x6894, 0x4089, {0x85, 0x86, 0x9a, 0x2a, 0x6c, 0x26, 0x5a, 0xc5}};
static const Id DEVICE_IID = {0xd666063f, 0x1587, 0x4e43, {0x81, 0xf1, 0xb9, 0x48, 0xe8, 0x07, 0x36, 0x3f}};
static const Id UNKNOWN_IID = {0, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
static const Id CLIENT = {0x1cb9ad4c, 0xdbfa, 0x4c32, {0xb1, 0x78, 0xc2, 0xf5, 0x68, 0xa7, 0x03, 0xb2}};
static const Id CLIENT_3 = {0x7ed4ee07, 0x8e67, 0x4cd4, {0x8c, 0x1a, 0x2b, 0x7a, 0x59, 0x87, 0xad, 0x42}};
static const Id RENDER = {0xf294acfc, 0x3146, 0x4483, {0xa7, 0xbf, 0xad, 0xdc, 0xa7, 0xc2, 0x60, 0xe2}};
static const Id CAPTURE = {0xc8adbd64, 0xe71e, 0x48a0, {0xa4, 0xde, 0x18, 0x5c, 0x39, 0x5c, 0xd3, 0x17}};
static const Id CLOCK = {0xcd63314f, 0x3fba, 0x4a1b, {0x81, 0x2c, 0xef, 0x96, 0x35, 0x87, 0x28, 0xe7}};
static const Id VOLUME = {0x87ce5498, 0x68d6, 0x44e5, {0x92, 0x15, 0x6d, 0xa4, 0x7e, 0xf8, 0x83, 0xd8}};
#pragma pack(push, 1)
struct Format { unsigned short tag, channels; u32 rate, bytes; unsigned short block, bits, extra; };
#pragma pack(pop)
struct Key { Id set; u32 number; };
struct Value { unsigned short kind, none[3]; union { void *text; u32 number; struct { u32 size; Format *format; } block; }; };
static_assert(sizeof(Value) == 8 + 2 * sizeof(void *), "PROPVARIANT");
static const Key NAME = {{0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}}, 14};
static const Key FORMAT = {{0xf19f064d, 0x082c, 0x4e27, {0xbc, 0x73, 0x68, 0x82, 0xa1, 0xbb, 0x8e, 0x4c}}, 0};
static const Key NOTHING = {{1, 2, 3, {4, 5, 6, 7, 8, 9, 10, 11}}, 2};
enum : long { NOT_FOUND = (long)0x80070490, NO_INTERFACE = (long)0x80004002, UNSUPPORTED = (long)0x88890008, TOO_LARGE = (long)0x88890006, NO_EVENT = (long)0x88890014 };

API long __stdcall CoInitialize(void *);
API long __stdcall CoCreateInstance(const Id *, void *, u32, const Id *, void **);
API void __stdcall CoTaskMemFree(void *);
API long __stdcall PropVariantClear(Value *);

template <class R = long, class... A> static R call(void *object, int slot, A... a) { return (*(R(__stdcall ***)(void *, A...))object)[slot](object, a...); }
static u32 padding(void *client)
{
    u32 frames = 0xdead;
    call(client, 6, &frames);
    return frames;
}

static void *find_device()
{
    void *devices = nullptr, *some = nullptr, *device = nullptr, *same = nullptr, *none = &none, *part = nullptr;
    u32 count = 9, flow = 9, state = 0;
    say("the devices", !CoCreateInstance(&DEVICES, nullptr, 1, &DEVICES_IID, &devices) && devices);
    if (!devices) return nullptr;
    say("one of them", !call(devices, 3, 2, 1u, &some) && !call(some, 3, &count) && count == 1 && !call(some, 4, 0u, &same));
    call(same, 2), say("the list ends", call<u32>(some, 2) == 0);
    say("no microphone", call(devices, 4, 1, 0, &none) == NOT_FOUND && !none);
    say("the usual one", !call(devices, 4, 0, 0, &device) && device);
    if (!device) return nullptr;
    unsigned short *id = nullptr;
    say("its number finds it", !call(device, 5, &id) && id && id[0] == '{' && !call(devices, 5, (const unsigned short *)id, &same) && same);
    CoTaskMemFree(id), call(same, 2);
    say("it is active and plays", !call(device, 6, &state) && state == 1 && !call(device, 0, &ENDPOINT_IID, &part) && !call(part, 3, &flow) && flow == 0);
    void *back = nullptr, *plain = nullptr;
    say("and is one object", !call(part, 0, &DEVICE_IID, &back) && back == device && !call(part, 0, &UNKNOWN_IID, &plain) && plain == device);
    call(back, 2), call(plain, 2), call(part, 2);
    static int news[1];
    say("news", !call(devices, 6, (void *)news) && !call(devices, 7, (void *)news));

    void *properties = nullptr;
    struct { Value value; u32 after; } room = {{}, 0x12345678};
    say("properties", !call(device, 4, 0u, &properties) && !call(properties, 3, &count) && count > 3);
    static const char SPEAKERS[] = "Speakers (";
    bool ok = !call(properties, 5, &NAME, &room.value) && room.value.kind == 31 && room.value.text;
    for (int i = 0; ok && SPEAKERS[i]; ++i) ok = ((unsigned short *)room.value.text)[i] == (unsigned char)SPEAKERS[i];
    say("its name", ok && !PropVariantClear(&room.value) && !room.value.kind && !room.value.text && room.after == 0x12345678);
    say("its format", !call(properties, 5, &FORMAT, &room.value) && room.value.kind == 65 && room.value.block.size == 40 && room.value.block.format->tag == 0xfffe);
    PropVariantClear(&room.value);
    say("one it lacks", !call(properties, 5, &NOTHING, &room.value) && !room.value.kind && call<u32>(properties, 2) == 0);
    say("Release", call<u32>(devices, 2) == 0);
    return device;
}

static void test_wasapi()
{
    CoInitialize(nullptr);
    void *library = LoadLibraryA("avrt.dll");
    auto sooner = (void *(__stdcall *)(const char *, u32 *))GetProcAddress(library, "AvSetMmThreadCharacteristicsA");
    auto again = (int(__stdcall *)(void *))GetProcAddress(library, "AvRevertMmThreadCharacteristics");
    u32 task = 0;
    void *asked = sooner ? sooner("Pro Audio", &task) : nullptr;
    say("a thread for sound", asked && task && again && again(asked));
    void *device = find_device(), *client = nullptr, *render = nullptr, *clock = nullptr, *volume = nullptr, *none = &none;
    if (!device) return;
    Format *mix = nullptr, *closest = nullptr;
    u32 frames = 0, usual = 0, step = 0, least = 0, most = 0;
    say("a client", !call(device, 3, &CLIENT_3, 23u, (void *)nullptr, &client) && client);
    if (!client) return;
    say("nothing else", call(device, 3, &NOTHING.set, 23u, (void *)nullptr, &none) == NO_INTERFACE && !none);
    say("the format", !call(client, 8, &mix) && mix->tag == 0xfffe && mix->channels == 2 && mix->bits == 32 && mix->block == 8 && mix->extra == 22);
    Format small = {1, 1, 11025, 22050, 2, 16, 0};
    say("what it takes", !call(client, 7, 0, (const Format *)mix, &closest) && !closest);
    say("another", call(client, 7, 0, (const Format *)&small, &closest) == 1 && closest && closest->rate == mix->rate);
    CoTaskMemFree(closest);
    long long period = 0, shortest = 0;
    say("how often", !call(client, 9, &period, &shortest) && period == 100000 && shortest == 100000);
    say("in frames", !call(client, 18, (const Format *)mix, &usual, &step, &least, &most) && usual == mix->rate / 100 && least == usual);
    say("another does not fit", call(client, 3, 0, 0u, 1000000ll, 0ll, (const Format *)&small, (void *)nullptr) == UNSUPPORTED);
    say("Initialize", !call(client, 3, 0, 0x40000u, 1000000ll, 0ll, (const Format *)mix, (void *)nullptr) && !call(client, 4, &frames) && frames >= mix->rate / 10);
    say("without its event", call(client, 10) == NO_EVENT);
    HANDLE event = CreateEventA(nullptr, 0, 0, nullptr);
    say("its event", !call(client, 13, event));
    say("its parts", !call(client, 14, &RENDER, &render) && !call(client, 14, &CLOCK, &clock) && !call(client, 14, &VOLUME, &volume) && render && clock && volume);
    none = &none;
    say("it does not record", call(client, 14, &CAPTURE, &none) == NO_INTERFACE && !none);
    float level = 0;
    int mute = 5;
    say("its volume", !call(volume, 3, 0.25f, (void *)nullptr) && !call(volume, 4, &level) && level == 0.25f && !call(volume, 5, 1, (void *)nullptr) && !call(volume, 6, &mute) && mute == 1);

    // As a game does: full at the start, and again what has gone each time.
    float *data = nullptr;
    say("too much", call(render, 3, frames + 1, &data) == TOO_LARGE && !data);
    unsigned long long place = 9, last = 0, when = 0, rate = 0, written = 0;
    bool ok = true, forward = true;
    int turns = 0;
    for (; written < mix->rate / 2 && turns < 200; ++turns) {
        const u32 room = frames - padding(client);
        if (room) {
            ok = ok && !call(render, 3, room, &data) && data;
            if (!ok) break;
            for (u32 i = 0; i < room * 2; ++i) data[i] = 0;
            ok = !call(render, 4, room, 0u), written += room;
        }
        if (!turns) ok = ok && !call(clock, 4, &place, &when) && !place && when && !call(client, 10);
        ok = ok && !WaitForSingleObject(event, 5000);
        forward = forward && !call(clock, 4, &place, (void *)nullptr) && place >= last && place <= written, last = place;
    }
    say("half a second", ok && written >= mix->rate / 2);
    say("its clock goes on", forward && last > 0 && !call(clock, 3, &rate) && rate == mix->rate);
    for (int i = 0; i < 100 && padding(client); ++i) WaitForSingleObject(event, 5000);
    say("all of it is played", !padding(client));
    say("Stop and Reset", !call(client, 11) && call(client, 11) == 1 && !call(client, 12) && !call(clock, 4, &place, (void *)nullptr) && !place);
    say("its parts keep it", call<u32>(client, 2) == 3 && !call(clock, 3, &rate) && rate == mix->rate);
    call(volume, 2), call(clock, 2);
    say("the last of them ends it", call<u32>(render, 2) == 0);

    say("with a conversion", !call(device, 3, &CLIENT, 23u, (void *)nullptr, &client) && !call(client, 3, 0, 0x88000000u, 0ll, 0ll, (const Format *)&small, (void *)nullptr));
    say("a tenth of a second", !call(client, 4, &frames) && frames >= 220 && !call(client, 14, &RENDER, &render) && !call(render, 3, 200u, &data) && !call(render, 4, 200u, 2u) && !call(client, 10));
    for (int i = 0; i < 200 && padding(client); ++i) Sleep(10);
    say("is played", !padding(client));
    call(render, 2), say("Release", call<u32>(client, 2) == 0 && call<u32>(device, 2) == 0);
    CoTaskMemFree(mix), CloseHandle(event);
}
