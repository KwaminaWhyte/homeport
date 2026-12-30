// Windows from a 64-bit program: its procedures, what they are called with, timers, dialogs, hooks and drawing.
#include "report.h"

typedef long long i64;
typedef i64 (*Procedure)(HANDLE, u32, u64, i64);
struct ClassA { u32 size, style; Procedure procedure; int class_extra, window_extra; HANDLE module, icon, cursor, brush; const char *menu, *name; HANDLE small_icon; };
struct ClassW { u32 style; Procedure procedure; int class_extra, window_extra; HANDLE module, icon, cursor, brush; const wchar_t *menu, *name; };
struct Create { void *parameter; HANDLE module, menu, parent; int cy, cx, y, x, style; const char *name, *kind; u32 more; };
struct Message { HANDLE window; u32 message; u64 wparam; i64 lparam; u32 time; int x, y; };
struct Rect { int left, top, right, bottom; };
struct Paint { HANDLE dc; int erase; Rect rect; int restore, update; u8 reserved[32]; };
struct Monitor { u32 size; Rect whole, work; u32 flags; wchar_t name[32]; };
struct BitmapInfo { u32 size; int width, height; u16 planes, bits; u32 compression, bytes; int x, y; u32 used, important, masks[3]; };
static_assert(sizeof(ClassA) == 80 && sizeof(ClassW) == 72 && sizeof(Create) == 80 && sizeof(Message) == 48 && sizeof(Paint) == 72);

API u16 RegisterClassExA(const ClassA *);
API u16 RegisterClassW(const ClassW *);
API int GetClassInfoExA(HANDLE, const char *, ClassA *);
API HANDLE CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API HANDLE CreateWindowExW(u32, const wchar_t *, const wchar_t *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API int DestroyWindow(HANDLE);
API i64 DefWindowProcA(HANDLE, u32, u64, i64);
API i64 DefWindowProcW(HANDLE, u32, u64, i64);
API i64 CallWindowProcA(Procedure, HANDLE, u32, u64, i64);
API i64 CallWindowProcW(Procedure, HANDLE, u32, u64, i64);
API i64 SendMessageA(HANDLE, u32, u64, i64);
API int PostMessageA(HANDLE, u32, u64, i64);
API int GetMessageA(Message *, HANDLE, u32, u32);
API int PeekMessageA(Message *, HANDLE, u32, u32, u32);
API int TranslateMessage(const Message *);
API i64 DispatchMessageA(const Message *);
API i64 GetWindowLongPtrA(HANDLE, int);
API i64 SetWindowLongPtrA(HANDLE, int, i64);
API int GetWindowTextA(HANDLE, char *, int);
API int GetWindowTextW(HANDLE, wchar_t *, int);
API int SetWindowTextA(HANDLE, const char *);
API int SetWindowTextW(HANDLE, const wchar_t *);
API int IsWindowUnicode(HANDLE);
API i64 SendMessageW(HANDLE, u32, u64, i64);
API int PostMessageW(HANDLE, u32, u64, i64);
API int PeekMessageW(Message *, HANDLE, u32, u32, u32);
API i64 DispatchMessageW(const Message *);
API HANDLE SetWindowsHookExW(int, i64 (*)(int, u64, i64), HANDLE, u32);
API u64 SetTimer(HANDLE, u64, u32, void (*)(HANDLE, u32, u64, u32));
API int KillTimer(HANDLE, u64);
API HANDLE BeginPaint(HANDLE, Paint *);
API int EndPaint(HANDLE, const Paint *);
API HANDLE GetDC(HANDLE);
API int ReleaseDC(HANDLE, HANDLE);
API int FillRect(HANDLE, const Rect *, HANDLE);
API int InvalidateRect(HANDLE, const Rect *, int);
API int UpdateWindow(HANDLE);
API int ShowWindow(HANDLE, int);
API int GetClientRect(HANDLE, Rect *);
API i64 DialogBoxIndirectParamA(HANDLE, const void *, HANDLE, Procedure, i64);
API int EndDialog(HANDLE, i64);
API HANDLE GetDlgItem(HANDLE, int);
API HANDLE SetWindowsHookExA(int, i64 (*)(int, u64, i64), HANDLE, u32);
API int UnhookWindowsHookEx(HANDLE);
API i64 CallNextHookEx(HANDLE, int, u64, i64);
API int EnumDisplayMonitors(HANDLE, const Rect *, int (*)(HANDLE, HANDLE, Rect *, i64), i64);
API int GetMonitorInfoW(HANDLE, Monitor *);
API int SetPropA(HANDLE, const char *, HANDLE);
API HANDLE GetPropA(HANDLE, const char *);
API HANDLE RemovePropA(HANDLE, const char *);
API int wsprintfA(char *, const char *, ...);
API int wsprintfW(wchar_t *, const wchar_t *, ...);
API u32 GetCurrentThreadId();
API HANDLE CreateCompatibleDC(HANDLE);
API HANDLE CreateDIBSection(HANDLE, const BitmapInfo *, u32, void **, HANDLE, u32);
API HANDLE CreateSolidBrush(u32);
API int DeleteDC(HANDLE);
API int DeleteObject(HANDLE);
API HANDLE SelectObject(HANDLE, HANDLE);
API u32 GetPixel(HANDLE, int, int);
API int BitBlt(HANDLE, int, int, int, int, HANDLE, int, int, u32);

enum { WM_CREATE = 1, WM_DESTROY = 2, WM_PAINT = 15, WM_NCCREATE = 0x81, WM_INITDIALOG = 0x110, WM_COMMAND = 0x111, WM_TIMER = 0x113, WM_USER = 0x400 };
enum { USERDATA = -21, WNDPROC = -4, MODULE = -6, ID = -12, MSGRESULT = 0, DLGPROC = 8, DLGUSER = 16 };
static const u64 LARGE = 0x1122334455667788ull;

template <class T> static bool same(const T *a, const T *b)
{
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
}

struct State { HANDLE module; int created, painted, timers; u64 got_w, got_l; };
static State state;
static i64 procedure(HANDLE window, u32 message, u64 w, i64 l)
{
    if (message == WM_NCCREATE) {
        const Create *create = (const Create *)l;
        SetWindowLongPtrA(window, USERDATA, (i64)create->parameter);
        if (create->module == GetModuleHandleA(nullptr) && same(create->name, "A window")) ++state.created;
    }
    State *mine = (State *)GetWindowLongPtrA(window, USERDATA);
    switch (message) {
    case WM_CREATE: mine->created += ((const Create *)l)->module == GetModuleHandleA(nullptr); return 0;
    case WM_USER: mine->got_w = w, mine->got_l = (u64)l; return (i64)LARGE;
    case WM_TIMER: if (w == 7) ++mine->timers; return 0;
    case WM_PAINT: {
        Paint paint;
        HANDLE dc = BeginPaint(window, &paint), red = CreateSolidBrush(0x0000ff);
        const Rect box = {10, 10, 30, 30};
        FillRect(dc, &box, red);
        DeleteObject(red);
        EndPaint(window, &paint);
        ++mine->painted;
        return 0;
    }
    }
    return DefWindowProcA(window, message, w, l);
}
static Procedure before;
static int seen_first;
static i64 in_front(HANDLE window, u32 message, u64 w, i64 l)
{
    if (message == WM_USER) ++seen_first;
    return CallWindowProcA(before, window, message, w, l);
}
static int procedure_timers;
static void timer(HANDLE, u32 message, u64 id, u32) { procedure_timers += message == WM_TIMER && id == 9; }

static void run_messages(u32 milliseconds)
{
    Message m;
    for (const u32 start = GetTickCount(); GetTickCount() - start < milliseconds; Sleep(1))
        while (PeekMessageA(&m, nullptr, 0, 0, 1)) TranslateMessage(&m), DispatchMessageA(&m);
}

static void windows(HANDLE module)
{
    const ClassA kind = {sizeof kind, 3, procedure, 0, 16, module, nullptr, nullptr, nullptr, nullptr, "Kit64Window", nullptr};
    state.module = module;
    say("a class can be registered", RegisterClassExA(&kind) != 0);
    ClassA found = {sizeof found};
    say("GetClassInfoEx gives the program's own procedure and module", GetClassInfoExA(module, "kit64window", &found) && found.procedure == procedure &&
        found.module == module && found.window_extra == 16);
    HANDLE window = CreateWindowExA(0, "Kit64Window", "A window", 0x10cf0000, 20, 20, 200, 160, nullptr, nullptr, module, &state);
    say("the window gets its parameter and its module as it is made", window && state.created == 2);
    say("SendMessage carries 64 bits both ways", (u64)SendMessageA(window, WM_USER, LARGE, ~(i64)LARGE) == LARGE && state.got_w == LARGE && state.got_l == ~LARGE);
    say("the window's procedure has its own address", GetWindowLongPtrA(window, WNDPROC) == (i64)procedure);
    say("and the window's module too", GetWindowLongPtrA(window, MODULE) == (i64)module);
    SetWindowLongPtrA(window, 8, (i64)LARGE);
    say("a window keeps 64 bits in its own bytes", GetWindowLongPtrA(window, 8) == (i64)LARGE && GetWindowLongPtrA(window, 0) == 0);
    before = (Procedure)SetWindowLongPtrA(window, WNDPROC, (i64)in_front);
    say("SetWindowLongPtr gives back the procedure before", before == procedure);
    say("a procedure in front of another sees its messages", (u64)SendMessageA(window, WM_USER, 1, 2) == LARGE && seen_first == 1 && state.got_w == 1 && state.got_l == 2);
    say("and can be taken out again", SetWindowLongPtrA(window, WNDPROC, (i64)before) == (i64)in_front);
    say("which the next message shows", SendMessageA(window, WM_USER, 3, 4) && seen_first == 1 && state.got_w == 3);
    say("a property holds a pointer", SetPropA(window, "Mine", (HANDLE)LARGE) && GetPropA(window, "mine") == (HANDLE)LARGE && RemovePropA(window, "MINE") == (HANDLE)LARGE &&
        !GetPropA(window, "Mine"));

    // Windows' own classes.
    HANDLE edit = CreateWindowExA(0, "EDIT", "abc", 0x50000000, 100, 0, 80, 20, window, (HANDLE)33, module, nullptr);
    char text[64] = "";
    say("a control has its text and number", edit && GetWindowTextA(edit, text, 64) == 3 && same(text, "abc") && GetWindowLongPtrA(edit, ID) == 33 && GetDlgItem(window, 33) == edit);
    Procedure of_windows = (Procedure)GetWindowLongPtrA(edit, WNDPROC);
    static const char longer[] = "from the program";
    say("a control's procedure can be called directly", of_windows && of_windows(edit, 0x0c /* WM_SETTEXT */, 0, (i64)longer) && GetWindowTextA(edit, text, 64) == 16 && same(text, longer));
    before = of_windows;
    say("and be stood in front of", SetWindowLongPtrA(edit, WNDPROC, (i64)in_front) == (i64)of_windows && SendMessageA(edit, 0x0e /* WM_GETTEXTLENGTH */, 0, 0) == 16);
    SetWindowLongPtrA(edit, WNDPROC, (i64)of_windows);

    // Timers, and painting while messages run.
    SetTimer(window, 7, 10, nullptr);
    SetTimer(window, 9, 15, timer);
    ShowWindow(window, 5);
    InvalidateRect(window, nullptr, 1);
    run_messages(200);
    say("a timer sends messages", state.timers >= 3);
    say("a timer calls the program", procedure_timers >= 3);
    KillTimer(window, 7), KillTimer(window, 9);
    HANDLE dc = GetDC(window);
    say("the program paints", state.painted && GetPixel(dc, 15, 15) == 0x0000ff && GetPixel(dc, 40, 40) != 0x0000ff);
    ReleaseDC(window, dc);
    DestroyWindow(window);
}

struct CreateW { void *parameter; HANDLE module, menu, parent; int cy, cx, y, x, style; const wchar_t *name, *kind; u32 more; };
static const wchar_t TITLE[] = L"Wide t\u00e9xt \u4e2d"; // the last letter is in no Western code page
static int wide_seen, wide_letters;
static bool as_given;
static i64 wide_procedure(HANDLE window, u32 message, u64 w, i64 l)
{
    const CreateW *create = (const CreateW *)l;
    if (message == WM_NCCREATE || message == WM_CREATE) wide_seen += same(create->name, TITLE) && same(create->kind, L"Kit64Wide") && create->cx == 50;
    if (message == 0x0c /* WM_SETTEXT */) as_given = same((const wchar_t *)l, L"given \u4e2d") || same((const wchar_t *)l, L"from \u00e9 8 bits");
    if (message == 0x102 /* WM_CHAR */) wide_letters += w == 0x20ac;
    if (message == WM_USER) return ((wchar_t *)l)[0] = 0x4e2d, 1;
    return DefWindowProcW(window, message, w, l);
}
static Procedure behind;
static int narrow_seen;
static i64 narrow_in_front(HANDLE window, u32 message, u64 w, i64 l) // one with 8-bit text before the wide one
{
    if (message == 0x0c) narrow_seen += same((const char *)l, "from \xe9 8 bits");
    return CallWindowProcA(behind, window, message, w, l);
}
static int wide_hook_seen;
static HANDLE narrow_hook;
static i64 old_hook(int code, u64, i64 l)
{
    if (code == 3) wide_hook_seen += same((*(const Create *const *)l)->kind, "Kit64Wide");
    return 0;
}
static i64 wide_hook(int code, u64 w, i64 l)
{
    if (code == 3) wide_hook_seen += same((*(const CreateW *const *)l)->name, TITLE);
    return CallNextHookEx(narrow_hook, code, w, l);
}
static void wide_messages(HANDLE module)
{
    HANDLE window = CreateWindowExW(0, L"Kit64Wide", TITLE, 0xcf0000, 0, 0, 50, 50, nullptr, nullptr, module, nullptr);
    say("a wide window sees its wide name and class as it is made", window && wide_seen == 2);
    say("and is a wide one", IsWindowUnicode(window));
    say("wide text comes as it was given", SetWindowTextW(window, L"given \u4e2d") && as_given);
    say("narrow text comes wide", SetWindowTextA(window, "from \xe9 8 bits") && as_given);
    wchar_t text[32] = L"";
    say("wide text can be asked for", SendMessageW(window, 0x0d /* WM_GETTEXT */, 32, (i64)text) == 13 && same<wchar_t>(text, L"from \u00e9 8 bits"));
    char plain[8] = "";
    say("and narrow, cut to its place", SendMessageA(window, 0x0d, 8, (i64)plain) == 7 && same(plain, "from \xe9 "));
    say("a message of the program's own is left alone", SendMessageW(window, WM_USER, 0, (i64)text) == 1 && text[0] == 0x4e2d);
    behind = (Procedure)SetWindowLongPtrA(window, WNDPROC, (i64)narrow_in_front);
    say("a narrow procedure in front makes it a narrow one", behind == wide_procedure && !IsWindowUnicode(window));
    as_given = false;
    say("both get their own kind", SetWindowTextW(window, L"from \u00e9 8 bits") && narrow_seen == 1 && as_given);
    say("also when text is asked for", GetWindowTextW(window, text, 32) == 13 && same<wchar_t>(text, L"from \u00e9 8 bits"));
    SetWindowLongPtrA(window, WNDPROC, (i64)behind);
    say("the wide one is wide again", IsWindowUnicode(window));
    PostMessageW(window, 0x102, 0x20ac, 1); // the euro sign: 0x80 in the Western code page
    Message m = {};
    while (PeekMessageW(&m, window, 0, 0, 1) && m.message != 0x102) {}
    DispatchMessageW(&m);
    say("a letter goes through the queue", m.wparam == 0x20ac && wide_letters == 1);

    // Windows' own controls.
    HANDLE edit = CreateWindowExW(0, L"EDIT", L"t\u00e9xt", 0x50000004 /* several lines */, 0, 0, 40, 20, window, (HANDLE)3, module, nullptr);
    say("a control gives its text wide", edit && !IsWindowUnicode(edit) && SendMessageW(edit, 0x0d, 32, (i64)text) == 4 && same<wchar_t>(text, L"t\u00e9xt"));
    text[0] = 31, text[4] = 7;
    say("and a line of it", SendMessageW(edit, 0xc4 /* EM_GETLINE */, 0, (i64)text) == 4 && text[1] == 0xe9 && text[4] == 7);
    HANDLE list = CreateWindowExW(0, L"LISTBOX", nullptr, 0x50000000, 0, 0, 40, 40, window, (HANDLE)4, module, nullptr);
    say("a list takes and gives wide text", SendMessageW(list, 0x180, 0, (i64)L"\u00e9ins") == 0 && SendMessageW(list, 0x189, 0, (i64)text) == 4 && same<wchar_t>(text, L"\u00e9ins"));
    say("and finds it", SendMessageW(list, 0x18f, (u64)-1, (i64)L"\u00e9in") == 0 && SendMessageW(list, 0x18f, (u64)-1, (i64)L"zwei") == -1);
    DestroyWindow(window);

    narrow_hook = SetWindowsHookExA(5, old_hook, nullptr, GetCurrentThreadId());
    HANDLE hook = SetWindowsHookExW(5, wide_hook, nullptr, GetCurrentThreadId());
    DestroyWindow(CreateWindowExW(0, L"Kit64Wide", TITLE, 0, 0, 0, 50, 50, nullptr, nullptr, module, nullptr));
    say("hooks get the names in their own kind", wide_hook_seen == 2 && UnhookWindowsHookEx(hook) && UnhookWindowsHookEx(narrow_hook));
}
// The program names Windows' own wide procedure in place of calling it, as SDL does at the end of its own.
static i64 ends_in_windows(HANDLE window, u32 message, u64 w, i64 l) { return CallWindowProcW(DefWindowProcW, window, message, w, l); }
static void wide_by_address(HANDLE module)
{
    const struct { Procedure procedure; const wchar_t *name; const char *made, *set, *kept; } all[] = {
        {ends_in_windows, L"Kit64Ends", "a title goes through CallWindowProc to DefWindowProcW", "also a new one", "and that window is a wide one"},
        {DefWindowProcW, L"Kit64Bare", "a class can have DefWindowProcW itself", "its title can be set", "and the program finds DefWindowProcW there"}};
    for (const auto &one : all) {
        const ClassW kind = {0, one.procedure, 0, 0, module, nullptr, nullptr, nullptr, nullptr, one.name};
        RegisterClassW(&kind);
        HANDLE window = CreateWindowExW(0, one.name, L"Fact t\u00e9xt 3", 0xcf0000, 0, 0, 50, 50, nullptr, nullptr, module, nullptr);
        wchar_t text[32] = L"";
        char plain[32] = "";
        say(one.made, window && GetWindowTextW(window, text, 32) == 11 && same<wchar_t>(text, L"Fact t\u00e9xt 3"));
        say(one.set, SetWindowTextW(window, L"Title 2.1.23") && SendMessageA(window, 0x0d, 32, (i64)plain) == 12 && same(plain, "Title 2.1.23"));
        say(one.kept, IsWindowUnicode(window) && (Procedure)GetWindowLongPtrA(window, WNDPROC) == one.procedure);
        DestroyWindow(window);
    }
}
static void wide(HANDLE module)
{
    wide_by_address(module);
    const ClassW kind = {0, wide_procedure, 0, 0, module, nullptr, nullptr, nullptr, nullptr, L"Kit64Wide"};
    RegisterClassW(&kind);
    HANDLE window = CreateWindowExW(0, L"Kit64Wide", L"Wide t\u00e9xt", 0xcf0000, 0, 0, 50, 50, nullptr, nullptr, module, nullptr);
    wchar_t text[32] = L"";
    say("a window with wide text", window && GetWindowTextW(window, text, 32) == 9 && same<wchar_t>(text, L"Wide t\u00e9xt"));
    DestroyWindow(window);
    wide_seen = 0;
    wide_messages(module);
}

static u64 dialog_parameter;
static i64 dialog(HANDLE window, u32 message, u64 w, i64 l)
{
    if (message == WM_INITDIALOG) {
        dialog_parameter = (u64)l;
        SetWindowLongPtrA(window, DLGUSER, l);
        const bool own = GetWindowLongPtrA(window, DLGPROC) == (i64)dialog;
        PostMessageA(window, WM_COMMAND, own ? 5 : 6, 0);
        return 1;
    }
    if (message == WM_USER) return SetWindowLongPtrA(window, MSGRESULT, (i64)LARGE), 1;
    if (message == WM_COMMAND && w == 5) {
        const bool kept = GetWindowLongPtrA(window, DLGUSER) == (i64)LARGE, answered = SendMessageA(window, WM_USER, 0, 0) == (i64)LARGE;
        return EndDialog(window, kept && answered ? 0x5566 : 1);
    }
    if (message == WM_COMMAND && w == 6) return EndDialog(window, 2);
    return 0;
}
static void dialogs(HANDLE module)
{
    alignas(4) static const u16 form[] = {0, 0x80c8, 0, 0, 0, 0, 0, 100, 50, 0, 0, 'D', 'i', 'a', 0}; // style, more, controls, place, menu, class, title
    say("a dialog runs, keeps its values and ends", DialogBoxIndirectParamA(module, form, nullptr, dialog, (i64)LARGE) == 0x5566 && dialog_parameter == LARGE);
}

static HANDLE hook_1, hook_2;
static int calls_1, calls_2;
static i64 first_hook(int code, u64 w, i64 l) { return calls_1 += ((const Message *)l)->message == WM_USER + 5, CallNextHookEx(hook_1, code, w, l); }
static i64 second_hook(int code, u64 w, i64 l)
{
    Message *m = (Message *)l;
    if (m->message == WM_USER + 5) ++calls_2, m->wparam = LARGE;
    return CallNextHookEx(hook_2, code, w, l);
}
static HANDLE made_seen;
static i64 made_hook(int code, u64 w, i64 l)
{
    if (code == 3 && (*(const Create *const *)l)->module == GetModuleHandleA(nullptr)) made_seen = (HANDLE)w;
    return 0;
}
static void hooks(HANDLE module)
{
    HANDLE window = CreateWindowExA(0, "Kit64Window", "A window", 0, 0, 0, 10, 10, nullptr, nullptr, module, &state);
    hook_1 = SetWindowsHookExA(3 /* WH_GETMESSAGE */, first_hook, nullptr, GetCurrentThreadId());
    hook_2 = SetWindowsHookExA(3, second_hook, nullptr, GetCurrentThreadId());
    PostMessageA(window, WM_USER + 5, 1, 2);
    Message m = {};
    while (PeekMessageA(&m, window, 0, 0, 1) && m.message != WM_USER + 5) {}
    say("the newest hook changes a message and calls the one before it", m.wparam == LARGE && calls_1 == 1 && calls_2 == 1);
    say("hooks can be taken out", UnhookWindowsHookEx(hook_2) && UnhookWindowsHookEx(hook_1));
    PostMessageA(window, WM_USER + 5, 1, 2);
    while (PeekMessageA(&m, window, 0, 0, 1) && m.message != WM_USER + 5) {}
    say("and are not called after that", m.wparam == 1 && calls_1 == 1 && calls_2 == 1);
    HANDLE hook = SetWindowsHookExA(5 /* WH_CBT */, made_hook, nullptr, GetCurrentThreadId());
    HANDLE other = CreateWindowExA(0, "Kit64Window", "A window", 0, 0, 0, 10, 10, nullptr, nullptr, module, &state);
    say("a hook sees windows being made", other && made_seen == other && UnhookWindowsHookEx(hook));
    DestroyWindow(other), DestroyWindow(window);
}

static void drawing()
{
    const BitmapInfo info = {40, 32, -16, 1, 32};
    u32 *pixels = nullptr;
    HANDLE memory = CreateCompatibleDC(nullptr), bitmap = CreateDIBSection(memory, &info, 0, (void **)&pixels, nullptr, 0);
    HANDLE old = SelectObject(memory, bitmap), green = CreateSolidBrush(0x00ff00);
    const Rect box = {4, 4, 12, 12};
    FillRect(memory, &box, green);
    say("the program sees what it draws in memory", pixels && (pixels[5 * 32 + 5] & 0xffffff) == 0x00ff00 && !(pixels[0] & 0xffffff));
    pixels[31] = 0x123456; // red in the third byte
    say("and draws there itself", GetPixel(memory, 31, 0) == 0x563412);
    BitBlt(memory, 20, 4, 8, 8, memory, 4, 4, 0xcc0020);
    say("nine arguments and a copy", (pixels[4 * 32 + 27] & 0xffffff) == 0x00ff00 && !(pixels[4 * 32 + 28] & 0xffffff));
    SelectObject(memory, old);
    DeleteObject(green), DeleteObject(bitmap), DeleteDC(memory);
}

#define MSIMG_API(type) API type
#include "../windows/blending.h"
static void blending()
{
    const BitmapInfo info = {40, 40, -40, 1, 32};
    u32 *pixels[2] = {};
    HANDLE dcs[2], bitmaps[2], old[2];
    for (int i = 0; i < 2; ++i) {
        dcs[i] = CreateCompatibleDC(nullptr), bitmaps[i] = CreateDIBSection(nullptr, &info, 0, (void **)&pixels[i], nullptr, 0);
        old[i] = SelectObject(dcs[i], bitmaps[i]);
    }
    check_blending(dcs[0], pixels[0], dcs[1], pixels[1]);
    for (int i = 0; i < 2; ++i) SelectObject(dcs[i], old[i]), DeleteObject(bitmaps[i]), DeleteDC(dcs[i]);
}

static int monitor(HANDLE screen, HANDLE, Rect *rect, i64 data)
{
    Monitor info = {sizeof info};
    if (GetMonitorInfoW(screen, &info) && info.whole.right == rect->right && info.flags == 1 && info.name[0] == '\\') ++*(int *)data;
    return 1;
}
static void others()
{
    int screens = 0;
    EnumDisplayMonitors(nullptr, nullptr, monitor, (i64)&screens);
    say("each screen is told to the program", screens >= 1);
    char text[128];
    const int made = wsprintfA(text, "%s %d %05u %-4x| %c %S %I64x %p", "text", -5, 42u, 0xabu, 'z', L"wide", LARGE, (void *)0x1234);
    say("wsprintf", same(text, "text -5 00042 ab  | z wide 1122334455667788 0000000000001234") && made == 60);
    wchar_t broad[64];
    wsprintfW(broad, L"%s %hs %lu", L"wide", "small", 7u);
    say("and its wide form", same<wchar_t>(broad, L"wide small 7"));
}

struct Brush { u32 style, color; u64 hatch; };
struct IconInfo { int icon; u32 x, y; HANDLE mask, color; };
API HANDLE GetWindow(HANDLE, u32);
API HANDLE GetAncestor(HANDLE, u32);
API int IsChild(HANDLE, HANDLE);
API int IsZoomed(HANDLE);
API u32 GetWindowThreadProcessId(HANDLE, u32 *);
API int RedrawWindow(HANDLE, const Rect *, HANDLE, u32);
API HANDLE CreateBrushIndirect(const Brush *);
API HANDLE CreatePatternBrush(HANDLE);
API HANDLE CreateIconIndirect(const IconInfo *);
API int GetIconInfo(HANDLE, IconInfo *);
API int DestroyIcon(HANDLE);
// What the kit knows of windows and drawing, a 64-bit program gets too.
static void as_the_kit(HANDLE module)
{
    HANDLE parent = CreateWindowExA(0, "Kit64Window", "A window", 0x11cf0000 /* and maximized */, 0, 0, 100, 100, nullptr, nullptr, module, &state);
    HANDLE one = CreateWindowExA(0, "STATIC", "one", 0x50000000, 0, 0, 10, 10, parent, (HANDLE)1, module, nullptr);
    HANDLE two = CreateWindowExA(0, "STATIC", "two", 0x50000000, 10, 0, 10, 10, parent, (HANDLE)2, module, nullptr);
    say("the windows inside a window", GetWindow(parent, 5) == one && GetWindow(one, 2) == two && !GetWindow(two, 2) && GetWindow(two, 0) == one);
    say("and around them", IsChild(parent, two) && !IsChild(one, two) && GetAncestor(two, 1) == parent && GetAncestor(two, 2) == parent);
    u32 process = 0;
    say("whose window it is", GetWindowThreadProcessId(parent, &process) == GetCurrentThreadId() && process && !GetWindowThreadProcessId((HANDLE)0x77, nullptr));
    say("a maximized one says so", IsZoomed(parent) && !IsZoomed(two));
    Message m;
    run_messages(20);
    say("a paint asked for comes once", RedrawWindow(parent, nullptr, nullptr, 2) && PeekMessageA(&m, parent, WM_PAINT, WM_PAINT, 1) && !PeekMessageA(&m, parent, WM_PAINT, WM_PAINT, 1));
    DestroyWindow(parent);

    const BitmapInfo info = {40, 8, -8, 1, 32};
    u32 *pattern = nullptr, *pixels = nullptr;
    HANDLE dc = CreateCompatibleDC(nullptr), tile = CreateDIBSection(dc, &info, 0, (void **)&pattern, nullptr, 0), picture = CreateDIBSection(dc, &info, 0, (void **)&pixels, nullptr, 0);
    for (int i = 0; i < 64; ++i) pattern[i] = i % 2 ? 0xff0000 : 0x0000ff;
    HANDLE before_it = SelectObject(dc, picture), brush = CreatePatternBrush(tile);
    const Rect all = {0, 0, 8, 8};
    FillRect(dc, &all, brush);
    say("a brush with a pattern", (pixels[0] & 0xffffff) == 0x0000ff && (pixels[1] & 0xffffff) == 0xff0000 && (pixels[62] & 0xffffff) == 0x0000ff);
    const Brush hatched = {2, 0x00ff00, 0 /* lines across */};
    HANDLE lines = CreateBrushIndirect(&hatched);
    FillRect(dc, &all, lines);
    int green = 0;
    for (int i = 0; i < 64; ++i) green += (pixels[i] & 0xffffff) == 0x00ff00;
    say("and one with lines", green == 8);
    SelectObject(dc, before_it), DeleteObject(brush), DeleteObject(lines), DeleteDC(dc);
    const IconInfo wanted = {0, 3, 5, picture, tile};
    HANDLE cursor = CreateIconIndirect(&wanted);
    IconInfo got = {};
    say("a pointer of its own", cursor && GetIconInfo(cursor, &got) && !got.icon && got.x == 3 && got.y == 5);
    DeleteObject(got.mask), DeleteObject(got.color), DestroyIcon(cursor), DeleteObject(tile), DeleteObject(picture);
}

struct MenuItem { u32 size, mask, type, state, id; HANDLE menu, checked, unchecked; u64 data; wchar_t *text; u32 count; HANDLE bitmap; };
static_assert(sizeof(MenuItem) == 80, "MENUITEMINFO");
API HANDLE CreatePopupMenu();
API int AppendMenuW(HANDLE, u32, u64, const wchar_t *);
API int InsertMenuItemW(HANDLE, u32, int, const MenuItem *);
API int GetMenuItemInfoW(HANDLE, u32, int, MenuItem *);
API int SetMenuItemInfoW(HANDLE, u32, int, const MenuItem *);
API int GetMenuStringW(HANDLE, u32, wchar_t *, int, u32);
API int GetMenuItemCount(HANDLE);
API HANDLE GetSubMenu(HANDLE, int);
API int DestroyMenu(HANDLE);
static void menus()
{
    enum : u32 { TEXT = 0x40, NUMBER = 2, SUBMENU = 4, DATA = 0x20, BY_PLACE = 0x400, POPUP = 0x10 };
    HANDLE menu = CreatePopupMenu(), inner = CreatePopupMenu();
    wchar_t second[] = L"Second", got[20] = {}, changed[] = L"Changed";
    MenuItem item = {sizeof item, TEXT | NUMBER | DATA, 0, 0, 12, nullptr, nullptr, nullptr, LARGE, second};
    say("a menu of wide texts", AppendMenuW(menu, 0, 11, L"First") && InsertMenuItemW(menu, 1, 1, &item) && AppendMenuW(menu, POPUP, (u64)inner, L"More") && GetMenuItemCount(menu) == 3 && GetSubMenu(menu, 2) == inner);
    item = {sizeof item, TEXT | NUMBER | DATA, 0, 0, 0, nullptr, nullptr, nullptr, 0, got, 20};
    say("tells what is in it", GetMenuItemInfoW(menu, 1, 1, &item) && item.id == 12 && item.data == LARGE && item.count == 6 && same<wchar_t>(got, L"Second") && item.text == got);
    item = {sizeof item, TEXT, 0, 0, 0, nullptr, nullptr, nullptr, 0, nullptr, 0};
    say("and how long a text is", GetMenuItemInfoW(menu, 12, 0, &item) && item.count == 6);
    item.text = changed;
    say("and can be changed", SetMenuItemInfoW(menu, 12, 0, &item) && GetMenuStringW(menu, 1, got, 20, BY_PLACE) == 7 && same<wchar_t>(got, L"Changed") && GetMenuStringW(menu, 1, got, 4, BY_PLACE) == 3);
    DestroyMenu(menu);
}

extern "C" void start()
{
    HANDLE module = GetModuleHandleA(nullptr);
    windows(module);
    wide(module);
    dialogs(module);
    hooks(module);
    drawing(), blending();
    others();
    as_the_kit(module);
    menus();
    ExitProcess(failures);
}
