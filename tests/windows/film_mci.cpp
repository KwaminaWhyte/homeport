// film.mpg through the Media Control Interface, as programs of the nineties play their films: in a child window of their own, told of the
// end by a message. It is red for 0.4 seconds, then blue, with a tone. For 32 and 64 bits.
#include "report.h"
#include "between_pictures.h"

using word = __SIZE_TYPE__;
struct Rect { int left, top, right, bottom; };
struct WindowClass { u32 style; void *proc; int extra, more; HANDLE instance, icon, cursor, brush; const char *menu, *name; };
struct Post { HANDLE window; u32 message; word wparam, lparam; u32 time; int x, y; };
#pragma pack(push, 1) // as Windows' own headers have them
struct Status { word window, result; u32 item, track; };
struct Set { word window; u32 format, audio, file_format, speed; };
struct Play { word window; u32 from, to; };
struct Where { word window; Rect rect; };
struct Open { word window; u32 device; const wchar_t *type, *element, *alias; };
struct Info { word window; wchar_t *text; u32 size; };
#pragma pack(pop)
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API unsigned short __stdcall RegisterClassA(const WindowClass *);
API word __stdcall DefWindowProcA(HANDLE, u32, word, word);
API HANDLE __stdcall GetDC(HANDLE);
API int __stdcall ReleaseDC(HANDLE, HANDLE);
API u32 __stdcall GetPixel(HANDLE, int, int);
API word __stdcall DispatchMessageA(const Post *);
API int __stdcall PeekMessageA(Post *, HANDLE, u32, u32, u32);
API HANDLE __stdcall GetParent(HANDLE);
API int __stdcall IsWindow(HANDLE);

template <class F> static F mm(const char *name) { return find<F>("winmm.dll", name); }
static HANDLE window;
static char answer[256];
static bool same(const char *a, const char *b) { while (*a && *a == *b) ++a, ++b; return *a == *b; }
static u32 mci(const char *command) { return mm<u32(__stdcall *)(const char *, char *, u32, HANDLE)>("mciSendStringA")(command, answer, sizeof answer, window); }
static bool says(const char *command, const char *expected)
{
    if (!mci(command) && same(answer, expected)) return true;
    OutputDebugStringA(command), OutputDebugStringA(": "), OutputDebugStringA(answer), OutputDebugStringA("\n");
    return false;
}
static u32 number(const char *text) { u32 value = 0; while (*text >= '0' && *text <= '9') value = value * 10 + (u32)(*text++ - '0'); return value; }
static u32 send(u32 device, u32 message, u32 flags, void *block) { return mm<u32(__stdcall *)(u32, u32, word, word)>("mciSendCommandW")(device, message, flags, (word)block); }
// "open film.mpg ... parent <number>": the number as a program prints it
static void with_number(char *out, const char *text, word value, const char *rest)
{
    char digits[24];
    int count = 0;
    while (*text) *out++ = *text++;
    do digits[count++] = (char)('0' + value % 10); while (value /= 10);
    while (count) *out++ = digits[--count];
    while (*rest) *out++ = *rest++;
    *out = 0;
}
static u32 color_at(HANDLE of, int x, int y)
{
    HANDLE dc = GetDC(of);
    u32 color = GetPixel(dc, x, y);
    ReleaseDC(of, dc);
    return color;
}
static bool red(u32 c) { return (c & 255) > 200 && (c >> 8 & 255) < 60 && (c >> 16 & 255) < 60; }
static bool blue(u32 c) { return (c & 255) < 60 && (c >> 8 & 255) < 60 && (c >> 16 & 255) > 200; }

static bool was_red, was_blue;
static u32 told; // the number of the notice
static u32 watch(HANDLE of, int x, int y, u32 longest) // until the notice; gives the milliseconds
{
    const u32 started = GetTickCount();
    was_red = was_blue = false, told = 0;
    for (Post m; !told && GetTickCount() - started < longest;) {
        if (PeekMessageA(&m, nullptr, 0, 0, 1)) {
            if (m.message == 0x3b9) told = (u32)m.wparam;
            DispatchMessageA(&m);
        }
        const u32 inside = color_at(of, x, y);
        was_red |= red(inside) && !was_blue, was_blue |= blue(inside);
        Sleep(1);
    }
    return GetTickCount() - started;
}

extern "C" void __stdcall start()
{
    WindowClass kind = {0, (void *)DefWindowProcA, 0, 0, nullptr, nullptr, nullptr, nullptr, nullptr, "film"};
    RegisterClassA(&kind);
    window = CreateWindowExA(0, "film", "film", 0x90000000u, 0, 0, 200, 150, nullptr, nullptr, nullptr, nullptr);
    char command[200];
    with_number(command, "open film.mpg type mpegvideo alias movie style child parent ", (word)window, " wait");
    say("it opens in a window of its own", !mci(command));
    if (failures) ExitProcess(failures);
    say("milliseconds at first", says("status movie time format", "milliseconds") && !mci("status movie length") && number(answer) > 600 && number(answer) < 950);
    say("its size", says("where movie source", "0 0 64 48") && says("where movie window", "0 0 64 48"));
    say("its rate", says("status movie nominal frame rate", "25000"));
    HANDLE own = nullptr;
    Status status = {0, 0, 0x4001, 0};
    const u32 device = mm<u32(__stdcall *)(const char *)>("mciGetDeviceIDA")("movie");
    say("the window's handle", !send(device, 0x814, 0x100, &status) && (own = (HANDLE)status.result) && own != window && IsWindow(own) && GetParent(own) == window);
    with_number(command, "", (word)own, "");
    say("and as text", says("status movie window handle", command));
    say("it is moved", !mci("put movie window at 20 10 128 96") && says("where movie window", "20 10 128 96"));

    say("it plays", !mci("play movie notify") && says("status movie mode", "playing"));
    u32 took = watch(own, 100, 70, 5000);
    say("red, then blue, all over it", was_red && was_blue);
    say("a notice at the end, at the right time", told == 1 && took > 600 && took < 1500 && says("status movie mode", "stopped"));

    Set set = {0, 3, 0, 0, 0};
    say("in frames", !send(device, 0x80d, 0x400, &set) && says("status movie time format", "frames"));
    status.item = 1;
    say("its length in frames", !send(device, 0x814, 0x100, &status) && status.result >= 18 && status.result <= 22);
    Play play = {(word)window, 0, 5};
    say("the first five", !send(device, 0x806, 1 | 4 | 8, &play)); // notify, from, to
    took = watch(own, 100, 70, 5000);
    say("only those", told == 1 && was_red && !was_blue && took > 120 && took < 700 && says("status movie position", "5"));
    say("a seek shows what is there", !mci("seek movie to 15") && says("status movie position", "15") && blue(color_at(own, 100, 70)));
    say("one step back", !mci("step movie by 3 reverse") && says("status movie position", "12"));
    say("again and again", !mci("play movie from 0 to 3 repeat notify"));
    took = watch(own, 100, 70, 700);
    say("without an end", !told && took >= 700 && says("status movie mode", "playing"));
    say("until it is stopped", !mci("stop movie") && watch(own, 100, 70, 200) < 200 && told == 4);
    say("faster", !mci("set movie speed 2000") && !mci("play movie from 0 notify") && (took = watch(own, 100, 70, 5000)) > 250 && took < 650 && told == 1);

    with_number(command, "window movie handle ", (word)window, "");
    say("in the program's window", !mci(command) && !mci("put movie destination at 100 100 64 48") && !mci("seek movie to 2") && red(color_at(window, 130, 120)));
    wchar_t text[64] = {};
    Info info = {0, text, 64};
    say("wide answers", !send(device, 0x80a, 0x200, &info) && text[0] == L'f' && text[7] == L'g' && !text[8]);
    say("it closes, and its window too", !mci("close movie") && !IsWindow(own) && mci("status movie mode"));
    Open open = {0, 0, nullptr, L"FILM.MPG", L"second"};
    say("a wide name", !send(0, 0x803, 0x200 | 0x400, &open) && open.device && !mci("close second"));
    ExitProcess(failures);
}
