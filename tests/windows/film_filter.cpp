// A 32-bit Windows program that puts a DirectShow filter of its own in the graph to get the pictures of a film, as games do that draw
// films into a texture. film.avi is MPEG-4 with ADPCM sound: its upper half is red for 0.4 seconds, then blue, the lower half is green.
// The exit code is the number of failures.
#include "report.h"

typedef long HRESULT;
typedef unsigned short u16;
typedef unsigned char u8;
struct Guid { u32 a; u16 b, c; u8 d[8]; };
typedef void **Object; // its first word is the table of methods
API u32 __stdcall DispatchMessageA(const Message *);
API int __stdcall PeekMessageA(Message *, HANDLE, u32, u32, u32);
API HRESULT __stdcall CoInitialize(void *);
API HRESULT __stdcall CoCreateInstance(const Guid *, void *, u32, const Guid *, void *);
API void __stdcall CoTaskMemFree(void *);

#define QUARTZ(a) {a, 0x0ad4, 0x11ce, {0xb0, 0x3a, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70}}
static const Guid FILTER_GRAPH = {0xe436ebb3, 0x524f, 0x11ce, {0x9f, 0x53, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70}};
static const Guid RGB24 = {0xe436eb7d, 0x524f, 0x11ce, {0x9f, 0x53, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70}};
static const Guid VIDEO_INFO = {0x05589f80, 0xc356, 0x11ce, {0xbf, 0x01, 0x00, 0xaa, 0x00, 0x55, 0x59, 0x5a}};
static const Guid GRAPH = QUARTZ(0x56a868a9), CONTROL = QUARTZ(0x56a868b1), POSITION = QUARTZ(0x56a868b2), EVENTS = QUARTZ(0x56a868c0),
                  EVENT_SINK = QUARTZ(0x56a868a2), INPUT = QUARTZ(0x56a8689d);
struct MediaType { Guid major, sub; int fixed, temporal; u32 sample; Guid format; void *unknown; u32 length; u8 *bytes; };
struct VideoInfo { int source[4], target[4]; u32 rate, errors; long long frame; u32 size; int width, height; u16 planes, bits; u32 compression, image, rest[4]; };
struct Properties { long count, size, align, prefix; };
static_assert(sizeof(MediaType) == 72 && sizeof(VideoInfo) == 88, "as Windows has them");

template <class... A> static HRESULT call(void *object, int method, A... a)
{
    return ((HRESULT(__stdcall *)(void *, A...))(*(Object *)object)[method])(object, a...);
}
static bool same(const Guid &a, const Guid &b)
{
    const u32 *x = (const u32 *)&a, *y = (const u32 *)&b;
    return x[0] == y[0] && x[1] == y[1] && x[2] == y[2] && x[3] == y[3];
}

// -- The filter. It has one pin, takes only RGB24, and says so for everything else.

struct Part { void **table; long references; };
extern Part filter, pin, input, pins;
static u32 main_thread, pictures, refused, segments, flushes, ends, runs, stops, given;
static int width, height, bits;
static void *joined, *connected, *allocator;
static bool other_thread = true, in_order = true, whole = true, upright = true, was_red, was_blue, red_again, connection_told, jump_told;
static long long last;

static u32 __stdcall add(Part *self) { return ++self->references; }
static u32 __stdcall release(Part *self) { return --self->references; }
static HRESULT __stdcall query(Part *self, const Guid *iid, void **out)
{
    Part *found = self == &pin && same(*iid, INPUT) ? &input : nullptr;
    if (found) ++found->references;
    return *out = found, found ? 0 : 0x80004002;
}
static HRESULT __stdcall no1(void *, u32) { return 0x80004001; }
static HRESULT __stdcall no2(void *, u32, u32) { return 0x80004001; }
static HRESULT __stdcall no3(void *, u32, u32, u32) { return 0x80004001; }

static HRESULT __stdcall stop(Part *) { return ++stops, 0; }
static HRESULT __stdcall pause(Part *) { return 0; }
static HRESULT __stdcall run(Part *, long long) { return ++runs, 0; }
static HRESULT __stdcall enumerate(Part *, void **out) { return given = 0, ++pins.references, *out = &pins, 0; }
static HRESULT __stdcall join(Part *, void *graph, const wchar_t *name) { return joined = graph, graph && (!name || name[0] != 'm') ? 0x80004005 : 0; }
static HRESULT __stdcall next(Part *, u32 count, void **out, u32 *fetched)
{
    if (fetched) *fetched = count && !given;
    if (!count || given) return 1;
    return given = 1, ++pin.references, *out = &pin, count == 1 ? 0 : 1;
}

static HRESULT __stdcall receive_connection(Part *, void *other, const MediaType *type)
{
    const VideoInfo *info = (const VideoInfo *)type->bytes;
    if (!same(type->sub, RGB24) || !same(type->format, VIDEO_INFO)) return ++refused, 0x8004022a;
    width = info->width, height = info->height, bits = info->bits;
    return connected = other, call(other, 1), 0;
}
static HRESULT __stdcall disconnect(Part *) { return connected ? (call(connected, 2), connected = nullptr, 0) : 1; }
static HRESULT __stdcall connected_to(Part *, void **out) { return *out = connected, connected ? (call(connected, 1), 0) : 0x80040209; }
static HRESULT __stdcall direction(Part *, int *out) { return *out = 0, 0; }
static HRESULT __stdcall end_of_stream(Part *) { return ++ends, 0; }
static HRESULT __stdcall begin_flush(Part *) { return ++flushes, 0; }
static HRESULT __stdcall end_flush(Part *) { return 0; }
static HRESULT __stdcall new_segment(Part *, long long from, long long to, double rate)
{
    return segments += from == 0 && to > 6000000 && to < 9500000 && rate == 1.0, last = -1, 0;
}
static HRESULT __stdcall notify_allocator(Part *, void *what, int) { return allocator = what, call(what, 1), 0; }
static HRESULT __stdcall requirements(Part *, Properties *out) { return *out = {3, 0, 0, 0}, 0; }

static bool like(const u8 *p, int r, int g, int b)
{
    const int off[3] = {p[0] - b, p[1] - g, p[2] - r};
    for (int one : off) if (one < -40 || one > 40) return false;
    return true;
}
static HRESULT __stdcall receive(Part *, void *sample)
{
    u8 *bytes = nullptr;
    long long from = 0, to = 0;
    other_thread &= GetCurrentThreadId() != main_thread;
    whole &= !call(sample, 3, &bytes) && call(sample, 4) >= 64 * 48 * 3 && call(sample, 11) == 64 * 48 * 3;
    in_order &= !call(sample, 5, &from, &to) && from > last && to >= from;
    last = from;
    Sleep(5); // a filter may wait here
    if (!pictures++) jump_told = call(sample, 15) == 0;
    if (!bytes) return 0;
    const u8 *low = bytes + 8 * 192 + 30, *high = bytes + 40 * 192 + 30; // rows go from the bottom up
    upright &= like(low, 0, 255, 0);
    red_again |= was_blue && like(high, 255, 0, 0);
    was_red |= like(high, 255, 0, 0), was_blue |= like(high, 0, 0, 255);
    return 0;
}

#define UNKNOWN (void *)query, (void *)add, (void *)release
static void *filter_table[] = {UNKNOWN, (void *)no1, (void *)stop, (void *)pause, (void *)run, (void *)no2, (void *)no1, (void *)no1, (void *)enumerate, (void *)no2, (void *)no1, (void *)join, (void *)no1};
static void *pins_table[] = {UNKNOWN, (void *)next, (void *)no1, (void *)pause, (void *)no1};
static void *pin_table[] = {UNKNOWN, (void *)no2, (void *)receive_connection, (void *)disconnect, (void *)connected_to, (void *)no1, (void *)no1, (void *)direction, (void *)no1, (void *)no1, (void *)no1, (void *)no2,
                            (void *)end_of_stream, (void *)begin_flush, (void *)end_flush, (void *)new_segment};
static void *input_table[] = {UNKNOWN, (void *)no1, (void *)notify_allocator, (void *)requirements, (void *)receive, (void *)no3, (void *)pause};
Part filter = {filter_table, 1}, pin = {pin_table, 1}, input = {input_table, 1}, pins = {pins_table, 1};

template <class T> static bool within(u32 limit, T done)
{
    for (u32 started = GetTickCount(); GetTickCount() - started < limit; Sleep(1)) {
        for (Message m; PeekMessageA(&m, nullptr, 0, 0, 1);) DispatchMessageA(&m);
        if (done()) return true;
    }
    return false;
}

extern "C" void __stdcall start()
{
    void *graph = nullptr, *control = nullptr, *events = nullptr, *position = nullptr, *sink = nullptr, *found = nullptr;
    main_thread = GetCurrentThreadId();
    CoInitialize(nullptr);
    CoCreateInstance(&FILTER_GRAPH, nullptr, 1, &GRAPH, &graph);
    if (!graph) ExitProcess(1);
    say("no filter", call(graph, 3, (void *)nullptr, L"x") == (HRESULT)0x80004003u);
    say("a filter that does not want to", call(graph, 3, &filter, L"other") < 0 && filter.references == 1);
    say("a filter", !call(graph, 3, &filter, L"mine") && joined == graph && filter.references == 2);
    say("by its name", !call(graph, 6, L"mine", &found) && found == &filter && filter.references == 3 && call(graph, 6, L"none", &found) < 0 && !found);
    release(&filter);
    say("the film opens", !call(graph, 13, L"film.avi", (void *)nullptr));
    say("the filter chose the format", connected && refused && width == 64 && height == 48 && bits == 24 && allocator && segments == 1);
    if (failures) ExitProcess(failures);
    MediaType type = {};
    connection_told = !call(connected, 7, &type) && same(type.sub, RGB24) && type.length == sizeof(VideoInfo) && ((VideoInfo *)type.bytes)->width == 64;
    CoTaskMemFree(type.bytes);
    void *back = nullptr;
    say("our pin tells what it is", connection_told && !call(connected, 6, &back) && back == &pin);
    release(&pin);
    Properties has = {};
    say("our buffers", !call(allocator, 4, &has) && has.count >= 3 && has.size >= 64 * 48 * 3);
    say("the interfaces", !call(graph, 0, &CONTROL, &control) && !call(graph, 0, &EVENTS, &events) && !call(graph, 0, &POSITION, &position) && !call(graph, 0, &EVENT_SINK, &sink));

    long code = 0, one = 0, two = 0;
    auto over = [&] { return !call(events, 8, &code, &one, &two, 0l) && code == 1; };
    say("nothing comes before it runs", !pictures);
    say("it runs", !call(control, 7) && runs == 1);
    say("it ends", within(5000, over) && within(1000, [] { return ends == 1; }));
    say_number("pictures: ", pictures);
    say("pictures came, on another thread, whole and in order", pictures > 5 && pictures <= 20 && other_thread && whole && in_order && jump_told);
    say("red, then blue, the right way up", was_red && was_blue && !red_again && upright);

    say("back to the start", !call(position, 8, 0.0) && flushes == 1 && segments == 2);
    say("red again", within(5000, [] { return red_again; }));
    say("it stops", !call(control, 9) && stops);
    call(sink, 3, 5l, 0, 0); // EC_REPAINT, which the graph keeps to itself
    call(sink, 3, 0x8001l, 7, 8);
    say("what the filter tells", !call(events, 8, &code, &one, &two, 0l) && code == 0x8001 && one == 7 && two == 8);
    say("the filter goes", !call(graph, 4, &filter) && !joined && !connected && filter.references == 1 && call(graph, 4, &filter) < 0);
    say("its buffers last as long as it has them", !call(allocator, 4, &has) && !call(allocator, 2));
    release(&input);
    say("its parts are given back", pin.references <= 2 && input.references <= 1);
    long left = 0;
    void *const objects[] = {control, events, position, sink, graph};
    for (void *object : objects) left = call(object, 2);
    say("everything is given back", left == 0);
    ExitProcess(failures);
}
