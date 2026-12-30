// The 64-bit game that run.sh makes an app from: a window with coloured boxes, a level read from a file, a DLL that it needs
// from the start (tests/windows64/module_one.cpp), a save file with the number of times it was started, and a setup program that it asks
// for a number in the registry (small_setup.cpp).
#include "module.h"

typedef long long i64;
typedef i64 (*Procedure)(HANDLE, u32, u64, i64);
struct Class { u32 size, style; Procedure procedure; int class_extra, window_extra; HANDLE module, icon, cursor, brush; const char *menu, *name; HANDLE small_icon; };
struct Message { HANDLE window; u32 message; u64 wparam; i64 lparam; u32 time; int x, y; };
struct Rect { int left, top, right, bottom; };
struct Paint { HANDLE dc; int erase; Rect rect; int restore, update; u8 reserved[32]; };
API HANDLE CreateFileA(const char *, u32, u32, void *, u32, u32, HANDLE);
API int ReadFile(HANDLE, void *, u32, u32 *, void *);
API int WriteFile(HANDLE, const void *, u32, u32 *, void *);
struct Started { HANDLE process, thread; u32 process_id, thread_id; };
API int CreateProcessA(const char *, char *, void *, void *, int, u32, void *, const char *, void *, Started *);
API u32 WaitForSingleObject(HANDLE, u32);
API int GetExitCodeProcess(HANDLE, u32 *);
API u16 RegisterClassExA(const Class *);
API HANDLE CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API i64 DefWindowProcA(HANDLE, u32, u64, i64);
API int GetMessageA(Message *, HANDLE, u32, u32);
API i64 DispatchMessageA(const Message *);
API void PostQuitMessage(int);
API HANDLE BeginPaint(HANDLE, Paint *);
API int EndPaint(HANDLE, const Paint *);
API HANDLE CreateSolidBrush(u32);
API int DeleteObject(HANDLE);
API int FillRect(HANDLE, const Rect *, HANDLE);

static int boxes;
static i64 procedure(HANDLE window, u32 message, u64 w, i64 l)
{
    if (message == 2) return PostQuitMessage(0), 0; // WM_DESTROY
    if (message != 15) return DefWindowProcA(window, message, w, l);
    Paint paint;
    HANDLE dc = BeginPaint(window, &paint);
    for (int i = 0; i < boxes; ++i) {
        const Rect box = {20 + i * 40, 20 + i * 20, 80 + i * 40, 200};
        HANDLE brush = CreateSolidBrush(0x2040ffu << i % 4 * 2 & 0xffffff);
        FillRect(dc, &box, brush);
        DeleteObject(brush);
    }
    EndPaint(window, &paint);
    return 0;
}

static u32 file(const char *name, u8 *data, u32 size, bool write)
{
    HANDLE f = CreateFileA(name, write ? 0x40000000 : 0x80000000, 1, nullptr, write ? 2 : 3, 0x80, nullptr);
    u32 done = 0;
    if (f == (HANDLE)-1) return 0;
    if (write) WriteFile(f, data, size, &done, nullptr);
    else ReadFile(f, data, size, &done, nullptr);
    CloseHandle(f);
    return done;
}

static int twice(int value, void *) { return value * 2; }
extern "C" void start()
{
    u8 level[8] = {}, starts[1] = {'0'};
    say("the level is there", file("data\\level.txt", level, sizeof level, false) > 0);
    boxes = level[0] - '0';
    say("its DLL answers", module_calls(twice, nullptr, 3) == 12 && module_value == 42 && module_events() == 1);
    file("save.dat", starts, 1, false);
    ++starts[0];
    say("the game is saved", file("save.dat", starts, 1, true) == 1);
    say_number("starts ", starts[0] - '0');
    char command[] = "setup\\Setup.exe -asked";
    u64 startup[13] = {104}; // STARTUPINFO
    Started setup;
    u32 answer = 0;
    say("its setup answers", CreateProcessA(nullptr, command, nullptr, nullptr, 0, 0, nullptr, nullptr, startup, &setup) &&
        !WaitForSingleObject(setup.process, 0xffffffff) && GetExitCodeProcess(setup.process, &answer) && answer >= 100);
    say_number("number ", answer - 100);
    Class kind = {sizeof kind, 0, procedure, 0, 0, GetModuleHandleA(nullptr), nullptr, nullptr, nullptr, nullptr, "wide game", nullptr};
    say("a window opens", RegisterClassExA(&kind) && CreateWindowExA(0, "wide game", "Wide", 0x10cf0000, 0, 0, 400, 300, nullptr, nullptr, kind.module, nullptr));
    Message message;
    while (GetMessageA(&message, nullptr, 0, 0) > 0) DispatchMessageA(&message);
    ExitProcess(failures);
}
