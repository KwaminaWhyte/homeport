// DirectSound's recording side through its tables of methods, as SDL2 and OpenAL Soft use it. ctest gives a file with a tone of 330 Hz in place of a
// microphone. For 32 and 64 bits.
#include "report.h"
#include "between_pictures.h"

typedef unsigned short u16;
struct Guid { u32 a; u16 b, c; unsigned char d[8]; };
#pragma pack(push, 1)
struct Format { u16 tag, channels; u32 rate, average; u16 align, bits, extra; };
#pragma pack(pop)
struct Description { u32 size, flags, bytes, reserved; const Format *format; u32 effects; void *effect; };
struct Mark { u32 at; HANDLE event; };
template <class... A> static long call(void *object, int slot, A... a) { return (*(long(__stdcall ***)(void *, A...))object)[slot](object, a...); }
enum { QUERY = 0, RELEASE = 2, CREATE = 3, CAPS = 3, POSITION = 4, STATUS = 6, LOCK = 8, START = 9, STOP = 10, UNLOCK = 11, SET_MARKS = 3 };
enum : u32 { RATE = 22050, BYTES = RATE }; // half a second of 16-bit mono

static const Guid NOTIFY = {0xb0210783, 0x89cd, 0x11d0, {0xaf, 0x08, 0x00, 0xa0, 0xc9, 0x25, 0xcd, 0x16}}, CLASS8 = {0xe4bcac13, 0x7f99, 0x4908, {0x9a, 0x8e, 0x74, 0xe3, 0xbf, 0x24, 0xb6, 0xe1}};
static const Guid CAPTURE = {0xb0210781, 0x89cd, 0x11d0, {0xaf, 0x08, 0x00, 0xa0, 0xc9, 0x25, 0xcd, 0x16}}, BUFFER8 = {0x00990df4, 0x0dbb, 0x4872, {0x83, 0x3e, 0x6d, 0x30, 0x3e, 0x80, 0xae, 0xb6}};
static const Guid MUSIC = {0xd2ac2881, 0xb39b, 0x11d1, {0x87, 0x04, 0x00, 0x60, 0x08, 0x93, 0xb1, 0xbd}};

static u32 devices;
static Guid last;
static int __stdcall each(const Guid *device, const char *name, const char *module, void *context)
{
    if (context != &devices || !name || !*name || !module || (device != nullptr) != (devices > 0)) ++failures;
    if (device) last = *device;
    return ++devices, 1;
}
static int __stdcall each_wide(const Guid *, const wchar_t *name, const wchar_t *, void *) { return devices += name[0] == L'P' && name[1] == L'r', 0; }

extern "C" void __stdcall start()
{
    auto list = find<long(__stdcall *)(int(__stdcall *)(const Guid *, const char *, const char *, void *), void *)>("dsound.dll", "DirectSoundCaptureEnumerateA");
    auto list_wide = find<long(__stdcall *)(int(__stdcall *)(const Guid *, const wchar_t *, const wchar_t *, void *), void *)>("dsound.dll", "DirectSoundCaptureEnumerateW");
    auto create = find<long(__stdcall *)(const Guid *, void **, void *)>("dsound.dll", "DirectSoundCaptureCreate8");
    void *capture = nullptr, *buffer = nullptr, *notify = nullptr, *newer = nullptr;
    say("the devices", list(each, &devices) == 0 && devices == 2);
    devices = 0;
    say("and their wide names", list_wide(each_wide, nullptr) == 0 && devices == 1);
    say("one by its identifier", create(&last, &capture, nullptr) == 0 && capture);
    if (!capture) ExitProcess(1);
    u32 caps[4] = {16}, status = 9, at = 9;
    say("two channels", call(capture, 4, caps) == 0 && caps[3] == 2);
    const Format format = {1, 1, RATE, 2 * RATE, 2, 16, 0};
    Description about = {sizeof about, 0, BYTES, 0, &format, 0, nullptr};
    say("a buffer", call(capture, CREATE, &about, &buffer, nullptr) == 0 && buffer);
    if (!buffer) ExitProcess(1);
    say("its interfaces", call(buffer, QUERY, &BUFFER8, &newer) == 0 && newer && call(newer, RELEASE) == 1 && call(buffer, QUERY, &NOTIFY, &notify) == 0 && notify);
    say("not running", call(buffer, STATUS, &status) == 0 && !status);
    Mark marks[2] = {{BYTES / 2 - 1, CreateEventA(nullptr, 0, 0, nullptr)}, {0xffffffffu, CreateEventA(nullptr, 0, 0, nullptr)}};
    say("places in it", call(notify, SET_MARKS, 2u, marks) == 0);
    say("it records", call(buffer, START, 1u) == 0 && call(buffer, STATUS, &status) == 0 && status == 3);
    say("half of it", WaitForSingleObject(marks[0].event, 3000) == 0 && call(buffer, POSITION, nullptr, &at) == 0 && at >= BYTES / 2 && at < BYTES);
    void *first = nullptr, *second = &first;
    u32 first_bytes = 0, second_bytes = 9;
    say("it can be read", call(buffer, LOCK, 0u, BYTES / 2, &first, &first_bytes, &second, &second_bytes, 0u) == 0 && first && first_bytes == BYTES / 2 && !second && !second_bytes);
    int ups = 0;
    for (u32 i = 1; first && i < BYTES / 4; ++i) ups += ((short *)first)[i - 1] < 0 && ((short *)first)[i] >= 0;
    if (ups < 81 || ups > 84) say_number("times up in a quarter of a second", (u32)ups), ++failures; // 330 a second
    say("and given back", call(buffer, UNLOCK, first, first_bytes, second, second_bytes) == 0);
    say("it stops", call(buffer, STOP) == 0 && WaitForSingleObject(marks[1].event, 1000) == 0 && call(buffer, STATUS, &status) == 0 && !status);
    say("it goes", call(notify, RELEASE) == 1 && call(buffer, RELEASE) == 0 && call(capture, RELEASE) == 0);

    auto begin = find<long(__stdcall *)(void *)>("ole32.dll", "CoInitialize");
    auto make = find<long(__stdcall *)(const Guid *, void *, u32, const Guid *, void **)>("ole32.dll", "CoCreateInstance");
    begin(nullptr), capture = nullptr;
    say("by its class", make(&CLASS8, nullptr, 1, &CAPTURE, &capture) == 0 && capture && call(capture, 4, caps) < 0 && call(capture, 5, nullptr) == 0 && call(capture, 4, caps) == 0 && call(capture, RELEASE) == 0);
    void *music = &music;
    if (sizeof(void *) == 8) say("no DirectMusic for 64 bits", make(&MUSIC, nullptr, 1, &MUSIC, &music) == (long)0x80040154 && !music);
    ExitProcess(failures);
}
