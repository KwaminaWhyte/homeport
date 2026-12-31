// A 64-bit Windows program that reads a film with Media Foundation the two ways games do: at once from a file, and from a stream of
// its own with a callback that gets the pictures. The film is red for 0.4 seconds and blue for 0.4, with a tone.
#include "objects.h"

typedef long long i64;
API int MFStartup(u32, u32);
API int MFShutdown();
API int MFCreateAttributes(void **, u32);
API int MFCreateMediaType(void **);
API int MFCreateSourceResolver(void **);
API int MFCreateSourceReaderFromURL(const wchar_t *, void *, void **);
API int MFCreateSourceReaderFromMediaSource(void *, void *, void **);
API HANDLE CreateFileA(const char *, u32, u32, void *, u32, u32, HANDLE);
API int ReadFile(HANDLE, void *, u32, u32 *, void *);
API u32 GetFileSize(HANDLE, u32 *);
API HANDLE CreateEventA(void *, int, int, const char *);
API int SetEvent(HANDLE);
API u32 WaitForSingleObject(HANDLE, u32);
API u32 GetCurrentThreadId();

#define MEDIA(code) {code, 0, 0x10, {0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71}}
static const Guid VIDEO = MEDIA(0x73646976), AUDIO = MEDIA(0x73647561), NV12 = MEDIA(0x3231564e), PCM = MEDIA(1), H264 = MEDIA(0x34363248);
static const Guid MAJOR = {0x48eba18e, 0xf8c9, 0x4687, {0xbf, 0x11, 0x0a, 0x74, 0xc9, 0xf9, 0x6a, 0x8f}}, SUBTYPE = {0xf7e34c9a, 0x42e8, 0x4714, {0xb7, 0x4b, 0xcb, 0x29, 0xd7, 0x2c, 0x35, 0xe5}};
static const Guid FRAME_SIZE = {0x1652c33d, 0xd6b2, 0x4012, {0xb8, 0x34, 0x72, 0x03, 0x08, 0x49, 0xa3, 0x7d}}, CALLBACK = {0x1e3dbeac, 0xbb43, 0x4c35, {0xb5, 0x07, 0xcd, 0x64, 0x44, 0x64, 0xc9, 0x65}};
enum { PICTURES = 0xfffffffc, SOUND = 0xfffffffd, END = 2 };
enum { SET_GUID = 24, SET_UNKNOWN = 27, GET_UINT64 = 8, GET_GUID = 10, SAMPLE_TIME = 35, SAMPLE_WHOLE = 41 };
enum { NATIVE = 5, SET_TYPE = 7, READ = 9 };

// What a picture is: 'r'ed, 'b'lue or something else, by its brightness and its two colours in the middle.
static int color(void *sample)
{
    void *buffer = nullptr;
    u8 *data = nullptr;
    u32 room = 0, length = 0;
    if (!sample || call<SAMPLE_WHOLE>(sample, &buffer) || call<3>(buffer, &data, &room, &length)) return 0;
    const int y = data[64 * 24 + 32], u = data[64 * 48 + 64 * 12 + 32], v = data[64 * 48 + 64 * 12 + 33];
    call<4>(buffer), release(buffer);
    return length != 64 * 48 * 3 / 2 ? 0 : v > 200 && u < 130 && y < 110 ? 'r' : u > 200 && v < 140 && y < 60 ? 'b' : 0;
}
static bool set_kind(void *reader, u32 stream, const Guid &major, const Guid &kind)
{
    void *type = nullptr;
    const bool good = !MFCreateMediaType(&type) && !call<SET_GUID>(type, &MAJOR, &major) && !call<SET_GUID>(type, &SUBTYPE, &kind) && !call<SET_TYPE>(reader, stream, (u32 *)nullptr, type);
    return release(type), good;
}

// The program's own stream, which holds the film in memory. Like Unity's, it fails when it is read at its end.
static u8 film[65536];
static u64 film_size, film_at;
static int stream_what(void *, u32 *what) { return *what = 3, 0; }
static int stream_length(void *, u64 *length) { return *length = film_size, 0; }
static int stream_where(void *, u64 *at) { return *at = film_at, 0; }
static int stream_go(void *, u64 at) { return film_at = at, 0; }
static int stream_end(void *, int *end) { return *end = film_at >= film_size, 0; }
static int stream_read(void *, u8 *to, u32 size, u32 *got)
{
    if (film_at >= film_size) return *got = 0, (int)0x80004005;
    *got = film_size - film_at < size ? (u32)(film_size - film_at) : size;
    memcpy(to, film + film_at, *got), film_at += *got;
    return 0;
}
static int not_made(void *) { return (int)0x80004001; }
static const void *const stream_table[] = {(void *)own_query, (void *)own_add, (void *)own_release, (void *)stream_what, (void *)stream_length, (void *)not_made, (void *)stream_where, (void *)stream_go,
    (void *)stream_end, (void *)stream_read, (void *)not_made, (void *)not_made, (void *)not_made, (void *)not_made, (void *)not_made, (void *)not_made, (void *)not_made, (void *)not_made};

static HANDLE came;
static int last_status, last_color;
static u32 last_flags, last_thread;
static i64 last_time;
static int on_sample(void *, int status, u32, u32 flags, i64 time, void *sample)
{
    last_status = status, last_flags = flags, last_time = time, last_color = color(sample), last_thread = GetCurrentThreadId();
    return SetEvent(came), 0;
}
static int nothing(void *) { return 0; }
static const void *const callback_table[] = {(void *)own_query, (void *)own_add, (void *)own_release, (void *)on_sample, (void *)nothing, (void *)nothing};

static void at_once()
{
    void *reader = nullptr, *type = nullptr, *sample = nullptr;
    say("a reader of a file", MFCreateSourceReaderFromURL(L"film.mp4", nullptr, &reader) == 0 && reader);
    if (!reader) return;
    Guid kind = {};
    u64 size = 0;
    say("it is H.264", !call<NATIVE>(reader, (u32)PICTURES, 0u, &type) && !call<GET_GUID>(type, &SUBTYPE, &kind) && kind.a == H264.a);
    say("its size", !call<GET_UINT64>(type, &FRAME_SIZE, &size) && size == (64ull << 32 | 48));
    release(type);
    say("pictures as NV12", set_kind(reader, PICTURES, VIDEO, NV12) && set_kind(reader, SOUND, AUDIO, PCM));
    int pictures = 0, wrong = 0;
    u32 flags = 0, stream = 0;
    i64 time = -1, before = -1;
    while (!(flags & END) && pictures < 100) {
        if (call<READ>(reader, (u32)PICTURES, 0u, &stream, &flags, &time, &sample)) break;
        if (!sample) continue;
        wrong += color(sample) != (pictures < 10 ? 'r' : 'b') || time <= before;
        before = time, ++pictures, release(sample), sample = nullptr;
    }
    say("ten red, ten blue, in order", pictures == 20 && !wrong && (flags & END));
    u64 bytes = 0;
    int loudest = 0;
    for (flags = 0; !(flags & END) && !call<READ>(reader, (u32)SOUND, 0u, &stream, &flags, &time, &sample);) {
        void *buffer = nullptr;
        short *data = nullptr;
        u32 length = 0;
        if (!sample || call<SAMPLE_WHOLE>(sample, &buffer) || call<3>(buffer, &data, (u32 *)nullptr, &length)) continue;
        for (u32 i = 0; i < length / 2; ++i) if (data[i] > loudest) loudest = data[i];
        bytes += length;
        call<4>(buffer), release(buffer), release(sample), sample = nullptr;
    }
    say("0.8 seconds of a tone", bytes > 70000 && loudest > 1000);
    release(reader);
}

static void by_callback()
{
    HANDLE file = CreateFileA("film.mp4", 0x80000000, 1, nullptr, 3, 0, nullptr);
    u32 got = 0;
    ReadFile(file, film, sizeof film, &got, nullptr), film_size = got, CloseHandle(file);
    Own stream = {stream_table, 1, 0}, callback = {callback_table, 1, 0};
    void *resolver = nullptr, *source = nullptr, *reader = nullptr, *settings = nullptr;
    u32 kind = 9;
    say("a source of the program's stream", !MFCreateSourceResolver(&resolver) && !call<4>(resolver, &stream, (const wchar_t *)nullptr, 0x11u, nullptr, &kind, &source) && source && kind == 0);
    if (!source) return;
    say("a reader with a callback", !MFCreateAttributes(&settings, 1) && !call<SET_UNKNOWN>(settings, &CALLBACK, &callback) && !MFCreateSourceReaderFromMediaSource(source, settings, &reader) && reader);
    if (!reader) return;
    came = CreateEventA(nullptr, 0, 0, nullptr);
    int pictures = 0, wrong = 0;
    if (set_kind(reader, PICTURES, VIDEO, NV12)) for (;;) {
        if (call<READ>(reader, (u32)PICTURES, 0u, (u32 *)nullptr, (u32 *)nullptr, (i64 *)nullptr, (void **)nullptr) || WaitForSingleObject(came, 10000) || last_status || (last_flags & END)) break;
        wrong += last_color != (pictures < 10 ? 'r' : 'b') || last_thread == GetCurrentThreadId();
        if (++pictures > 100) break;
    }
    say("the callback gets them on another thread", pictures == 20 && !wrong && (last_flags & END));
    release(reader), release(settings);
    say("the source ends", call<12>(source) == 0); // Shutdown, of what came as an IUnknown
    release(source), release(resolver);
    say("all of the program's objects are let go", stream.count == 1 && callback.count == 1);
}

extern "C" void start()
{
    say("Media Foundation", MFStartup(0x20070, 0) == 0);
    at_once();
    by_callback();
    MFShutdown();
    ExitProcess(failures);
}
