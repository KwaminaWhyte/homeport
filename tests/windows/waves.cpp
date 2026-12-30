// waveOut, PlaySound and MCI keep the program's time. With a virtual clock that is exact, whatever the sound device does, so that
// the same input gives the same run. For 32 and 64 bits.
#include "report.h"
#include "between_pictures.h"

typedef unsigned short u16;
#pragma pack(push, 1)
struct Format { u16 tag, channels; u32 rate, average; u16 align, bits, extra; };
#pragma pack(pop)
struct Header { char *data; u32 bytes, recorded; void *user; u32 flags, loops; Header *next; void *reserved; };
struct Time { u32 type, value, more; };
enum : u32 { RATE = 22050, TENTH = RATE / 10 * 2, DONE = 1, FUNCTION = 0x30000, EVENT = 0x50000, BYTES = 4 };
static const Format format = {1, 1, RATE, RATE * 2, 2, 16, 0};

static auto wave(const char *name) { return find<u32(__stdcall *)(HANDLE, Header *, u32)>("winmm.dll", name); }
static auto wave_alone(const char *name) { return find<u32(__stdcall *)(HANDLE)>("winmm.dll", name); }
static u32 open_wave(HANDLE *out, const void *callback, u32 flags)
{
    return find<u32(__stdcall *)(HANDLE *, u32, const Format *, const void *, void *, u32)>("winmm.dll", "waveOutOpen")(out, 0xffffffffu, &format, callback, nullptr, flags);
}
// Whether this many milliseconds went by. On a real clock the device takes parts ahead of time, and the Mac may be busy.
static bool took(const char *what, u32 start, u32 expected)
{
    const u32 gone = GetTickCount() - start;
    const bool right = time_is_real() ? gone < 5000 : gone + 10 >= expected && gone <= expected + 15;
    if (!right) say_number(what, gone);
    return right;
}

static volatile u32 heard, heard_at[2];
static HANDLE both;
static void __stdcall hears(HANDLE, u32 message, void *, Header *, void *)
{
    if (message != 0x3bd) return; // a part was played
    if (heard < 2) heard_at[heard] = GetTickCount();
    heard = heard + 1;
    if (heard == 2) find<int(__stdcall *)(HANDLE)>("kernel32.dll", "SetEvent")(both);
}
static short sound[TENTH / 2];
static Header parts[2];
static u32 play_two(HANDLE out)
{
    for (Header &part : parts) part = {reinterpret_cast<char *>(sound), TENTH}, wave("waveOutPrepareHeader")(out, &part, sizeof part);
    const u32 start = GetTickCount();
    for (Header &part : parts) say("a part is taken", wave("waveOutWrite")(out, &part, sizeof part) == 0);
    return start;
}
static bool shut(HANDLE out)
{
    bool good = true;
    for (Header &part : parts) good &= wave("waveOutUnprepareHeader")(out, &part, sizeof part) == 0;
    return good & (wave_alone("waveOutClose")(out) == 0);
}

static void waves()
{
    auto new_event = find<HANDLE(__stdcall *)(void *, int, int, const char *)>("kernel32.dll", "CreateEventA");
    auto position = find<u32(__stdcall *)(HANDLE, Time *, u32)>("winmm.dll", "waveOutGetPosition");
    both = new_event(nullptr, 0, 0, nullptr);
    HANDLE out = nullptr;
    say("a device that calls back", open_wave(&out, (const void *)hears, FUNCTION) == 0 && out);
    if (!out) return;
    u32 start = play_two(out);
    Sleep(50);
    Time at = {BYTES, 0, 0};
    say("after 50 milliseconds it is that far", position(out, &at, sizeof at) == 0 && at.type == BYTES && (time_is_real() || (at.value >= TENTH / 2 && at.value <= TENTH / 2 + 400)));
    say("both parts end", WaitForSingleObject(both, 5000) == 0 && heard == 2);
    say("after a tenth of a second each", took("  both", start, 200) && (time_is_real() || (heard_at[0] - start + 10 >= 100 && heard_at[0] - start <= 115)));
    say("it closes", shut(out));

    HANDLE done = new_event(nullptr, 0, 0, nullptr);
    say("a device with an event", open_wave(&out, done, EVENT) == 0);
    WaitForSingleObject(done, 5000); // that it is open
    start = play_two(out);
    u32 wakes = 0;
    while (wakes < 50 && !(parts[1].flags & DONE) && WaitForSingleObject(done, 5000) == 0) ++wakes;
    say("the event comes for each part", wakes >= 1 && wakes <= 3 && parts[0].flags & DONE && took("  the event", start, 200));
    say("it closes too", shut(out));

    say("a device that is only asked", open_wave(&out, nullptr, 0) == 0);
    start = play_two(out);
    for (int i = 0; i < 5000 && !(parts[1].flags & DONE); ++i) Sleep(1);
    say("a part is marked when it was played", parts[1].flags & DONE && took("  the mark", start, 200));
    start = play_two(out);
    say("what is stopped comes back at once", wave_alone("waveOutReset")(out) == 0 && parts[1].flags & DONE && took("  stopped", start, 0) && shut(out));
}

static struct { char riff[4]; u32 size; char kind[8]; u32 format_size; Format format; char data[4]; u32 bytes; short sound[TENTH / 2]; } __attribute__((packed)) file;
static void whole_sounds()
{
    auto play = find<int(__stdcall *)(const void *, u32)>("winmm.dll", "sndPlaySoundA");
    auto tell = find<u32(__stdcall *)(const char *, char *, u32, HANDLE)>("winmm.dll", "mciSendStringA");
    const char names[] = "RIFFWAVEfmt data";
    for (int i = 0; i < 4; ++i) file.riff[i] = names[i], file.kind[i] = names[4 + i], file.kind[4 + i] = names[8 + i], file.data[i] = names[12 + i];
    file.size = sizeof file - 8, file.format_size = sizeof(Format), file.format = format, file.bytes = TENTH;
    u32 start = GetTickCount();
    say("PlaySound returns when a sound is over", play && play(&file, 4) && took("  PlaySound", start, 100)); // 4: in memory
    start = GetTickCount();
    say("or at once", play(&file, 5) && took("  at once", start, 0) && play(nullptr, 0));

    HANDLE to = find<HANDLE(__stdcall *)(const char *, u32, u32, void *, u32, u32, HANDLE)>("kernel32.dll", "CreateFileA")("tenth.wav", 0x40000000, 0, nullptr, 2, 0x80, nullptr);
    u32 written = 0;
    say("a sound file", find<int(__stdcall *)(HANDLE, const void *, u32, u32 *, void *)>("kernel32.dll", "WriteFile")(to, &file, sizeof file, &written, nullptr) && written == sizeof file && CloseHandle(to));
    say("MCI opens it", tell("open tenth.wav type waveaudio alias tenth", nullptr, 0, nullptr) == 0);
    start = GetTickCount();
    say("and plays it to its end", tell("play tenth wait", nullptr, 0, nullptr) == 0 && took("  MCI", start, 100));
    char mode[32] = {};
    tell("play tenth from 0", nullptr, 0, nullptr), Sleep(50), tell("status tenth mode", mode, sizeof mode, nullptr);
    say("it plays", time_is_real() || (mode[0] == 'p' && mode[1] == 'l'));
    Sleep(70), tell("status tenth mode", mode, sizeof mode, nullptr);
    say("and has stopped", time_is_real() || (mode[0] == 's' && mode[1] == 't'));
    say("MCI closes it", tell("close tenth", nullptr, 0, nullptr) == 0);
}

static volatile int looks, over;
static u32 __stdcall other(void *)
{
    for (; !over; Sleep(5)) looks = looks + 1;
    return 0;
}
extern "C" void __stdcall start()
{
    for (u32 i = 0; i < TENTH / 2; ++i) sound[i] = file.sound[i] = short(i % 100 * 40);
    waves();
    HANDLE thread = CreateThread(nullptr, 0, other, nullptr, 0, nullptr);
    whole_sounds();
    say("another thread goes on meanwhile", time_is_real() || looks >= 40);
    over = 1, WaitForSingleObject(thread, 5000);
    ExitProcess(failures);
}
