// A 32-bit Windows program that plays film.mpg the way games of around 2000 do: a DirectShow graph that draws in their window and posts
// a message when it is over. The film is red for 0.4 seconds, then blue, with a tone. Its exit code is the number of failures.
#include "report.h"

typedef long HRESULT;
typedef unsigned short u16;
struct Guid { u32 a; u16 b, c; unsigned char d[8]; };
struct Rect { int left, top, right, bottom; };
struct WindowClass { u32 style; void *proc; int extra, more; HANDLE instance, icon, cursor, brush; const char *menu, *name; };
typedef void **Object; // its first word is the table of methods
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API u16 __stdcall RegisterClassA(const WindowClass *);
API u32 __stdcall DefWindowProcA(HANDLE, u32, u32, u32);
API HANDLE __stdcall GetDC(HANDLE);
API int __stdcall ReleaseDC(HANDLE, HANDLE);
API u32 __stdcall GetPixel(HANDLE, int, int);
API u32 __stdcall DispatchMessageA(const Message *);
API int __stdcall PeekMessageA(Message *, HANDLE, u32, u32, u32);
API HRESULT __stdcall CoInitialize(void *);
API HRESULT __stdcall CoCreateInstance(const Guid *, void *, u32, const Guid *, void *);

#define QUARTZ(a) {a, 0x0ad4, 0x11ce, {0xb0, 0x3a, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70}}
static const Guid FILTER_GRAPH = {0xe436ebb3, 0x524f, 0x11ce, {0x9f, 0x53, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70}};
static const Guid GRAPH = QUARTZ(0x56a868a9), CONTROL = QUARTZ(0x56a868b1), POSITION = QUARTZ(0x56a868b2), AUDIO = QUARTZ(0x56a868b3), WINDOW = QUARTZ(0x56a868b4),
                  VIDEO = QUARTZ(0x56a868b5), EVENTS = QUARTZ(0x56a868c0);
static const Guid SEEKING = {0x36b73880, 0xc2c8, 0x11cf, {0x8b, 0x46, 0x00, 0x80, 0x5f, 0x6c, 0xef, 0x60}};

template <class... A> static HRESULT call(void *object, int method, A... a)
{
    return ((HRESULT(__stdcall *)(void *, A...))(*(Object *)object)[method])(object, a...);
}
static HANDLE window;
static u32 color_at(int x, int y)
{
    HANDLE dc = GetDC(window);
    u32 color = GetPixel(dc, x, y);
    ReleaseDC(window, dc);
    return color;
}
static bool red(u32 c) { return (c & 255) > 200 && (c >> 8 & 255) < 60 && (c >> 16) < 60; }
static bool blue(u32 c) { return (c & 255) < 60 && (c >> 8 & 255) < 60 && (c >> 16) > 200; }

extern "C" void __stdcall start()
{
    WindowClass kind = {0, (void *)DefWindowProcA, 0, 0, nullptr, nullptr, nullptr, nullptr, nullptr, "film"};
    RegisterClassA(&kind);
    window = CreateWindowExA(0, "film", "film", 0x90000000u, 0, 0, 200, 150, nullptr, nullptr, nullptr, nullptr);
    void *graph = nullptr, *control = nullptr, *events = nullptr, *view = nullptr, *seeking = nullptr, *position = nullptr, *video = nullptr, *audio = nullptr;
    CoInitialize(nullptr);
    say("the graph", CoCreateInstance(&FILTER_GRAPH, nullptr, 1, &GRAPH, &graph) == 0 && graph);
    if (!graph) ExitProcess(failures);
    say("a file that is not there", call(graph, 13, L"none.mpg", (void *)nullptr) < 0);
    say("a file that is no film", call(graph, 13, L"notes.txt", (void *)nullptr) < 0);
    say("the film opens", call(graph, 13, L".\\FILM.MPG", (void *)nullptr) == 0);
    say("the interfaces", !call(graph, 0, &CONTROL, &control) && !call(graph, 0, &EVENTS, &events) && !call(graph, 0, &WINDOW, &view) && !call(graph, 0, &SEEKING, &seeking)
        && !call(graph, 0, &POSITION, &position) && !call(graph, 0, &VIDEO, &video) && !call(graph, 0, &AUDIO, &audio));
    if (failures) ExitProcess(failures);

    long wide = 0, high = 0, code = 0, one = 0, two = 0, state = -1;
    long long units = 0;
    double seconds = 0;
    say("its size", !call(video, 34, &wide, &high) && wide == 64 && high == 48);
    say("its length", !call(seeking, 10, &units) && units > 6000000 && units < 9500000 && !call(position, 7, &seconds) && seconds * 1e7 > (double)units - 2 && seconds * 1e7 < (double)units + 2);
    say("its volume", !call(audio, 7, -600l) && !call(audio, 8, &one) && one == -600 && call(audio, 7, 1l) < 0);
    HANDLE owner = nullptr;
    say("its window", !call(view, 29, window) && !call(view, 9, 0x46000000l) && !call(view, 39, 20l, 10l, 100l, 80l) && !call(view, 30, &owner) && owner == window);
    say("nothing has happened yet", call(events, 8, &code, &one, &two, 0l) == (HRESULT)0x80004004u);
    say("who hears of the end", !call(events, 13, window, 0x40dl, 77l));
    say("it runs", !call(control, 7) && !call(control, 10, 0l, &state) && state == 2);

    bool was_red = false, was_blue = false, told = false;
    u32 started = GetTickCount();
    for (Message m; !told && GetTickCount() - started < 5000;) {
        if (PeekMessageA(&m, nullptr, 0, 0, 1)) {
            told = m.message == 0x40d && m.lparam == 77 && m.window == window;
            DispatchMessageA(&m);
        }
        u32 inside = color_at(60, 40);
        was_red |= red(inside) && !was_blue, was_blue |= blue(inside);
    }
    u32 took = GetTickCount() - started;
    say("red, then blue, inside its place", was_red && was_blue && !blue(color_at(10, 5)) && !blue(color_at(130, 40)));
    say("a message at the end, at the right time", told && took > 600 && took < 1500);
    say("the end is an event", !call(events, 8, &code, &one, &two, 0l) && code == 1 && !call(events, 12, code, one, two));
    say("and only once", call(events, 8, &code, &one, &two, 0l) < 0);
    say("it stands at the end", !call(position, 9, &seconds) && seconds > 0.6);

    say("back to the start", !call(position, 8, 0.0) && !call(position, 9, &seconds) && seconds < 0.05);
    say("waiting for the end", !call(events, 9, 5000l, &code) && code == 1);
    say("an end of the program's choice", !call(control, 9) && !call(position, 11, 0.3) && !call(position, 10, &seconds) && seconds > 0.29 && seconds < 0.31 && !call(position, 8, 0.1) && !call(control, 7));
    started = GetTickCount();
    say("is kept", !call(events, 9, 5000l, &code) && code == 1 && GetTickCount() - started < 450 && !call(position, 9, &seconds) && seconds > 0.29 && seconds < 0.31);
    say("it stops", !call(control, 9) && !call(control, 10, 0l, &state) && state == 0);
    say("what needs other filters is refused", call(graph, 7, (void *)nullptr, (void *)nullptr, (void *)nullptr) == (HRESULT)0x80004001u);
    long left = 0;
    void *const objects[] = {control, events, view, seeking, position, video, audio, graph};
    for (void *object : objects) left = call(object, 2);
    say("everything is given back", left == 0);
    ExitProcess(failures);
}
