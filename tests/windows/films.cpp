// Media Foundation, for 32 and 64 bits: a film read the two ways games do, at once from a file, and from a stream of the program's
// own with a callback that gets the pictures. The film is red for 0.4 seconds and blue for 0.4, with a tone.
#include "report.h"

typedef unsigned char Byte;
typedef long long i64;
typedef unsigned long long Wide;
struct Guid { u32 a; unsigned short b, c; Byte d[8]; };
template <int Slot, class R = int, class... A> static R call(void *object, A... arguments) { return (*(R(__stdcall ***)(void *, A...))object)[Slot](object, arguments...); }
static u32 release(void *object) { return object ? call<2, u32>(object) : 0; }

// An object of the program's own, which Windows only gets as a pointer.
struct Own { const void *table; u32 count, asked; };
static int __stdcall own_query(Own *own, const Guid *, void **out) { return ++own->asked, ++own->count, *out = own, 0; }
static u32 __stdcall own_add(Own *own) { return ++own->count; }
static u32 __stdcall own_release(Own *own) { return --own->count; }
static const void *const own_table[] = {(void *)own_query, (void *)own_add, (void *)own_release};
static const Guid MINE = {0x12345678, 1, 2, {3, 4, 5, 6, 7, 8, 9, 10}};

API int __stdcall MFStartup(u32, u32);
API int __stdcall MFShutdown();
API int __stdcall MFCreateAttributes(void **, u32);
API int __stdcall MFCreateMediaType(void **);
API int __stdcall MFCreateMemoryBuffer(u32, void **);
API int __stdcall MFCreateSample(void **);
API int __stdcall MFCreateFile(u32, u32, u32, const wchar_t *, void **);
API int __stdcall MFPutWorkItem(u32, void *, void *);
API int __stdcall MFAverageTimePerFrameToFrameRate(Wide, u32 *, u32 *);
API int __stdcall MFTEnumEx(Guid, u32, const void *, const void *, void ***, u32 *);
API int __stdcall MFCreateSourceResolver(void **);
API int __stdcall MFCreateSourceReaderFromURL(const wchar_t *, void *, void **);
API int __stdcall MFCreateSourceReaderFromMediaSource(void *, void *, void **);
API int __stdcall PropVariantClear(void *);
API void __stdcall CoTaskMemFree(void *);
API HANDLE __stdcall CreateFileA(const char *, u32, u32, void *, u32, u32, HANDLE);
API int __stdcall ReadFile(HANDLE, void *, u32, u32 *, void *);

#define MEDIA(code) {code, 0, 0x10, {0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71}}
static const Guid VIDEO = MEDIA(0x73646976), AUDIO = MEDIA(0x73647561), NV12 = MEDIA(0x3231564e), PCM = MEDIA(1), H264 = MEDIA(0x34363248);
static const Guid MAJOR = {0x48eba18e, 0xf8c9, 0x4687, {0xbf, 0x11, 0x0a, 0x74, 0xc9, 0xf9, 0x6a, 0x8f}}, SUBTYPE = {0xf7e34c9a, 0x42e8, 0x4714, {0xb7, 0x4b, 0xcb, 0x29, 0xd7, 0x2c, 0x35, 0xe5}};
static const Guid FRAME_SIZE = {0x1652c33d, 0xd6b2, 0x4012, {0xb8, 0x34, 0x72, 0x03, 0x08, 0x49, 0xa3, 0x7d}}, CALLBACK = {0x1e3dbeac, 0xbb43, 0x4c35, {0xb5, 0x07, 0xcd, 0x64, 0x44, 0x64, 0xc9, 0x65}};
enum { PICTURES = 0xfffffffc, SOUND = 0xfffffffd, END = 2 };
enum { SET_GUID = 24, SET_UNKNOWN = 27, GET_UINT64 = 8, GET_GUID = 10, SAMPLE_TIME = 35, SAMPLE_WHOLE = 41 };
enum { NATIVE = 5, SET_TYPE = 7, READ = 9 };

static HANDLE came; // told of what comes on another thread
static int __stdcall not_made(void *) { return (int)0x80004001; }

// What a picture is: 'r'ed, 'b'lue or something else, by its brightness and its two colours in the middle.
static int color(void *sample)
{
    void *buffer = nullptr;
    Byte *data = nullptr;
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
static Byte film[65536];
static Wide film_size, film_at;
static int __stdcall stream_what(void *, u32 *what) { return *what = 3, 0; }
static int __stdcall stream_length(void *, Wide *length) { return *length = film_size, 0; }
static int __stdcall stream_where(void *, Wide *at) { return *at = film_at, 0; }
static int __stdcall stream_go(void *, Wide at) { return film_at = at, 0; }
static int __stdcall stream_end(void *, int *end) { return *end = film_at >= film_size, 0; }
static int __stdcall stream_read(void *, Byte *to, u32 size, u32 *got)
{
    if (film_at >= film_size) return *got = 0, (int)0x80004005;
    *got = film_size - film_at < size ? (u32)(film_size - film_at) : size;
    memcpy(to, film + film_at, *got), film_at += *got;
    return 0;
}
static const void *const stream_table[] = {(void *)own_query, (void *)own_add, (void *)own_release, (void *)stream_what, (void *)stream_length, (void *)not_made, (void *)stream_where, (void *)stream_go,
    (void *)stream_end, (void *)stream_read, (void *)not_made, (void *)not_made, (void *)not_made, (void *)not_made, (void *)not_made, (void *)not_made, (void *)not_made, (void *)not_made};

static int last_status, last_color;
static u32 last_flags, last_thread;
static i64 last_time;
static int __stdcall on_sample(void *, int status, u32, u32 flags, i64 time, void *sample)
{
    last_status = status, last_flags = flags, last_time = time, last_color = color(sample), last_thread = GetCurrentThreadId();
    return SetEvent(came), 0;
}
static int __stdcall nothing(void *) { return 0; }
static const void *const callback_table[] = {(void *)own_query, (void *)own_add, (void *)own_release, (void *)on_sample, (void *)nothing, (void *)nothing};

// What a value of an attribute looks like (PROPVARIANT).
struct Variant {
    unsigned short kind, none[3];
    union { u32 number; Wide wide; double real; void *pointer; struct { u32 size; void *data; } blob; };
};
static void values()
{
    static const Guid ONE = {1, 2, 3, {4}}, TWO = {2, 2, 3, {4}}, THREE = {3, 2, 3, {4}}, FOUR = {4, 2, 3, {4}}, NONE = {9, 2, 3, {4}};
    enum { GET_ITEM = 3, SAME_ITEM = 5, GET_DOUBLE = 9, GET_TEXT = 13, GET_BLOB = 16, SET_ITEM = 18, SET_UINT64 = 22, SET_DOUBLE = 23, SET_TEXT = 25, SET_BLOB = 26, COUNT = 30, ITEM_AT = 31, COPY = 32 };
    void *held = nullptr, *copy = nullptr;
    MFCreateAttributes(&held, 4), MFCreateAttributes(&copy, 4);
    static const Byte bytes[5] = {1, 2, 3, 4, 5};
    say("values are set", !call<SET_UINT64>(held, &ONE, 0x123456789abcdefull) && !call<SET_DOUBLE>(held, &TWO, 2.75) && !call<SET_TEXT>(held, &THREE, L"a film") && !call<SET_BLOB>(held, &FOUR, bytes, 5u));
    Wide wide = 0;
    double real = 0;
    wchar_t *text = nullptr;
    Byte *data = nullptr;
    u32 size = 0, count = 0;
    say("and read", !call<GET_UINT64>(held, &ONE, &wide) && wide == 0x123456789abcdefull && !call<GET_DOUBLE>(held, &TWO, &real) && real == 2.75);
    say("in memory to free", !call<GET_TEXT>(held, &THREE, &text, &size) && size == 6 && text[5] == 'm' && !text[6] && !call<GET_BLOB>(held, &FOUR, &data, &size) && size == 5 && data[4] == 5);
    CoTaskMemFree(text), CoTaskMemFree(data);
    Variant v = {};
    int same = 0;
    bool good = !call<GET_ITEM>(held, &ONE, &v) && v.kind == 21 && v.wide == 0x123456789abcdefull;
    v.wide = 77;
    good = good && !call<SET_ITEM>(held, &ONE, &v) && !call<GET_UINT64>(held, &ONE, &wide) && wide == 77 && !call<SAME_ITEM>(held, &ONE, &v, &same) && same;
    good = good && !call<GET_ITEM>(held, &THREE, &v) && v.kind == 31 && ((wchar_t *)v.pointer)[0] == 'a' && !PropVariantClear(&v) && !v.kind;
    good = good && !call<GET_ITEM>(held, &FOUR, &v) && v.kind == 0x1011 && v.blob.size == 5 && ((Byte *)v.blob.data)[2] == 3 && !call<SET_ITEM>(copy, &NONE, &v) && !PropVariantClear(&v);
    say("as variants", good && call<GET_ITEM>(held, &NONE, &v) == (int)0xc00d36e6);
    Guid key = {};
    say("copied, counted and by number", !call<COPY>(held, copy) && !call<COUNT>(copy, &count) && count == 4 && !call<ITEM_AT>(copy, 1u, &key, &v) && key.a >= 1 && key.a <= 4 && !PropVariantClear(&v));
    Own own = {own_table, 1, 0};
    void *back = nullptr;
    say("an object of the program's", !call<SET_UNKNOWN>(held, &NONE, &own) && own.count == 2 && !call<17>(held, &NONE, &MINE, &back) && back == &own && own.count == 3);
    own.count -= 1;
    release(held), release(copy);
    say("which is let go with them", own.count == 1);
    u32 above = 0, below = 0, many = 9;
    void **found = &held;
    say("a rate, and no decoders to choose from", !MFAverageTimePerFrameToFrameRate(333667, &above, &below) && above == 30000 && below == 1001 && !MFTEnumEx(ONE, 0, nullptr, nullptr, &found, &many) && !many && !found);
}

static u32 invoked;
static void *invoked_state;
static int __stdcall on_work(void *, void *result)
{
    void *state = nullptr;
    invoked += !call<3>(result, &state) && !call<4>(result);
    return invoked_state = state, SetEvent(came), 0;
}
static const void *const work_table[] = {(void *)own_query, (void *)own_add, (void *)own_release, (void *)not_made, (void *)on_work};
static void work_and_memory()
{
    Own callback = {work_table, 1, 0}, state = {own_table, 1, 0};
    came = CreateEventA(nullptr, 0, 0, nullptr);
    say("work for later", !MFPutWorkItem(1, &callback, &state) && !WaitForSingleObject(came, 10000) && invoked == 1 && invoked_state == &state && state.count == 2);
    void *buffer = nullptr, *other = nullptr, *sample = nullptr, *whole = nullptr;
    Byte *data = nullptr;
    u32 room = 0, length = 9;
    i64 time = 0;
    bool good = !MFCreateMemoryBuffer(1000, &buffer) && !MFCreateMemoryBuffer(10, &other) && !call<3>(buffer, &data, &room, &length) && room == 1000 && !length;
    for (u32 i = 0; good && i < 1000; ++i) data[i] = (Byte)i;
    say("a buffer", good && !call<4>(buffer) && !call<6>(buffer, 1000u) && call<6>(buffer, 1001u) < 0);
    good = !MFCreateSample(&sample) && !call<42>(sample, buffer) && !call<42>(sample, other) && !call<36>(sample, (i64)0x123456789a) && !call<35>(sample, &time) && time == 0x123456789a;
    say("a sample with two", good && !call<39>(sample, &room) && room == 2 && !call<6>(other, 7u));
    say("becomes one", !call<SAMPLE_WHOLE>(sample, &whole) && !call<3>(whole, &data, &room, &length) && length == 1007 && data[999] == (Byte)999);
    say("and all of it goes", release(whole) == 1 && release(sample) == 0 && release(buffer) == 0 && release(other) == 0);

    void *file = nullptr;
    Wide size = 0, at = 0;
    Byte start[8] = {};
    u32 got = 0;
    good = !MFCreateFile(1, 0, 0, L"film.mp4", &file) && !call<4>(file, &size) && size > 1000 && !call<15>(file, 0u, (i64)4, 0u, &at) && at == 4;
    say("a stream of a file", good && !call<9>(file, start, 4u, &got) && got == 4 && start[0] == 'f' && start[1] == 't' && !call<7>(file, (Wide)5) && !call<6>(file, &at) && at == 5);
    release(file);
}

static void at_once()
{
    void *reader = nullptr, *type = nullptr, *sample = nullptr;
    say("a reader of a file", MFCreateSourceReaderFromURL(L"film.mp4", nullptr, &reader) == 0 && reader);
    if (!reader) return;
    Guid kind = {};
    Wide size = 0;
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
    Wide bytes = 0;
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
    Variant long_ = {}, back = {};
    static const Guid DURATION = {0x6c990d33, 0xbb8e, 0x477a, {0x85, 0x98, 0x0d, 0x5d, 0x96, 0xfc, 0xd8, 0x8a}}, IN_TIME = {};
    say("how long it is", !call<12>(reader, 0xffffffffu, &DURATION, &long_) && long_.kind == 21 && long_.wide >= 7900000 && long_.wide <= 8600000);
    back.kind = 20, back.wide = 5000000;
    int first = 0;
    if (!call<8>(reader, &IN_TIME, &back)) for (int i = 0; i < 12 && !first; ++i) {
        if (call<READ>(reader, (u32)PICTURES, 0u, &stream, &flags, &time, &sample)) break;
        if (sample && time >= 5000000 - 400000) first = color(sample);
        if (sample) release(sample), sample = nullptr;
    }
    say("from the middle on it is blue", first == 'b');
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

extern "C" void __stdcall start()
{
    say("Media Foundation", MFStartup(0x20070, 0) == 0);
    values();
    work_and_memory();
    at_once();
    by_callback();
    MFShutdown();
    ExitProcess(failures);
}
