// A 32-bit Windows program that looks after its windows as the libraries of the 1990s do (Delphi, MFC, wxWidgets): procedures taken over,
// properties, atoms, children, menus built by hand and scroll bars, some of it with 16-bit text. Its exit code is the number of failures.
#include "report.h"

typedef unsigned short u16;
struct Point { int x, y; };
struct Rect { int left, top, right, bottom; };
template <class Letter> struct WindowClass { u32 style; void *procedure; int extra, more; HANDLE program, icon, cursor, brush; const Letter *menu, *name; };
struct Item { u32 size, mask, type, state, id; HANDLE sub, checked, unchecked; u32 data; char *text; u32 length; HANDLE picture; };
struct Scroll { u32 size, mask; int least, most; u32 page; int at, track; };
template <class Letter> struct Create { void *parameter; HANDLE program, menu, parent; int height, width, y, x; long style; const Letter *title, *kind; u32 extended; };
static_assert(sizeof(Item) == 48 && sizeof(Scroll) == 28 && sizeof(Create<char>) == 48, "as on Windows");

API u16 __stdcall RegisterClassA(const WindowClass<char> *);
API u16 __stdcall RegisterClassW(const WindowClass<u16> *);
API int __stdcall UnregisterClassA(const char *, HANDLE);
API int __stdcall GetClassInfoA(HANDLE, const char *, WindowClass<char> *);
API int __stdcall GetClassNameA(HANDLE, char *, int);
API int __stdcall GetClassNameW(HANDLE, u16 *, int);
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API HANDLE __stdcall CreateWindowExW(u32, const u16 *, const u16 *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API int __stdcall DestroyWindow(HANDLE);
API int __stdcall IsWindowUnicode(HANDLE);
API long __stdcall DefWindowProcA(HANDLE, u32, u32, long);
API long __stdcall DefWindowProcW(HANDLE, u32, u32, long);
API long __stdcall SetWindowLongA(HANDLE, int, long);
API long __stdcall GetWindowLongA(HANDLE, int);
API long __stdcall CallWindowProcA(void *, HANDLE, u32, u32, long);
API long __stdcall SendMessageA(HANDLE, u32, u32, long);
API long __stdcall SendMessageW(HANDLE, u32, u32, long);
API int __stdcall PostMessageA(HANDLE, u32, u32, long);
API int __stdcall PeekMessageA(Message *, HANDLE, u32, u32, u32);
API long __stdcall DispatchMessageA(const Message *);
API long __stdcall GetMessageTime();
API u32 __stdcall GetMessagePos();
API int __stdcall GetWindowTextA(HANDLE, char *, int);
API int __stdcall SetWindowTextW(HANDLE, const u16 *);
API int __stdcall SetPropA(HANDLE, const char *, HANDLE);
API HANDLE __stdcall GetPropA(HANDLE, const char *);
API HANDLE __stdcall RemovePropA(HANDLE, const char *);
API u16 __stdcall GlobalAddAtomA(const char *);
API u16 __stdcall GlobalFindAtomA(const char *);
API u32 __stdcall GlobalGetAtomNameA(u16, char *, int);
API u16 __stdcall GlobalDeleteAtom(u16);
API u16 __stdcall GlobalAddAtomW(const wchar_t *);
API u32 __stdcall GlobalGetAtomNameW(u16, wchar_t *, int);
API int __stdcall EnumWindows(int(__stdcall *)(HANDLE, long), long);
API int __stdcall EnumThreadWindows(u32, int(__stdcall *)(HANDLE, long), long);
API int __stdcall EnumChildWindows(HANDLE, int(__stdcall *)(HANDLE, long), long);
API int __stdcall IsChild(HANDLE, HANDLE);
API HANDLE __stdcall SetParent(HANDLE, HANDLE);
API HANDLE __stdcall GetParent(HANDLE);
API HANDLE __stdcall GetTopWindow(HANDLE);
API HANDLE __stdcall GetWindow(HANDLE, u32);
API HANDLE __stdcall FindWindowExA(HANDLE, HANDLE, const char *, const char *);
API u32 __stdcall GetWindowThreadProcessId(HANDLE, u32 *);
API HANDLE __stdcall CreateMenu();
API HANDLE __stdcall CreatePopupMenu();
API int __stdcall DestroyMenu(HANDLE);
API int __stdcall AppendMenuA(HANDLE, u32, u32, const char *);
API int __stdcall InsertMenuItemA(HANDLE, u32, int, const Item *);
API int __stdcall GetMenuItemInfoA(HANDLE, u32, int, Item *);
API int __stdcall SetMenuItemInfoA(HANDLE, u32, int, const Item *);
API int __stdcall GetMenuItemCount(HANDLE);
API u32 __stdcall GetMenuItemID(HANDLE, int);
API int __stdcall GetMenuStringA(HANDLE, u32, char *, int, u32);
API int __stdcall RemoveMenu(HANDLE, u32, u32);
API int __stdcall SetScrollInfo(HANDLE, int, const Scroll *, int);
API int __stdcall GetScrollInfo(HANDLE, int, Scroll *);
API int __stdcall GetScrollPos(HANDLE, int);
API int __stdcall GetKeyboardType(int);
API u32 __stdcall GetKeyboardLayout(u32);
API int __stdcall PtInRect(const Rect *, Point);
API int __stdcall ValidateRgn(HANDLE, HANDLE);
API int __stdcall InvalidateRect(HANDLE, const Rect *, int);
API int __stdcall GetUpdateRect(HANDLE, Rect *, int);
API int __stdcall CloseWindow(HANDLE);
API int __stdcall IsIconic(HANDLE);
API int __stdcall OpenIcon(HANDLE);
API HANDLE __stdcall BeginDeferWindowPos(int);
API HANDLE __stdcall DeferWindowPos(HANDLE, HANDLE, HANDLE, int, int, int, int, u32);
API int __stdcall EndDeferWindowPos(HANDLE);
API int __stdcall GetWindowRect(HANDLE, Rect *);
API u16 *__stdcall CharUpperW(u16 *);
API u16 *__stdcall CharNextW(const u16 *);
API u16 *__stdcall CharPrevW(const u16 *, const u16 *);

enum : u32 { CHILD = 0x40000000, VISIBLE = 0x10000000, CAPTION = 0x00c00000, SET_TEXT = 12, GET_TEXT = 13, ASK = 0x400, CREATED = 1, GWL_PROC = 0xfffffffc };
static bool same(const char *a, const char *b)
{
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
}
static bool wide_same(const u16 *a, const char *b)
{
    while (*b && *a == static_cast<unsigned char>(*b)) ++a, ++b;
    return !*a && !*b;
}

static int created, asked, taken;
static u32 posted_time, posted_place;
static bool create_text, wide_text;
static void named_kind(const char *kind) { create_text |= reinterpret_cast<u32>(kind) >= 0x10000 && same(kind, "plain"); } // or the class's atom
static long __stdcall plain_procedure(HANDLE hwnd, u32 message, u32 wparam, long lparam)
{
    if (message == CREATED) ++created, named_kind(reinterpret_cast<const Create<char> *>(lparam)->kind);
    if (message == ASK) return ++asked, posted_time = static_cast<u32>(GetMessageTime()), posted_place = GetMessagePos(), static_cast<long>(wparam) + lparam;
    return DefWindowProcA(hwnd, message, wparam, lparam);
}
static long __stdcall wide_procedure(HANDLE hwnd, u32 message, u32 wparam, long lparam)
{
    if (message == CREATED) wide_text = wide_same(reinterpret_cast<const Create<u16> *>(lparam)->title, "Gr\xfc\xdf");
    if (message == SET_TEXT) wide_text = wide_same(reinterpret_cast<const u16 *>(lparam), "caf\xe9");
    return DefWindowProcW(hwnd, message, wparam, lparam);
}
static void *before;
static long __stdcall taking_over(HANDLE hwnd, u32 message, u32 wparam, long lparam)
{
    if (message == ASK) ++taken;
    return CallWindowProcA(before, hwnd, message, wparam, lparam);
}

struct Seen { int count; HANDLE last; HANDLE wanted; bool found; };
static int __stdcall see(HANDLE hwnd, long context)
{
    auto seen = reinterpret_cast<Seen *>(context);
    return ++seen->count, seen->last = hwnd, seen->found |= hwnd == seen->wanted, 1;
}

static HANDLE frame;
static void procedures()
{
    WindowClass<char> plain = {3, reinterpret_cast<void *>(plain_procedure), 0, 8, nullptr, nullptr, nullptr, nullptr, nullptr, "plain"}, about = {};
    const u16 wide_name[] = {'w', 'i', 'd', 'e', 0}, title[] = {'G', 'r', 0xfc, 0xdf, 0}, coffee[] = {'c', 'a', 'f', 0xe9, 0};
    WindowClass<u16> wide = {0, reinterpret_cast<void *>(wide_procedure), 0, 0, nullptr, nullptr, nullptr, nullptr, nullptr, wide_name};
    u16 atom = RegisterClassA(&plain);
    say("a class", atom >= 0xc000);
    say("only once", !RegisterClassA(&plain) && GetLastError() == 1410);
    say("and what it is", GetClassInfoA(nullptr, "plain", &about) && about.procedure == plain.procedure && about.more == 8);
    frame = CreateWindowExA(0, reinterpret_cast<const char *>(static_cast<u32>(atom)), "frame", CAPTION | VISIBLE, 10, 20, 300, 200, nullptr, nullptr, nullptr, nullptr);
    say("a window by the class's atom", frame && created == 1);
    char name[16] = "";
    say("with the name of its class", GetClassNameA(frame, name, 16) == 5 && same(name, "plain") && !IsWindowUnicode(frame));
    say("numbers of its own", !SetWindowLongA(frame, 4, 77) && GetWindowLongA(frame, 4) == 77);

    say("a wide class", RegisterClassW(&wide) != 0);
    HANDLE other = CreateWindowExW(0, wide_name, title, CHILD, 0, 0, 10, 10, frame, nullptr, nullptr, nullptr);
    say("its procedure is given wide text", other && wide_text && IsWindowUnicode(other));
    wide_text = false;
    say("and of messages too", SetWindowTextW(other, coffee) && wide_text);
    char narrow[8] = "";
    say("which others read their own way", GetWindowTextA(other, narrow, 8) == 4 && same(narrow, "caf\xe9"));
    u16 wide_out[8] = {};
    say("in both", SendMessageW(other, GET_TEXT, 8, reinterpret_cast<long>(wide_out)) == 4 && wide_same(wide_out, "caf\xe9") && GetClassNameW(other, wide_out, 8) == 4 && wide_same(wide_out, "wide"));
    say("a class in use stays", !UnregisterClassA("wide", nullptr) && DestroyWindow(other) && UnregisterClassA("wide", nullptr));

    before = reinterpret_cast<void *>(SetWindowLongA(frame, GWL_PROC, reinterpret_cast<long>(taking_over)));
    say("the procedure taken over", before == reinterpret_cast<void *>(plain_procedure) && SendMessageA(frame, ASK, 40, 2) == 42 && taken == 1 && asked == 1);
    HANDLE button = CreateWindowExA(0, "BUTTON", "Go", CHILD | VISIBLE, 0, 0, 60, 20, frame, reinterpret_cast<HANDLE>(5), nullptr, nullptr);
    void *own = before, *windows = reinterpret_cast<void *>(SetWindowLongA(button, GWL_PROC, reinterpret_cast<long>(taking_over)));
    before = windows;
    say("that of one of Windows' own", windows && windows != own && GetWindowTextA(button, narrow, 8) == 2 && same(narrow, "Go"));
    SetWindowLongA(button, GWL_PROC, reinterpret_cast<long>(windows));
    before = own;
    say("and given back", GetWindowLongA(button, GWL_PROC) == reinterpret_cast<long>(windows));
    DestroyWindow(button);

    Message message = {};
    u32 sent = GetTickCount();
    PostMessageA(frame, ASK, 1, 1);
    Sleep(30);
    while (PeekMessageA(&message, frame, ASK, ASK, 1)) DispatchMessageA(&message);
    say("when a message came, and where the mouse was", asked == 2 && posted_time - sent < 25 && posted_time == message.time && posted_place == static_cast<u32>(message.y << 16 | (message.x & 0xffff)));
}

static void names()
{
    say("a property", SetPropA(frame, "owner", reinterpret_cast<HANDLE>(0x12345678)) && GetPropA(frame, "owner") == reinterpret_cast<HANDLE>(0x12345678));
    u16 atom = GlobalAddAtomA("Controls0001");
    char text[16] = "";
    say("an atom", atom >= 0xc000 && GlobalFindAtomA("CONTROLS0001") == atom && GlobalGetAtomNameA(atom, text, 16) == 12 && same(text, "Controls0001"));
    const char *by_atom = reinterpret_cast<const char *>(static_cast<u32>(atom));
    say("a property by its atom", SetPropA(frame, by_atom, frame) && GetPropA(frame, "Controls0001") == frame && RemovePropA(frame, by_atom) == frame && !GetPropA(frame, by_atom));
    wchar_t wide[16];
    u16 same_one = GlobalAddAtomW(L"controls0001");
    say("the same atom by its wide name", same_one == atom && GlobalGetAtomNameW(atom, wide, 9) == 8 && wide[0] == 'C' && wide[7] == 's' && !wide[8] && !GlobalDeleteAtom(atom));
    say("gone again", RemovePropA(frame, "owner") && !GetPropA(frame, "owner") && !GlobalDeleteAtom(atom) && !GlobalFindAtomA("Controls0001"));
}

static void family()
{
    HANDLE second = CreateWindowExA(0, "plain", "second", CAPTION, 0, 0, 100, 100, frame, nullptr, nullptr, nullptr);
    HANDLE a = CreateWindowExA(0, "STATIC", "a", CHILD | VISIBLE, 0, 0, 100, 100, frame, nullptr, nullptr, nullptr), b = CreateWindowExA(0, "STATIC", "b", CHILD | VISIBLE, 0, 0, 10, 10, frame, nullptr, nullptr, nullptr);
    HANDLE in_a = CreateWindowExA(0, "STATIC", "c", CHILD | VISIBLE, 0, 0, 10, 10, a, nullptr, nullptr, nullptr);
    Seen all = {0, nullptr, frame, false}, mine = {0, nullptr, second, false}, below = {0, nullptr, in_a, false};
    say("all windows", EnumWindows(see, reinterpret_cast<long>(&all)) && all.found);
    say("those of a thread", EnumThreadWindows(GetCurrentThreadId(), see, reinterpret_cast<long>(&mine)) && mine.found && mine.count == all.count);
    say("those within", EnumChildWindows(frame, see, reinterpret_cast<long>(&below)) && below.found && below.count == 3);
    say("who is whose", IsChild(frame, in_a) && !IsChild(b, in_a) && !IsChild(frame, second) && GetParent(second) == frame && GetParent(in_a) == a);
    say("the first and the next", GetTopWindow(frame) && GetWindow(GetTopWindow(frame), 2) && GetWindow(frame, 5) == GetTopWindow(frame));
    say("one by its name", FindWindowExA(frame, nullptr, "STATIC", "b") == b && !FindWindowExA(frame, nullptr, "STATIC", "c"));
    say("a new parent", SetParent(in_a, b) == a && IsChild(b, in_a) && GetParent(in_a) == b);
    u32 process = 0;
    say("whose thread", GetWindowThreadProcessId(b, &process) == GetCurrentThreadId() && process);
    HANDLE moves = BeginDeferWindowPos(2);
    moves = DeferWindowPos(moves, a, nullptr, 5, 6, 50, 40, 0x14), moves = DeferWindowPos(moves, b, nullptr, 60, 6, 20, 10, 0x14);
    Rect first, next;
    say("two moved together", EndDeferWindowPos(moves) && GetWindowRect(a, &first) && GetWindowRect(b, &next) && next.left - first.left == 55 && first.bottom - first.top == 40 && next.right - next.left == 20);
    DestroyWindow(a), DestroyWindow(second);
    say("children go with their parent", !GetParent(a) && GetParent(b) == frame);
    DestroyWindow(b);
}

static void menus()
{
    HANDLE bar = CreateMenu(), file = CreatePopupMenu();
    say("menus by hand", bar && file && AppendMenuA(file, 0, 101, "&Open\tCtrl+O") && AppendMenuA(file, 0x800, 0, nullptr) && AppendMenuA(file, 8, 102, "&Loud") && AppendMenuA(bar, 0x10, reinterpret_cast<u32>(file), "&File"));
    char text[24] = "";
    say("what is in them", GetMenuItemCount(file) == 3 && GetMenuItemID(file, 2) == 102 && GetMenuItemID(bar, 0) == 0xffffffff && GetMenuStringA(file, 101, text, 24, 0) == 12 && same(text, "&Open\tCtrl+O"));
    char quit[] = "&Quit";
    Item item = {sizeof item, 0x36 /* all but checks and pictures */, 0, 0, 103, nullptr, nullptr, nullptr, 0xabcdef01, quit, 0, nullptr};
    item.mask = 0x2 | 0x20 | 0x10;
    say("an item with its data", InsertMenuItemA(file, 101, 0, &item) && GetMenuItemID(file, 0) == 103 && GetMenuItemCount(file) == 4);
    Item asked_item = {sizeof item, 0x1 | 0x2 | 0x20 | 0x10, 0, 0, 0, nullptr, nullptr, nullptr, 0, text, 24, nullptr};
    say("as it was given", GetMenuItemInfoA(file, 103, 0, &asked_item) && asked_item.id == 103 && asked_item.data == 0xabcdef01 && same(text, "&Quit") && asked_item.length == 5);
    Item state = {sizeof item, 1, 0, 3 /* greyed */, 0, nullptr, nullptr, nullptr, 0, nullptr, 0, nullptr}, sub = {sizeof item, 4, 0, 0, 0, nullptr, nullptr, nullptr, 0, nullptr, 0, nullptr};
    say("greyed", SetMenuItemInfoA(file, 103, 0, &state) && GetMenuItemInfoA(file, 103, 0, &asked_item) && asked_item.state & 3);
    say("the menu below an item", GetMenuItemInfoA(bar, 0, 1, &sub) && sub.sub == file);
    say("one taken out", RemoveMenu(file, 0, 0x400) && GetMenuItemID(file, 0) == 101 && RemoveMenu(bar, 0, 0x400) && !GetMenuItemCount(bar) && GetMenuItemCount(file) == 3);
    say("and all gone", DestroyMenu(file) && DestroyMenu(bar) && GetMenuItemCount(file) == -1);
}

static void the_rest()
{
    Scroll set = {sizeof set, 7, 0, 99, 10, 95, 0}, got = {sizeof got, 0x17, 0, 0, 0, 0, 0};
    say("a scroll bar stops where the last page starts", SetScrollInfo(frame, 1, &set, 1) == 90 && GetScrollInfo(frame, 1, &got) && got.at == 90 && got.page == 10 && got.most == 99 && GetScrollPos(frame, 1) == 90);
    say("the keyboard", GetKeyboardType(0) == 4 && GetKeyboardType(2) == 12 && (GetKeyboardLayout(0) & 0xffff) == 0x409);
    const Rect box = {1, 1, 4, 4};
    say("a point in a rectangle", PtInRect(&box, {1, 3}) && !PtInRect(&box, {4, 3}));
    Rect dirty;
    ValidateRgn(frame, nullptr);
    say("nothing to paint", !GetUpdateRect(frame, &dirty, 0) && InvalidateRect(frame, &box, 0) && GetUpdateRect(frame, &dirty, 0) && dirty.right == 4);
    say("made small, and back", CloseWindow(frame) && IsIconic(frame) && OpenIcon(frame) && !IsIconic(frame));
    u16 word[] = {'e', 0xe9, 'x', 0};
    say("from letter to letter", CharNextW(word) == word + 1 && CharPrevW(word, word + 1) == word && CharPrevW(word, word) == word && CharNextW(word + 3) == word + 3);
    say("large letters", CharUpperW(word) == word && word[0] == 'E' && word[1] == 0xc9 && reinterpret_cast<u32>(CharUpperW(reinterpret_cast<u16 *>('q'))) == 'Q');
}

extern "C" void start()
{
    procedures(), names(), family(), menus(), the_rest();
    say("the window goes", DestroyWindow(frame) && UnregisterClassA("plain", nullptr) && created >= 2 && create_text);
    ExitProcess(failures);
}
