// DirectMusic through its tables of methods, in the way that programs made with GameMaker 5 to 8 use it: a song from memory or a file, played over
// an audio path; what the loader refuses goes to MCI instead. How it sounds is measured in tests/kit/directmusic.cpp.
#include "report.h"
#include "between_pictures.h"

typedef unsigned short u16;
typedef unsigned char u8;
struct Guid { u32 a; u16 b, c; u8 d[8]; };
API long __stdcall CoInitialize(void *);
API long __stdcall CoCreateInstance(const Guid *, void *, u32, const Guid *, void **);

template <class... A> static long call(void *object, int slot, A... a) { return (*(long(__stdcall ***)(void *, A...))object)[slot](object, a...); }
enum { QUERY = 0, RELEASE = 2 };
enum { PLAY = 4, STOP = 5, SEGMENT_STATE = 6, TO_CLOCK = 12, TO_MUSIC = 13, IS_PLAYING = 14, TIME = 15, GET_GLOBAL = 33, SET_GLOBAL = 34, CLOSE = 38, INIT = 44, PLAY_EX = 45, STOP_EX = 46, STANDARD_PATH = 49, DEFAULT_PATH = 51 };
enum { LENGTH = 3, GET_REPEATS = 5, REPEATS = 6, SET_PARAM = 19, START = 21, DOWNLOAD = 29, UNLOAD = 30 };
enum { GET = 3, GARBAGE = 12, RELEASE_IT = 13, FROM_FILE = 14 };

static const Guid PERFORMANCE = {0xd2ac2881, 0xb39b, 0x11d1, {0x87, 0x04, 0x00, 0x60, 0x08, 0x93, 0xb1, 0xbd}}, LOADER = {0xd2ac2892, 0xb39b, 0x11d1, {0x87, 0x04, 0x00, 0x60, 0x08, 0x93, 0xb1, 0xbd}};
static const Guid SEGMENT = {0xd2ac2882, 0xb39b, 0x11d1, {0x87, 0x04, 0x00, 0x60, 0x08, 0x93, 0xb1, 0xbd}}, VOLUME = {0xd2ac28b1, 0xb39b, 0x11d1, {0x87, 0x04, 0x00, 0x60, 0x08, 0x93, 0xb1, 0xbd}};
static const Guid MIDI_FILE = {0x06621075, 0xe92e, 0x11d1, {0xa8, 0xc5, 0x00, 0xc0, 0x4f, 0xa3, 0x72, 0x6e}};
static const Guid PERFORMANCE8 = {0x679c4137, 0xc62e, 0x4147, {0xb2, 0xb4, 0x9d, 0x56, 0x9a, 0xcb, 0x25, 0x4c}}, LOADER8 = {0x19e7c08c, 0x0a44, 0x4e6a, {0xa1, 0x16, 0x59, 0x5a, 0x7c, 0xd5, 0xde, 0x8c}};
static const Guid SEGMENT8 = {0xc6784488, 0x41a3, 0x418f, {0xaa, 0x15, 0xb3, 0x50, 0x93, 0xba, 0x42, 0xd4}};

struct Description { u32 size, valid; Guid object, type; u32 date[2], version[2]; u16 name[64], category[64], file[260]; long long bytes; const u8 *data; void *stream; };
static_assert(sizeof(Description) == 0x350, "as on Windows");
static const u8 song[] = {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96, 'M', 'T', 'r', 'k', 0, 0, 0, 12, 0, 0x90, 69, 100, 48, 0x80, 69, 0, 0, 0xff, 0x2f, 0};

extern "C" void __stdcall start()
{
    void *performance = nullptr, *loader = nullptr, *segment = nullptr, *none = &none, *sound = nullptr, *path = nullptr, *state = nullptr, *same = nullptr;
    CoInitialize(nullptr);
    say("the performance", CoCreateInstance(&PERFORMANCE, nullptr, 3, &PERFORMANCE8, &performance) == 0 && performance);
    say("the loader", CoCreateInstance(&LOADER, nullptr, 3, &LOADER8, &loader) == 0 && loader);
    if (!performance || !loader) ExitProcess(1);
    say("InitAudio", call(performance, INIT, (void *)nullptr, &sound, (void *)nullptr, 8u, 64u, 0x3fu, (void *)nullptr) == 0 && sound);
    say("a second time it fails", call(performance, INIT, (void *)nullptr, (void *)nullptr, (void *)nullptr, 8u, 64u, 0x3fu, (void *)nullptr) < 0);

    static Description about;
    about.size = sizeof about, about.valid = 0x402, about.type = SEGMENT, about.bytes = sizeof song, about.data = song;
    say("a song from memory", call(loader, GET, &about, &SEGMENT8, &segment) == 0 && segment);
    about.data = (const u8 *)"\xff\xfb\x90\x64\0\0\0\0\0\0\0\0\0\0\0\0", about.bytes = 16;
    say("but not an MP3", call(loader, GET, &about, &SEGMENT8, &none) < 0 && !none);
    none = &none;
    say("nor a file that is not there", call(loader, FROM_FILE, &SEGMENT, &SEGMENT8, u"nothing.mid", &none) < 0 && !none);
    if (!segment) ExitProcess(1);
    long length = 0;
    u32 repeats = 0;
    say("it is a MIDI file", call(segment, SET_PARAM, &MIDI_FILE, 0xffffffffu, 0u, 0l, (void *)nullptr) == 0 && call(segment, DOWNLOAD, performance) == 0);
    say("half a beat", call(segment, LENGTH, &length) == 0 && length == 384);
    say("for ever", call(segment, REPEATS, 0xffffffffu) == 0 && call(segment, GET_REPEATS, &repeats) == 0 && repeats == 0xffffffffu);
    say("an audio path", call(performance, STANDARD_PATH, 8u, 64u, 1, &path) == 0 && path && call(performance, DEFAULT_PATH, &same) == 0 && same && same != path && call(same, RELEASE) == 1);
    say("its volume", call(path, 5, -600l, 0u) == 0);
    none = &none;
    say("no buffer to be had", call(path, 3, 0xfffffffbu, 0x6000u, 0u, &SEGMENT, 0u, &SEGMENT8, &none) < 0 && !none);

    say("it is not playing", call(performance, IS_PLAYING, segment, (void *)nullptr) == 1);
    say("PlaySegmentEx", call(performance, PLAY_EX, segment, (void *)nullptr, (void *)nullptr, 0x4000u, 0ll, &state, (void *)nullptr, path) == 0 && state);
    say("it is playing", call(performance, IS_PLAYING, segment, (void *)nullptr) == 0 && call(performance, IS_PLAYING, (void *)nullptr, state) == 0);
    for (u32 begun = GetTickCount(); GetTickCount() - begun < 3000 && call(performance, SEGMENT_STATE, &same, 0l) != 0;) Sleep(5);
    say("its state is the one that was given", same == state && call(same, RELEASE) == 1);
    say("its segment", call(state, 4, &same) == 0 && same == segment && call(same, RELEASE) >= 1);
    long long clock = 0, later = 0;
    long now = 0, back = 0;
    say("the time", call(performance, TIME, &clock, &now) == 0 && clock > 0);
    say("there and back", call(performance, TO_CLOCK, now + 1536, &later) == 0 && later - clock > 9500000 && later - clock < 10500000 && call(performance, TO_MUSIC, later, &back) == 0 && back - now > 1300 && back - now < 1800);
    long volume = -1000, got = 0;
    say("the volume of all", call(performance, SET_GLOBAL, &VOLUME, &volume, 4u) == 0 && call(performance, GET_GLOBAL, &VOLUME, &got, 4u) == 0 && got == -1000);
    say("StopEx", call(performance, STOP_EX, segment, 0ll, 0u) == 0 && call(performance, IS_PLAYING, segment, (void *)nullptr) == 1);
    say("PlaySegment", call(performance, PLAY, segment, 0x80u, 0ll, (void *)nullptr) == 0 && call(performance, IS_PLAYING, segment, (void *)nullptr) == 0);
    say("Stop", call(performance, STOP, segment, (void *)nullptr, 0l, 0u) == 0 && call(performance, IS_PLAYING, segment, (void *)nullptr) == 1);
    say("it is let go", call(state, RELEASE) == 0 && call(path, RELEASE) == 0 && call(segment, UNLOAD, performance) == 0 && call(loader, RELEASE_IT, segment) == 0);
    call(loader, GARBAGE);
    call(segment, RELEASE);
    say("all is taken down", call(performance, CLOSE) == 0 && call(performance, RELEASE) == 0 && call(loader, RELEASE) == 0);
    call(sound, RELEASE);
    ExitProcess(failures);
}
