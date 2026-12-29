// Windows, messages, dialogs and painting. The program's own procedures run behind one procedure on the kit's side.
#include "threads.h"
#include "bridge_dialogs.h"
#include "../kit/src/window/hooks.h"
#include "../kit/src/compat/gdi_native.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <list>
#include <map>
#include <vector>

static bool guest_trace()
{
    static const bool on = std::getenv("GUEST_TRACE") != nullptr;
    return on;
}
static void log_unimplemented(const char *name, const char *why)
{
    if (guest_trace()) std::fprintf(stderr, "%s: %s\n", name, why);
}
static std::map<std::string, uint32_t> class_procedures;
static std::map<uint32_t, uint32_t> atom_procedures;
struct Hook { int id; uint32_t procedure, thread; };
static std::map<uint32_t, Hook> hooks;
static uint32_t next_hook = 0x7500;
struct GuestClassInfo {
    uint32_t style, procedure, cls_extra, wnd_extra, instance, icon, cursor, background, menu, name;
};
static std::map<std::string, GuestClassInfo> guest_class_by_name;
static std::map<uint32_t, GuestClassInfo> guest_class_by_atom;
static std::string class_key(const char *text)
{
    std::string key = text ? text : "";
    for (char &c : key) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return key;
}
static std::map<HWND, uint32_t> window_procedures, dialog_procedures;
static std::map<std::pair<HWND, UINT_PTR>, uint32_t> timer_procedures;
static uint32_t creating;
static const uint32_t DIALOG_TOKEN = 0x6df00001u;
extern "C" LRESULT CALLBACK kit_dialog_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);

// A structure sent with a message, while the program looks at its 32-bit copy.
struct Sent { UINT message; uint32_t guest; LPARAM host; };
static std::list<Sent> sent;

enum Kind { NUMBER, HANDLE_, TEXT_, CREATE, POSITION, SAME, TIMER_PROC, NOTICE };
struct Shape { Kind wparam, lparam; uint32_t size; };

static Shape shape_of(UINT message)
{
    switch (message) {
    case WM_NCCREATE: case WM_CREATE: return {NUMBER, CREATE, 0};
    case WM_SETTEXT: case WM_SETTINGCHANGE: return {NUMBER, TEXT_, 0};
    case WM_WINDOWPOSCHANGING: case WM_WINDOWPOSCHANGED: return {NUMBER, POSITION, 0};
    case WM_GETMINMAXINFO: return {NUMBER, SAME, 40};
    case WM_NCCALCSIZE: return {NUMBER, SAME, 16};
    case WM_ERASEBKGND: case WM_SETFOCUS: case WM_KILLFOCUS: case WM_SETCURSOR: case WM_INITDIALOG: case WM_SETFONT: case WM_PAINT:
    case WM_INITMENU: case WM_INITMENUPOPUP: return {HANDLE_, NUMBER, 0};
    case WM_ACTIVATE: case WM_COMMAND: case WM_CAPTURECHANGED: case WM_HSCROLL: case WM_VSCROLL: return {NUMBER, HANDLE_, 0};
    case WM_NOTIFY: return {NUMBER, NOTICE, 0};
    case WM_CTLCOLORMSGBOX: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: case WM_CTLCOLORBTN: case WM_CTLCOLORDLG: case WM_CTLCOLORSCROLLBAR:
    case WM_CTLCOLORSTATIC: return {HANDLE_, HANDLE_, 0};
    case WM_TIMER: return {NUMBER, TIMER_PROC, 0};
    default: return {NUMBER, NUMBER, 0};
    }
}

static uint32_t guest_pointer_value(const void *p)
{
    if (!p) return 0;
    if (in_guest(p)) return guest_address(p);
    uintptr_t v = reinterpret_cast<uintptr_t>(p);
    return v <= 0xffffffffu ? static_cast<uint32_t>(v) : 0;
}
static uint32_t guest_string_value(const void *p, bool *copied = nullptr)
{
    if (copied) *copied = false;
    if (!p) return 0;
    if (in_guest(p)) return guest_address(p);
    const char *text = static_cast<const char *>(p);
    if (copied) *copied = true;
    return guest_copy(text, std::strlen(text) + 1);
}
// Windows calls the newest hook of a kind, and that one calls the one before it with CallNextHookEx.
static uint32_t call_hook_before(uint32_t handle, int id, uint32_t code, uint32_t wparam, uint32_t lparam)
{
    for (auto at = hooks.lower_bound(handle); at != hooks.begin();) {
        const Hook hook = (--at)->second;
        if (hook.id != id || (hook.thread && hook.thread != GetCurrentThreadId())) continue;
        const uint32_t arguments[] = {code, wparam, lparam};
        return guest_callback(hook.procedure, arguments, 3);
    }
    return 0;
}
static bool hook_is_set(int id)
{
    return std::any_of(hooks.begin(), hooks.end(), [id](const auto &entry) { return entry.second.id == id; });
}
static void give_message(uint32_t to, const MSG &m);
static MSG message_at(uint32_t in);
static LRESULT call_message_hook(int id, int code, WPARAM wparam, void *data)
{
    if (!hook_is_set(id)) return 0;
    auto w = static_cast<uint32_t>(wparam), c = static_cast<uint32_t>(code);
    if (id == WH_KEYBOARD) return call_hook_before(next_hook, id, c, w, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(data)));
    uint32_t block = guest_alloc(28), result;
    if (id == WH_MOUSE) {
        auto mouse = static_cast<const MOUSEHOOKSTRUCT *>(data);
        const uint32_t fields[] = {static_cast<uint32_t>(mouse->pt.x), static_cast<uint32_t>(mouse->pt.y), number_of(mouse->hwnd), mouse->wHitTestCode, 0};
        std::memcpy(&M8(block), fields, sizeof fields);
        result = call_hook_before(next_hook, id, c, w, block);
    } else { // it may change the message
        auto message = static_cast<MSG *>(data);
        uint32_t before[7];
        give_message(block, *message);
        std::memcpy(before, &M8(block), 28);
        result = call_hook_before(next_hook, id, c, w, block);
        if (std::memcmp(before, &M8(block), 28)) *message = message_at(block);
    }
    guest_free(block);
    return result;
}
static bool message_hooks(MSG *message, bool removed) { return kit_hooks_on_message(message, removed, call_message_hook); }
static int cbt_hook(HWND hwnd, const CREATESTRUCTA *from)
{
    uint32_t create = guest_alloc(48);
    std::memset(&M8(create), 0, 48);
    bool name_copy = false, kind_copy = false;
    uint32_t name = guest_string_value(from->lpszName, &name_copy);
    uint32_t kind = guest_string_value(from->lpszClass, &kind_copy);
    const uint32_t fields[] = {guest_pointer_value(from->lpCreateParams), number_of(from->hInstance), number_of(from->hMenu),
        number_of(from->hwndParent), static_cast<uint32_t>(from->cy), static_cast<uint32_t>(from->cx),
        static_cast<uint32_t>(from->y), static_cast<uint32_t>(from->x), static_cast<uint32_t>(from->style), name, kind,
        static_cast<uint32_t>(from->dwExStyle)};
    std::memcpy(&M8(create), fields, sizeof fields);
    uint32_t notice = guest_alloc(8);
    M32(notice) = create;
    M32(notice + 4) = 0;
    call_hook_before(next_hook, WH_CBT, HCBT_CREATEWND, number_of(hwnd), notice);
    guest_free(notice);
    if (name_copy) guest_free(name);
    if (kind_copy) guest_free(kind);
    guest_free(create);
    return 0;
}
static void bridge_SetWindowsHookExA(Cpu *c)
{
    int id = static_cast<int>(argument(c, 0));
    uint32_t procedure = argument(c, 1);
    if (!procedure) return finish(c, 0, 4);
    uint32_t handle = next_hook;
    next_hook += 4;
    hooks[handle] = {id, procedure, argument(c, 3)};
    if (id == WH_CBT) kit_cbt_hook = cbt_hook;
    if (id == WH_KEYBOARD || id == WH_MOUSE || id == WH_GETMESSAGE) kit_message_hooks = message_hooks;
    finish(c, handle, 4);
}
static void bridge_UnhookWindowsHookEx(Cpu *c)
{
    size_t there = hooks.erase(argument(c, 0));
    if (!hook_is_set(WH_CBT)) kit_cbt_hook = nullptr;
    if (!hook_is_set(WH_KEYBOARD) && !hook_is_set(WH_MOUSE) && !hook_is_set(WH_GETMESSAGE)) kit_message_hooks = nullptr;
    finish(c, there != 0, 1);
}
static void bridge_CallNextHookEx(Cpu *c)
{
    auto found = hooks.find(argument(c, 0));
    finish(c, found == hooks.end() ? 0 : call_hook_before(found->first, found->second.id, argument(c, 1), argument(c, 2), argument(c, 3)), 4);
}
static uint32_t timer_procedure(HWND hwnd, WPARAM id, LPARAM lparam)
{
    auto found = timer_procedures.find({hwnd, id});
    return !lparam || found == timer_procedures.end() ? 0 : found->second;
}

// Calls the program's procedure with a message from the kit.
static LRESULT deliver(uint32_t procedure, HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    Shape shape = shape_of(message);
    uint32_t w = shape.wparam == HANDLE_ ? number_of(reinterpret_cast<void *>(wparam)) : static_cast<uint32_t>(wparam), l = static_cast<uint32_t>(lparam), block = 0;
    const void *data = reinterpret_cast<const void *>(lparam);
    if (shape.lparam == HANDLE_) l = number_of(data);
    else if (shape.lparam == TIMER_PROC) l = timer_procedure(hwnd, wparam, lparam);
    else if (lparam && shape.lparam != NUMBER) {
        if (in_guest(data)) l = guest_address(data);
        else if (shape.lparam == TEXT_) l = block = guest_copy(data, std::strlen(static_cast<const char *>(data)) + 1);
        else if (shape.lparam == SAME) l = block = guest_copy(data, shape.size);
        else if (shape.lparam == CREATE) {
            auto from = static_cast<const CREATESTRUCTA *>(data);
            uint32_t name = guest_string_value(from->lpszName);
            uint32_t kind = guest_string_value(from->lpszClass);
            const uint32_t to[] = {guest_pointer_value(from->lpCreateParams), number_of(from->hInstance), number_of(from->hMenu),
                number_of(from->hwndParent), static_cast<uint32_t>(from->cy), static_cast<uint32_t>(from->cx), static_cast<uint32_t>(from->y),
                static_cast<uint32_t>(from->x), static_cast<uint32_t>(from->style), name, kind, from->dwExStyle};
            l = block = guest_copy(to, sizeof to);
        } else if (shape.lparam == NOTICE) l = block = guest_notice(data);
        else {
            auto from = static_cast<const WINDOWPOS *>(data);
            const uint32_t to[] = {number_of(from->hwnd), number_of(from->hwndInsertAfter), static_cast<uint32_t>(from->x), static_cast<uint32_t>(from->y),
                static_cast<uint32_t>(from->cx), static_cast<uint32_t>(from->cy), from->flags};
            l = block = guest_copy(to, sizeof to);
        }
    } else if (lparam != static_cast<int32_t>(lparam) && lparam != static_cast<uint32_t>(lparam)) {
        guest_stop("message 0x%x carries a pointer, which the bridge does not convert yet", message);
    }
    if (block) sent.push_back({message, block, lparam});
    const uint32_t arguments[] = {number_of(hwnd), message, w, l};
    auto result = static_cast<LRESULT>(static_cast<int32_t>(guest_callback(procedure, arguments, 4)));
    if (block) {
        if (shape.lparam == SAME) std::memcpy(const_cast<void *>(data), &M8(block), shape.size);
        if (shape.lparam == POSITION) {
            auto to = static_cast<WINDOWPOS *>(const_cast<void *>(data));
            to->x = static_cast<int>(M32(block + 8)), to->y = static_cast<int>(M32(block + 12));
            to->cx = static_cast<int>(M32(block + 16)), to->cy = static_cast<int>(M32(block + 20)), to->flags = M32(block + 24);
        }
        sent.remove_if([block](const Sent &s) { return s.guest == block; });
        guest_free(block);
    }
    bool gives_handle = message >= WM_CTLCOLORMSGBOX && message <= WM_CTLCOLORSTATIC;
    return gives_handle ? reinterpret_cast<LRESULT>(object_of(static_cast<uint32_t>(result))) : result;
}

// Parameters of a message from the program, as the kit wants them.
struct Parameters { WPARAM wparam; LPARAM lparam; };
static Parameters from_guest(UINT message, uint32_t w, uint32_t l)
{
    for (const Sent &s : sent) {
        if (s.message == message && s.guest == l) return {w, s.host};
    }
    Shape shape = shape_of(message);
    bool text = shape.lparam == TEXT_ || message == WM_GETTEXT || (message >= 0x0143 && message <= 0x0158) /* combo box */ ||
                (message >= 0x0180 && message <= 0x01a2) /* list box */ || message == EM_REPLACESEL;
    if (shape.lparam == CREATE || shape.lparam == POSITION || shape.lparam == NOTICE) guest_stop("it sent message 0x%x with a structure of its own", message);
    return {shape.wparam == HANDLE_ ? reinterpret_cast<WPARAM>(object_of(w)) : w,
            shape.lparam == HANDLE_ ? reinterpret_cast<LPARAM>(object_of(l)) : l && (text || shape.lparam == SAME) ? reinterpret_cast<LPARAM>(pointer(l)) : static_cast<int32_t>(l)};
}

static LRESULT CALLBACK window_procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    auto found = window_procedures.find(hwnd);
    if (found == window_procedures.end()) found = window_procedures.emplace(hwnd, creating).first;
    return deliver(found->second, hwnd, message, wparam, lparam);
}
static INT_PTR CALLBACK dialog_procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    auto found = dialog_procedures.find(hwnd);
    if (found == dialog_procedures.end()) found = dialog_procedures.emplace(hwnd, creating).first;
    return deliver(found->second, hwnd, message, wparam, lparam);
}
INT_PTR guest_dialog_message(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) { return dialog_procedure(hwnd, message, wparam, lparam); }
bool guest_dialog_known(HWND hwnd) { return dialog_procedures.count(hwnd) != 0; }
void guest_dialog_is(HWND hwnd, uint32_t procedure) { dialog_procedures[hwnd] = procedure; }
// Dialogs that are still open stay known: one can be opened from another.
static void forget_dialogs()
{
    for (auto at = dialog_procedures.begin(); at != dialog_procedures.end();) at = IsWindow(at->first) ? std::next(at) : dialog_procedures.erase(at);
}
static void CALLBACK timer_placeholder(HWND, UINT, UINT_PTR, DWORD) {}

template <uint32_t Skip> static void register_class(Cpu *c) // WNDCLASSEXA has its size in front
{
    uint32_t w = argument(c, 0) + Skip;
    WNDCLASSA wc = {};
    wc.style = M32(w), wc.lpfnWndProc = window_procedure;
    wc.cbClsExtra = static_cast<int>(M32(w + 8)), wc.cbWndExtra = static_cast<int>(M32(w + 12));
    wc.hInstance = take<HINSTANCE>(M32(w + 16)), wc.hIcon = take<HICON>(M32(w + 20)), wc.hCursor = take<HCURSOR>(M32(w + 24));
    wc.hbrBackground = take<HBRUSH>(M32(w + 28)), wc.lpszMenuName = pointer<char>(M32(w + 32)), wc.lpszClassName = pointer<char>(M32(w + 36));
    ATOM atom = RegisterClassA(&wc);
    if (atom) {
        atom_procedures[atom] = M32(w + 4);
        if (wc.lpszClassName) class_procedures[wc.lpszClassName] = M32(w + 4);
        GuestClassInfo info = {M32(w), M32(w + 4), M32(w + 8), M32(w + 12), M32(w + 16), M32(w + 20),
                               M32(w + 24), M32(w + 28), M32(w + 32), M32(w + 36)};
        if (M32(w + 36) >= 0x10000) guest_class_by_name[class_key(pointer<char>(M32(w + 36)))] = info;
        guest_class_by_atom[atom] = info;
    }
    finish(c, atom, 1);
}
static void bridge_CreateWindowExA(Cpu *c)
{
    auto a = [&](size_t i) { return argument(c, i); };
    if (a(1) < 0x10000) {
        auto found = atom_procedures.find(a(1));
        creating = found == atom_procedures.end() ? 0 : found->second;
    } else {
        auto found = class_procedures.find(pointer<char>(a(1)));
        creating = found == class_procedures.end() ? 0 : found->second;
    }
    HWND hwnd = CreateWindowExA(a(0), pointer<char>(a(1)), pointer<char>(a(2)), a(3), static_cast<int>(a(4)), static_cast<int>(a(5)),
        static_cast<int>(a(6)), static_cast<int>(a(7)), take<HWND>(a(8)), take<HMENU>(a(9)), take<HINSTANCE>(a(10)), a(11) ? pointer(a(11)) : nullptr);
    if (hwnd && creating) window_procedures.emplace(hwnd, creating);
    finish(c, number_of(hwnd), 12);
}
static void bridge_DestroyWindow(Cpu *c)
{
    HWND hwnd = take<HWND>(argument(c, 0));
    BOOL result = DestroyWindow(hwnd);
    window_procedures.erase(hwnd);
    dialog_procedures.erase(hwnd);
    finish(c, static_cast<uint32_t>(result), 1);
}
static void bridge_DialogBoxParamA(Cpu *c)
{
    uint32_t before = creating;
    creating = argument(c, 3);
    INT_PTR result = DialogBoxParamA(take<HINSTANCE>(argument(c, 0)), pointer<char>(argument(c, 1)), take<HWND>(argument(c, 2)), dialog_procedure, static_cast<int32_t>(argument(c, 4)));
    creating = before;
    forget_dialogs();
    finish(c, static_cast<uint32_t>(result), 5);
}
static void bridge_DialogBoxIndirectParamA(Cpu *c)
{
    uint32_t before = creating;
    creating = argument(c, 3);
    INT_PTR result = DialogBoxIndirectParamA(take<HINSTANCE>(argument(c, 0)), pointer<DLGTEMPLATE>(argument(c, 1)), take<HWND>(argument(c, 2)),
                                             dialog_procedure, static_cast<int32_t>(argument(c, 4)));
    creating = before;
    forget_dialogs();
    finish(c, static_cast<uint32_t>(result), 5);
}
static void bridge_CreateDialogIndirectParamA(Cpu *c)
{
    uint32_t before = creating, original = argument(c, 3);
    creating = original;
    HWND dialog = CreateDialogIndirectParamA(take<HINSTANCE>(argument(c, 0)), pointer<DLGTEMPLATE>(argument(c, 1)), take<HWND>(argument(c, 2)),
                                             dialog_procedure, static_cast<int32_t>(argument(c, 4)));
    if (dialog && !dialog_procedures.count(dialog)) dialog_procedures[dialog] = original;
    creating = before;
    finish(c, number_of(dialog), 5);
}

static void give_message(uint32_t out, const MSG &m)
{
    Shape shape = shape_of(m.message);
    M32(out) = number_of(m.hwnd), M32(out + 4) = m.message;
    M32(out + 8) = shape.wparam == HANDLE_ ? number_of(reinterpret_cast<void *>(m.wParam)) : static_cast<uint32_t>(m.wParam);
    M32(out + 12) = m.message == WM_TIMER ? timer_procedure(m.hwnd, m.wParam, m.lParam)
                    : shape.lparam == HANDLE_ ? number_of(reinterpret_cast<void *>(m.lParam)) : static_cast<uint32_t>(m.lParam);
    M32(out + 16) = m.time, M32(out + 20) = static_cast<uint32_t>(m.pt.x), M32(out + 24) = static_cast<uint32_t>(m.pt.y);
}
static MSG message_at(uint32_t in)
{
    MSG m = {};
    m.hwnd = take<HWND>(M32(in)), m.message = M32(in + 4), m.time = M32(in + 16);
    Parameters p = from_guest(m.message, M32(in + 8), M32(in + 12));
    m.wParam = p.wparam, m.lParam = p.lparam;
    return m;
}
static void bridge_IsDialogMessageA(Cpu *c)
{
    MSG message = message_at(argument(c, 1));
    finish(c, IsDialogMessageA(take<HWND>(argument(c, 0)), &message), 2);
}
static void bridge_TranslateAcceleratorA(Cpu *c)
{
    MSG message = message_at(argument(c, 2));
    finish(c, static_cast<uint32_t>(TranslateAcceleratorA(take<HWND>(argument(c, 0)), take<HACCEL>(argument(c, 1)), &message)), 3);
}
static void bridge_GetMessageA(Cpu *c)
{
    MSG m = {};
    BOOL result = GetMessageA(&m, take<HWND>(argument(c, 1)), argument(c, 2), argument(c, 3));
    give_message(argument(c, 0), m);
    finish(c, static_cast<uint32_t>(result), 4);
}
static void bridge_PeekMessageA(Cpu *c)
{
    MSG m = {};
    BOOL result = PeekMessageA(&m, take<HWND>(argument(c, 1)), argument(c, 2), argument(c, 3), argument(c, 4));
    if (result) give_message(argument(c, 0), m);
    finish(c, static_cast<uint32_t>(result), 5);
}
static void bridge_TranslateMessage(Cpu *c)
{
    MSG m = message_at(argument(c, 0));
    finish(c, static_cast<uint32_t>(TranslateMessage(&m)), 1);
}
static void bridge_DispatchMessageA(Cpu *c)
{
    uint32_t in = argument(c, 0), result = 0;
    if (M32(in + 4) == WM_TIMER && M32(in + 12)) {
        const uint32_t arguments[] = {M32(in), WM_TIMER, M32(in + 8), GetTickCount()};
        guest_callback(M32(in + 12), arguments, 4);
    } else {
        MSG m = message_at(in);
        result = static_cast<uint32_t>(DispatchMessageA(&m));
    }
    finish(c, result, 1);
}
static uint32_t message_result(UINT message, LRESULT result)
{
    if (message >= WM_CTLCOLORMSGBOX && message <= WM_CTLCOLORSTATIC && result) {
        return number_of(reinterpret_cast<void *>(static_cast<uintptr_t>(result)));
    }
    return static_cast<uint32_t>(result);
}
template <auto F> static void with_message(Cpu *c) // DefWindowProcA, SendMessageA, PostMessageA
{
    UINT message = argument(c, 1);
    Parameters p = from_guest(message, argument(c, 2), argument(c, 3));
    finish(c, message_result(message, F(take<HWND>(argument(c, 0)), message, p.wparam, p.lparam)), 4);
}
static void bridge_SendDlgItemMessageA(Cpu *c)
{
    UINT message = argument(c, 2);
    Parameters p = from_guest(message, argument(c, 3), argument(c, 4));
    finish(c, message_result(message, SendDlgItemMessageA(take<HWND>(argument(c, 0)), static_cast<int>(argument(c, 1)), message, p.wparam, p.lparam)), 5);
}
static void bridge_SetTimer(Cpu *c)
{
    HWND hwnd = take<HWND>(argument(c, 0));
    uint32_t procedure = argument(c, 3);
    UINT_PTR id = SetTimer(hwnd, argument(c, 1), argument(c, 2), procedure ? timer_placeholder : nullptr);
    if (id && procedure) timer_procedures[{hwnd, id}] = procedure;
    finish(c, id, 4);
}
static void bridge_BeginPaint(Cpu *c)
{
    PAINTSTRUCT p = {};
    HDC dc = BeginPaint(take<HWND>(argument(c, 0)), &p);
    uint32_t out = argument(c, 1);
    std::memset(&M8(out), 0, 64);
    M32(out) = number_of(p.hdc), M32(out + 4) = static_cast<uint32_t>(p.fErase);
    std::memcpy(&M8(out + 8), &p.rcPaint, sizeof(RECT));
    finish(c, number_of(dc), 2);
}
static void bridge_EndPaint(Cpu *c)
{
    PAINTSTRUCT p = {};
    p.hdc = take<HDC>(M32(argument(c, 1)));
    finish(c, static_cast<uint32_t>(EndPaint(take<HWND>(argument(c, 0)), &p)), 2);
}
static void bridge_GetObjectA(Cpu *c)
{
    uint32_t handle = argument(c, 0), size = argument(c, 1), out = argument(c, 2);
    BITMAP b = {};
    if (!handle || GetObjectA(object_of(handle), sizeof b, &b) != static_cast<int>(sizeof b) || size < 24) return finish(c, 0, 3);
    M32(out) = 0, M32(out + 4) = static_cast<uint32_t>(b.bmWidth), M32(out + 8) = static_cast<uint32_t>(b.bmHeight);
    M32(out + 12) = static_cast<uint32_t>(b.bmWidthBytes), M16(out + 16) = b.bmPlanes, M16(out + 18) = b.bmBitsPixel;
    RRGdiBitmapInfo made; // only a DIB section has pixels that the program may know of
    M32(out + 20) = rr_gdi_bitmap_info(static_cast<RRGdiObject *>(object_of(handle)), &made) && in_guest(made.bits) ? guest_address(made.bits) : 0;
    finish(c, 24, 3);
}

// wsprintf takes its arguments from the program's stack, and the program removes them.
static void bridge_wsprintfA(Cpu *c)
{
    std::string out;
    size_t next = 2;
    for (const char *f = pointer<char>(argument(c, 1)); *f; ++f) {
        if (*f != '%') { out += *f; continue; }
        std::string spec = "%";
        for (++f; *f && std::strchr("-#0123456789.", *f); ++f) spec += *f;
        bool half = false, long_long = false;
        while (*f == 'h' || *f == 'l' || *f == 'I' || *f == 'w') {
            if (*f == 'h') half = true;
            else if (*f == 'I') {
                if (f[1] == '6' && f[2] == '4') { long_long = true; f += 2; }
            } else if (*f == 'l' && f[1] == 'l') { long_long = true; ++f; }
            ++f;
        }
        char text[1025];
        if (!*f) break;
        if (*f == '%') { out += '%'; continue; }
        uint64_t value64 = argument(c, next++);
        if (long_long) value64 |= static_cast<uint64_t>(argument(c, next++)) << 32;
        char conv = *f;
        spec += conv;
        if (conv == 's') std::snprintf(text, sizeof text, spec.c_str(), (uint32_t)value64 ? pointer<char>((uint32_t)value64) : "(null)");
        else if (conv == 'd' || conv == 'i') {
            if (long_long) { std::string fs = spec; fs.insert(fs.size() - 1, "ll"); std::snprintf(text, sizeof text, fs.c_str(), (long long)value64); }
            else std::snprintf(text, sizeof text, spec.c_str(), half ? static_cast<int16_t>(value64) : static_cast<int32_t>(value64));
        } else if (std::strchr("uxX", conv)) {
            if (long_long) { std::string fs = spec; fs.insert(fs.size() - 1, "ll"); std::snprintf(text, sizeof text, fs.c_str(), (unsigned long long)value64); }
            else std::snprintf(text, sizeof text, spec.c_str(), half ? static_cast<uint16_t>(value64) : static_cast<uint32_t>(value64));
        } else if (conv == 'c') std::snprintf(text, sizeof text, spec.c_str(), static_cast<int>((uint32_t)value64));
        else if (conv == 'p') std::snprintf(text, sizeof text, "0x%x", (uint32_t)value64);
        else guest_stop("wsprintf format \"%s\"", spec.c_str());
        out += text;
    }
    out.resize(std::min<size_t>(out.size(), 1024));
    std::memcpy(&M8(argument(c, 0)), out.c_str(), out.size() + 1);
    c->eax = static_cast<uint32_t>(out.size());
    c->esp += 4;
}

static void bridge_GetSysColorBrush(Cpu *c)
{
    static HBRUSH brushes[64];
    uint32_t index = argument(c, 0) & 63;
    if (!brushes[index]) brushes[index] = CreateSolidBrush(GetSysColor(static_cast<int>(index)));
    finish(c, number_of(brushes[index]), 1);
}
static void bridge_RegisterName(Cpu *c) { finish(c, RegisterWindowMessageA(pointer<char>(argument(c, 0))), 1); } // clipboard formats share its numbers
static void bridge_CreateDIBitmap(Cpu *c)
{
    HDC dc = take<HDC>(argument(c, 0)), memory = CreateCompatibleDC(dc);
    auto info = pointer<BITMAPINFO>(argument(c, 4));
    auto header = pointer<BITMAPINFOHEADER>(argument(c, 1));
    int width = header->biWidth, height = std::abs(header->biHeight);
    HBITMAP bitmap = CreateCompatibleBitmap(dc, width, height);
    if (argument(c, 2) & 4) { // CBM_INIT
        void *bits = nullptr;
        HBITMAP source = CreateDIBSection(dc, info, argument(c, 5), &bits, nullptr, 0);
        if (!source) guest_stop("a bitmap of a kind the kit does not have");
        size_t stride = static_cast<size_t>((width * info->bmiHeader.biBitCount + 31) / 32 * 4);
        std::memcpy(bits, pointer(argument(c, 3)), stride * static_cast<size_t>(height));
        HDC from = CreateCompatibleDC(dc);
        HGDIOBJ old = SelectObject(memory, bitmap), old_source = SelectObject(from, source);
        BitBlt(memory, 0, 0, width, height, from, 0, 0, SRCCOPY);
        SelectObject(memory, old), SelectObject(from, old_source);
        DeleteDC(from), DeleteObject(source);
    }
    DeleteDC(memory);
    finish(c, number_of(bitmap), 6);
}
// The kit has solid brushes only. Microsoft's library makes one pattern, for the look of pressed toolbar buttons: grey stands in.
static void bridge_CreatePatternBrush(Cpu *c) { finish(c, number_of(CreateSolidBrush(0xc0c0c0)), 1); }
static void bridge_EnumDisplayMonitors(Cpu *c) // one screen
{
    const int32_t screen[] = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    uint32_t rect = guest_copy(screen, sizeof screen);
    const uint32_t arguments[] = {1, 0, rect, argument(c, 3)};
    guest_callback(argument(c, 2), arguments, 4);
    guest_free(rect);
    finish(c, 1, 4);
}
static void bridge_GetMonitorInfoA(Cpu *c)
{
    uint32_t out = argument(c, 1);
    std::memset(&M8(out + 4), 0, 36);
    M32(out + 12) = M32(out + 28) = static_cast<uint32_t>(GetSystemMetrics(SM_CXSCREEN));
    M32(out + 16) = M32(out + 32) = static_cast<uint32_t>(GetSystemMetrics(SM_CYSCREEN));
    M32(out + 36) = 1;
    finish(c, 1, 2);
}
std::string narrow(const uint16_t *text);

template <uint32_t Skip> static void register_class_wide(Cpu *c)
{
    uint32_t w = argument(c, 0) + Skip;
    WNDCLASSA wc = {};
    wc.style = M32(w), wc.lpfnWndProc = window_procedure;
    wc.cbClsExtra = static_cast<int>(M32(w + 8)), wc.cbWndExtra = static_cast<int>(M32(w + 12));
    wc.hInstance = take<HINSTANCE>(M32(w + 16)), wc.hIcon = take<HICON>(M32(w + 20));
    wc.hCursor = take<HCURSOR>(M32(w + 24)), wc.hbrBackground = take<HBRUSH>(M32(w + 28));
    uint32_t menu = M32(w + 32), name = M32(w + 36);
    std::string menu_text = menu >= 0x10000 ? narrow(pointer<uint16_t>(menu)) : "";
    std::string class_text = name >= 0x10000 ? narrow(pointer<uint16_t>(name)) : "";
    wc.lpszMenuName = !menu ? nullptr : menu < 0x10000 ? pointer<char>(menu) : menu_text.c_str();
    wc.lpszClassName = !name ? nullptr : name < 0x10000 ? pointer<char>(name) : class_text.c_str();
    ATOM atom = RegisterClassA(&wc);
    if (atom) {
        atom_procedures[atom] = M32(w + 4);
        if (wc.lpszClassName) class_procedures[wc.lpszClassName] = M32(w + 4);
        GuestClassInfo info = {M32(w), M32(w + 4), M32(w + 8), M32(w + 12), M32(w + 16), M32(w + 20),
                               M32(w + 24), M32(w + 28), M32(w + 32), M32(w + 36)};
        if (M32(w + 36) >= 0x10000) guest_class_by_name[class_key(class_text.c_str())] = info;
        guest_class_by_atom[atom] = info;
    }
    finish(c, atom, 1);
}
static void bridge_GetClassInfoA(Cpu *c)
{
    uint32_t name_arg = argument(c, 1), out = argument(c, 2);
    GuestClassInfo info{};
    bool found = false;
    if (name_arg < 0x10000) {
        auto at = guest_class_by_atom.find(name_arg);
        if (at != guest_class_by_atom.end()) info = at->second, found = true;
    } else {
        auto at = guest_class_by_name.find(class_key(pointer<char>(name_arg)));
        if (at != guest_class_by_name.end()) info = at->second, found = true;
    }
    if (found && out) {
        M32(out) = info.style;
        M32(out + 4) = info.procedure;
        M32(out + 8) = info.cls_extra;
        M32(out + 12) = info.wnd_extra;
        M32(out + 16) = info.instance;
        M32(out + 20) = info.icon;
        M32(out + 24) = info.cursor;
        M32(out + 28) = info.background;
        M32(out + 32) = info.menu;
        M32(out + 36) = info.name;
    }
    finish(c, found ? 1 : 0, 3);
}
static void bridge_CreateWindowExW(Cpu *c)
{
    auto a = [&](size_t i) { return argument(c, i); };
    uint32_t class_arg = a(1);
    std::string class_text = class_arg >= 0x10000 ? narrow(pointer<uint16_t>(class_arg)) : "";
    const char *class_name = class_arg < 0x10000 ? pointer<char>(class_arg) : class_text.c_str();
    if (class_arg < 0x10000) {
        auto found = atom_procedures.find(class_arg);
        creating = found == atom_procedures.end() ? 0 : found->second;
    } else {
        auto found = class_procedures.find(class_text);
        creating = found == class_procedures.end() ? 0 : found->second;
    }
    std::string title_text = a(2) >= 0x10000 ? narrow(pointer<uint16_t>(a(2))) : "";
    const char *title = !a(2) ? nullptr : a(2) < 0x10000 ? pointer<char>(a(2)) : title_text.c_str();
    HWND hwnd = CreateWindowExA(a(0), class_name, title, a(3), static_cast<int>(a(4)), static_cast<int>(a(5)),
        static_cast<int>(a(6)), static_cast<int>(a(7)), take<HWND>(a(8)), take<HMENU>(a(9)), take<HINSTANCE>(a(10)),
        a(11) ? pointer(a(11)) : nullptr);
    if (hwnd && creating) window_procedures.emplace(hwnd, creating);
    finish(c, number_of(hwnd), 12);
}
static void bridge_FindWindowW(Cpu *c)
{
    /* The kit's FindWindowA reports no other window (one app per game); pass the names through the
     * same way so the answer is the same as for the 8-bit call. */
    std::string class_text = argument(c, 0) ? narrow(pointer<uint16_t>(argument(c, 0))) : "";
    std::string title_text = argument(c, 1) ? narrow(pointer<uint16_t>(argument(c, 1))) : "";
    HWND found = FindWindowA(argument(c, 0) ? class_text.c_str() : nullptr, argument(c, 1) ? title_text.c_str() : nullptr);
    finish(c, number_of(found), 2);
}
static void bridge_RegisterDeviceNotificationA(Cpu *c)
{
    log_unimplemented("RegisterDeviceNotificationA", "device notifications are not implemented");
    SetLastError(ERROR_NOT_SUPPORTED);
    finish(c, 0, 3);
}
static void bridge_LockSetForegroundWindow(Cpu *c) { finish(c, 1, 1); } /* one app, so already locked */
static void bridge_GetTextCharsetInfo(Cpu *c)
{
    /* The kit draws its text in the ANSI/Western character set. */
    uint32_t signature = argument(c, 1);
    if (signature) std::memset(&M8(signature), 0, 24); /* FONTSIGNATURE */
    finish(c, 0, 3); /* ANSI_CHARSET */
}
static void bridge_EnumFontFamiliesA(Cpu *c)
{
    log_unimplemented("EnumFontFamiliesA", "font enumeration is not implemented");
    SetLastError(ERROR_NOT_SUPPORTED);
    finish(c, 0, 4);
}
static void bridge_EnumFontFamiliesExA(Cpu *c)
{
    log_unimplemented("EnumFontFamiliesExA", "font enumeration is not implemented");
    SetLastError(ERROR_NOT_SUPPORTED);
    finish(c, 0, 5);
}

template <auto F> static void wide_name(Cpu *c) // LoadIconW and the like: a number or a wide name
{
    uint32_t name = argument(c, 1);
    std::string text = name < 0x10000 ? "" : narrow(pointer<uint16_t>(name));
    finish(c, number_of(F(take<HINSTANCE>(argument(c, 0)), name < 0x10000 ? pointer<char>(name) : text.c_str())), 2);
}
template <int Arguments, uint32_t Result = 0> static void answer(Cpu *c) { finish(c, Result, Arguments); }

// A dialog's own three values have 4 bytes each in the program and 8 in the kit: its answer, its procedure and the program's number.
enum { ANSWER = 0, PROCEDURE = 4, NUMBER_OF_ITS_OWN = 8 };
static bool of_dialog(HWND hwnd, int index) { return (index == ANSWER || index == PROCEDURE || index == NUMBER_OF_ITS_OWN) && kit_window_is_dialog(hwnd); }

static void bridge_GetWindowLongA(Cpu *c)
{
    HWND hwnd = take<HWND>(argument(c, 0));
    int index = static_cast<int>(argument(c, 1));
    LONG_PTR value = 0;
    if (index == GWL_WNDPROC || index == GWLP_WNDPROC) {
        auto found = window_procedures.find(hwnd);
        if (found != window_procedures.end()) value = found->second;
        else if (kit_window_is_dialog(hwnd)) value = DIALOG_TOKEN;
    } else if (of_dialog(hwnd, index)) {
        auto found = dialog_procedures.find(hwnd);
        value = index != PROCEDURE ? GetWindowLongPtrA(hwnd, 2 * index) : found == dialog_procedures.end() ? 0 : found->second;
    } else if (index == GWLP_HINSTANCE) value = GetWindowLongA(hwnd, index) ? number_of(GetModuleHandleA(nullptr)) : 0;
    else value = GetWindowLongA(hwnd, index);
    finish(c, static_cast<uint32_t>(value), 2);
}
static void bridge_SetWindowLongA(Cpu *c)
{
    HWND hwnd = take<HWND>(argument(c, 0));
    int index = static_cast<int>(argument(c, 1));
    uint32_t value = argument(c, 2);
    LONG_PTR before = 0;
    if (index == GWL_WNDPROC || index == GWLP_WNDPROC) {
        bool dialog = kit_window_is_dialog(hwnd);
        auto found = window_procedures.find(hwnd);
        if (found != window_procedures.end()) before = found->second;
        else if (dialog) before = DIALOG_TOKEN;
        if (value == DIALOG_TOKEN && dialog) { // the dialog's own is put back
            window_procedures.erase(hwnd);
            SetWindowLongPtrA(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(kit_dialog_proc));
        } else if (value) {
            window_procedures[hwnd] = value;
            if (dialog) {
                if (!dialog_procedures.count(hwnd)) dialog_procedures[hwnd] = creating;
                SetWindowLongPtrA(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(window_procedure));
            }
        } else {
            window_procedures.erase(hwnd);
            if (dialog) dialog_procedures.erase(hwnd);
        }
    } else if (of_dialog(hwnd, index)) {
        auto found = dialog_procedures.find(hwnd);
        if (index != PROCEDURE) before = SetWindowLongPtrA(hwnd, 2 * index, static_cast<int32_t>(value));
        else if (found != dialog_procedures.end()) before = found->second, found->second = value;
    } else before = SetWindowLongA(hwnd, index, value);
    finish(c, static_cast<uint32_t>(before), 3);
}
static void bridge_CallWindowProcA(Cpu *c)
{
    uint32_t procedure = argument(c, 0);
    if (procedure == DIALOG_TOKEN) {
        UINT message = argument(c, 2);
        Parameters p = from_guest(message, argument(c, 3), argument(c, 4));
        LRESULT result = kit_dialog_proc(take<HWND>(argument(c, 1)), message, p.wparam, p.lparam);
        finish(c, message_result(message, result), 5);
        return;
    }
    finish(c, static_cast<uint32_t>(deliver(procedure, take<HWND>(argument(c, 1)), argument(c, 2), argument(c, 3), argument(c, 4))), 5);
}

BRIDGE_TABLE(guest_bridge_user) {
    OWN(GetTextCharsetInfo), OWN(EnumDisplayMonitors), OWN(GetMonitorInfoA), OWN(CreateDIBitmap), OWN(CreatePatternBrush), {"GetWindowDC", automatic<GetDC>}, {"RegisterClipboardFormatA", bridge_RegisterName},
    // Themes and composed windows are off, as in the classic look.
    {"IsAppThemed", answer<0>}, {"OpenThemeData", answer<2>}, {"CloseThemeData", answer<1>}, {"GetWindowTheme", answer<1>},
    {"GetCurrentThemeName", answer<6, 0x80004005>}, OWN(EnumFontFamiliesA), OWN(EnumFontFamiliesExA),
    OWN(SetWindowsHookExA), OWN(UnhookWindowsHookEx), OWN(CallNextHookEx),
    OWN(GetSysColorBrush),
    {"RegisterClassA", register_class<0>}, {"RegisterClassExA", register_class<4>}, OWN(GetClassInfoA), OWN(CreateWindowExA), OWN(DestroyWindow),
    OWN(DialogBoxParamA), OWN(DialogBoxIndirectParamA), OWN(CreateDialogIndirectParamA), OWN(GetMessageA), OWN(PeekMessageA), OWN(IsDialogMessageA), OWN(TranslateAcceleratorA), {"TranslateAcceleratorW", bridge_TranslateAcceleratorA}, {"LoadAcceleratorsW", wide_name<LoadAcceleratorsA>},
    OWN(TranslateMessage),
    OWN(DispatchMessageA), {"DefWindowProcA", with_message<DefWindowProcA>}, {"SendMessageA", with_message<SendMessageA>},
    {"PostMessageA", with_message<PostMessageA>}, OWN(SendDlgItemMessageA), OWN(SetTimer), OWN(BeginPaint), OWN(EndPaint), OWN(GetObjectA), OWN(wsprintfA),
    {"RegisterClassW", register_class_wide<0>}, {"RegisterClassExW", register_class_wide<4>}, OWN(CreateWindowExW),
    {"PeekMessageW", bridge_PeekMessageA}, {"GetMessageW", bridge_GetMessageA}, {"DispatchMessageW", bridge_DispatchMessageA},
    {"DefWindowProcW", with_message<DefWindowProcA>}, CALL(AdjustWindowRect), OWN(FindWindowW),
    OWN(RegisterDeviceNotificationA), OWN(LockSetForegroundWindow),
    OWN(GetWindowLongA), OWN(SetWindowLongA), OWN(CallWindowProcA),
    {nullptr, nullptr},
};
