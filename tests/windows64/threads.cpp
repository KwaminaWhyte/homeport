// A new thread's first turn, the windows of one that ends, and a picture packed as runs.
#include "report.h"

typedef long long i64;
typedef i64 (*Procedure)(HANDLE, u32, u64, i64);
struct ClassA { u32 size, style; Procedure procedure; int class_extra, window_extra; HANDLE module, icon, cursor, brush; const char *menu, *name; HANDLE small_icon; };
API HANDLE CreateThread(void *, u64, u32 (*)(void *), void *, u32, u32 *);
API u32 ResumeThread(HANDLE);
API u32 WaitForSingleObject(HANDLE, u32);
API int TerminateThread(HANDLE, u32);
API u16 RegisterClassExA(const ClassA *);
API HANDLE CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API HANDLE CreateDialogIndirectParamA(HANDLE, const void *, HANDLE, Procedure, i64);
API int DestroyWindow(HANDLE);
API int IsWindow(HANDLE);
API i64 DefWindowProcA(HANDLE, u32, u64, i64);
API i64 CallWindowProcA(Procedure, HANDLE, u32, u64, i64);
API i64 SetWindowLongPtrA(HANDLE, int, i64);
API HANDLE CreateCompatibleDC(HANDLE);
API HANDLE CreateDIBSection(HANDLE, const void *, u32, void **, HANDLE, u32);
API HANDLE SelectObject(HANDLE, HANDLE);
API int DeleteObject(HANDLE);
API int DeleteDC(HANDLE);
API int StretchDIBits(HANDLE, int, int, int, int, int, int, int, int, const void *, const void *, u32, u32);
enum : u32 { FOREVER = ~0u, SUSPENDED = 4 };
struct Section { u64 parts[5]; };
API void InitializeCriticalSection(Section *);
API void EnterCriticalSection(Section *);
API void LeaveCriticalSection(Section *);

static volatile int flag;
static u32 raise_flag(void *) { return flag = 1, 7; }
static bool begins_soon(HANDLE thread, bool resume)
{
    const bool kept = !flag && (!resume || ResumeThread(thread) == 1) && !flag;
    for (volatile int round = 0; round < 5000; ++round) {}
    const bool begun = flag == 1;
    return WaitForSingleObject(thread, FOREVER) == 0 && CloseHandle(thread) && kept && begun;
}
static void first_turns() // soon, and still after the thread that makes the new one could keep its handle
{
    say("a new thread begins soon", begins_soon(CreateThread(nullptr, 0, raise_flag, nullptr, 0, nullptr), false));
    flag = 0;
    HANDLE late = CreateThread(nullptr, 0, raise_flag, nullptr, SUSPENDED, nullptr);
    for (volatile int round = 0; round < 100000; ++round) {}
    say("and one that was held back, when it is let go", begins_soon(late, true));
}

static Section spin_lock;
static volatile int spin_lock_set;
static u32 lock_and_set(void *)
{
    EnterCriticalSection(&spin_lock);
    spin_lock_set = 1;
    LeaveCriticalSection(&spin_lock);
    return 0;
}
static void spinning_lock()
{
    InitializeCriticalSection(&spin_lock);
    spin_lock_set = 0;
    HANDLE t = CreateThread(nullptr, 0, lock_and_set, nullptr, 0, nullptr);
    for (;;) {
        EnterCriticalSection(&spin_lock);
        if (spin_lock_set) {
            LeaveCriticalSection(&spin_lock);
            break;
        }
        LeaveCriticalSection(&spin_lock);
    }
    WaitForSingleObject(t, FOREVER);
    CloseHandle(t);
    say("a lock taken again and again lets the next thread take it", spin_lock_set == 1);
}

static HANDLE frame, child, edit, form;
static int heard;
static i64 procedure(HANDLE window, u32 message, u64 w, i64 l) { return heard += window != frame, DefWindowProcA(window, message, w, l); }
static Procedure before;
static i64 in_front(HANDLE window, u32 message, u64 w, i64 l) { return ++heard, CallWindowProcA(before, window, message, w, l); }
static i64 dialog(HANDLE, u32, u64, i64) { return ++heard, 0; }
static u32 with_windows(void *stays)
{
    alignas(4) static const u16 shape[] = {0, 0x8000 /* WS_POPUP */, 0, 0, 0, 0, 0, 50, 50, 0, 0, 0};
    child = CreateWindowExA(0, "Kit64Short", "short", 0x10cf0000, 0, 0, 90, 60, frame, nullptr, nullptr, nullptr);
    edit = CreateWindowExA(0, "EDIT", "text", 0x50000000, 0, 0, 40, 20, child, nullptr, nullptr, nullptr);
    before = (Procedure)SetWindowLongPtrA(edit, -4 /* GWLP_WNDPROC */, (i64)in_front);
    form = CreateDialogIndirectParamA(nullptr, shape, nullptr, dialog, 0);
    const bool made = child && edit && form && heard;
    heard = made ? 0 : -1000;
    flag = 2;
    if (stays) Sleep(FOREVER);
    return 0;
}
static void windows()
{
    const ClassA kind = {sizeof kind, 0, procedure, 0, 0, nullptr, nullptr, nullptr, nullptr, nullptr, "Kit64Short", nullptr};
    RegisterClassExA(&kind);
    frame = CreateWindowExA(0, "Kit64Short", "stays", 0x10cf0000, 0, 0, 200, 160, nullptr, nullptr, nullptr, nullptr);
    HANDLE thread = CreateThread(nullptr, 0, with_windows, nullptr, 0, nullptr);
    WaitForSingleObject(thread, FOREVER);
    say("a thread takes its windows along", child && !IsWindow(child) && !IsWindow(edit) && !IsWindow(form) && !heard && IsWindow(frame));
    child = nullptr, flag = 0;
    thread = CreateThread(nullptr, 0, with_windows, &frame, 0, nullptr);
    while (flag != 2) Sleep(1);
    say("and has them until then", IsWindow(child) && IsWindow(edit) && IsWindow(form) && !heard);
    say("also when it is ended from outside", TerminateThread(thread, 3) && !IsWindow(child) && !IsWindow(edit) && !IsWindow(form) && !heard && IsWindow(frame));
    DestroyWindow(frame);
}

static void runs() // 4 bits a pixel, one run of two: red, then green
{
    static const u8 run[4] = {2, 0x12, 0, 1};
    static const struct { u32 size; int width, height; u16 planes, bits; u32 compression, bytes; int x, y; u32 used, important, colors[3]; }
        packed = {40, 2, 1, 1, 4, 2 /* BI_RLE4 */, sizeof run, 0, 0, 3, 0, {0, 0xff0000, 0x00ff00}};
    static const struct { u32 size; int width, height; u16 planes, bits; u32 rest[6]; } plain = {40, 8, -8, 1, 32, {}};
    u32 *pixels = nullptr;
    HANDLE dc = CreateCompatibleDC(nullptr), bitmap = CreateDIBSection(nullptr, &plain, 0, (void **)&pixels, nullptr, 0), old = SelectObject(dc, bitmap);
    say("StretchDIBits packed as runs", StretchDIBits(dc, 2, 4, 2, 1, 0, 0, 2, 1, run, &packed, 0, 0x00cc0020) == 1 && pixels &&
        (pixels[4 * 8 + 2] & 0xffffff) == 0xff0000 && (pixels[4 * 8 + 3] & 0xffffff) == 0x00ff00 && !(pixels[4 * 8 + 4] & 0xffffff));
    SelectObject(dc, old), DeleteObject(bitmap), DeleteDC(dc);
}

extern "C" void start()
{
    spinning_lock(), first_turns(), windows(), runs();
    ExitProcess(failures);
}
