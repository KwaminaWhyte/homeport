// Windows with wide text in a 64-bit program. The kit's windows speak in Windows' code page; a procedure that the program gave
// to a wide function gets 16-bit letters, and what it hands on to a wide function is turned back.
#include "bridge64_calls.h"
#include "sent_messages.h"
#include "../../kit/src/window/hooks.h"

#include <list>
#include <unordered_map>

// -- Which procedures are wide --------------------------------------------------------------

static std::unordered_map<uint64_t, bool> procedures;
void procedure_wide64(uint64_t guest, bool wide, bool sure) // sure: from a class. Else the way in which it was first given counts
{
    if (sure) procedures[guest] = wide;
    else procedures.emplace(guest, wide);
}
bool is_wide64(uint64_t guest)
{
    auto found = procedures.find(guest);
    return found != procedures.end() && found->second;
}

// -- Text ---------------------------------------------------------------------------------------

static std::vector<WCHAR> widened(const char *text, int count = -1) // with a zero behind it
{
    if (count < 0) count = static_cast<int>(std::strlen(text));
    std::vector<WCHAR> out(static_cast<size_t>(count) + 1);
    out[static_cast<size_t>(count ? MultiByteToWideChar(CP_ACP, 0, text, count, out.data(), count) : 0)] = 0;
    return out;
}
static std::string narrowed(const WCHAR *text, int count = -1)
{
    if (count < 0) for (count = 0; text[count];) ++count;
    std::string out(static_cast<size_t>(count) * 4, 0);
    out.resize(static_cast<size_t>(count ? WideCharToMultiByte(CP_ACP, 0, text, count, out.data(), static_cast<int>(out.size()), nullptr, nullptr) : 0));
    return out;
}
static size_t length(const WCHAR *text, size_t most)
{
    size_t count = 0;
    while (count < most && text[count]) ++count;
    return count;
}
// Both give how many letters went into the place, which has room for `room` of them.
static LRESULT put_wide(const char *text, size_t count, WCHAR *out, size_t room)
{
    const std::vector<WCHAR> all = widened(text, static_cast<int>(count));
    const size_t made = std::min(length(all.data(), all.size()), room);
    std::memcpy(out, all.data(), made * sizeof(WCHAR));
    return static_cast<LRESULT>(made);
}
static LRESULT put_narrow(const WCHAR *text, size_t count, char *out, size_t room)
{
    const std::string all = narrowed(text, static_cast<int>(count));
    size_t made = 0;
    while (made < all.size()) { // no half of a letter of two bytes
        const size_t next = made + (IsDBCSLeadByte(static_cast<BYTE>(all[made])) && made + 1 < all.size() ? 2 : 1);
        if (next > room) break;
        made = next;
    }
    std::memcpy(out, all.data(), made);
    return static_cast<LRESULT>(made);
}
static WPARAM letter(WPARAM from, bool to_wide)
{
    if (from < 0x80) return from;
    char narrow = static_cast<char>(from);
    WCHAR wide = static_cast<WCHAR>(from);
    if (to_wide) return MultiByteToWideChar(CP_ACP, 0, &narrow, 1, &wide, 1) == 1 ? wide : from;
    return WideCharToMultiByte(CP_ACP, 0, &wide, 1, &narrow, 1, nullptr, nullptr) == 1 ? static_cast<BYTE>(narrow) : '?';
}

// -- What a message carries ------------------------------------------------------------------------

enum : UINT { EM_LINE = 0xc4, LB_TEXT = 0x189, CB_TEXT = 0x148, NO_MESSAGE = 0 };
enum Kind { PLAIN, LETTER, TEXT_IN, TEXT_OUT, CREATED };
static const size_t ANY_LINE = 0x10000; // for a line of a list, whose length the message does not say

static bool holds_data(HWND hwnd, UINT message) // a list that its owner draws, and that keeps numbers in place of text
{
    const bool list = message >= 0x180 && message <= 0x1a2, combo = message >= 0x143 && message <= 0x158;
    if (!list && !combo) return false;
    const LONG_PTR style = GetWindowLongPtrA(hwnd, GWL_STYLE);
    return style & 0x30 && !(style & (list ? 0x40 : 0x200)); // drawn by the owner, has strings
}
static Kind kind_of(HWND hwnd, UINT message, LPARAM lparam)
{
    if (message == WM_CHAR || message == WM_DEADCHAR || message == WM_SYSCHAR) return LETTER;
    if (IS_INTRESOURCE(lparam)) return PLAIN;
    switch (message) {
    case WM_NCCREATE: case WM_CREATE: return CREATED;
    case WM_SETTEXT: case WM_SETTINGCHANGE: case EM_REPLACESEL: return TEXT_IN;
    case CB_ADDSTRING: case 0x14a: case 0x14c: case 0x14d: case 0x158: // add, insert, find, select, find exactly
    case LB_ADDSTRING: case 0x181: case 0x18c: case 0x18f: case 0x1a2: return holds_data(hwnd, message) ? PLAIN : TEXT_IN;
    case WM_GETTEXT: case EM_LINE: return TEXT_OUT;
    case LB_TEXT: case CB_TEXT: return holds_data(hwnd, message) ? PLAIN : TEXT_OUT;
    default: return PLAIN;
    }
}
static size_t room_of(UINT message, WPARAM wparam, const void *place)
{
    return message == WM_GETTEXT ? wparam : message == EM_LINE ? *static_cast<const WORD *>(place) : ANY_LINE;
}

// What is on its way in both forms. Who hands a message on gives the other side its own form again, and no letter is lost.
struct Pair {
    UINT message;
    const void *narrow, *wide;
    WPARAM narrow_w, wide_w; // the rooms
    bool answered;           // the wide place was written, by a procedure of the program
};
static std::list<Pair> pairs;
class Carried {
public:
    Carried(UINT message, const void *narrow, const void *wide, WPARAM narrow_w = 0, WPARAM wide_w = 0)
        : at(pairs.insert(pairs.begin(), {message, narrow, wide, narrow_w, wide_w, false})) {}
    Carried(const Carried &) = delete;
    ~Carried() { pairs.erase(at); }
    bool answered() const { return at->answered; }
private:
    std::list<Pair>::iterator at;
};
static Pair *pair_of(UINT message, const void *Pair::*side, const void *place)
{
    for (Pair &p : pairs) if (p.message == message && p.*side == place) return &p;
    return nullptr;
}

// CREATESTRUCTA and CREATESTRUCTW differ in what their two names point to, and nothing else.
struct Names {
    std::vector<WCHAR> wide[2];
    std::string narrow[2];
    const char *to_wide(const char *from, int i)
    {
        if (IS_INTRESOURCE(from)) return from;
        if (const Pair *known = pair_of(NO_MESSAGE, &Pair::narrow, from)) return static_cast<const char *>(known->wide);
        return reinterpret_cast<const char *>((wide[i] = widened(from)).data());
    }
    const char *to_narrow(const char *from, int i)
    {
        return IS_INTRESOURCE(from) ? from : (narrow[i] = narrowed(reinterpret_cast<const WCHAR *>(from))).c_str();
    }
    CREATESTRUCTA to_wide(CREATESTRUCTA create)
    {
        create.lpszName = to_wide(create.lpszName, 0), create.lpszClass = to_wide(create.lpszClass, 1);
        return create;
    }
};

// -- To the program -------------------------------------------------------------------------------------

static void module_out(UINT message, LPARAM lparam) // the module in the structure
{
    if ((message != WM_CREATE && message != WM_NCCREATE) || !lparam) return;
    auto create = reinterpret_cast<CREATESTRUCTA *>(lparam);
    create->hInstance = reinterpret_cast<HINSTANCE>(module_out64(create->hInstance));
}
LRESULT message_to_program64(uint64_t guest, HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    auto call = [&](WPARAM w, const void *l) {
        const uint64_t words[] = {reinterpret_cast<uint64_t>(hwnd), message, w, reinterpret_cast<uint64_t>(l)};
        return static_cast<LRESULT>(guest_callback64(guest, words, 4).whole);
    };
    module_out(message, lparam);
    const auto place = reinterpret_cast<void *>(lparam);
    const Kind kind = is_wide64(guest) ? kind_of(hwnd, message, lparam) : PLAIN;
    if (kind == LETTER) return call(letter(wparam, true), place);
    if (kind == PLAIN) return call(wparam, place);
    if (Pair *known = pair_of(message, &Pair::narrow, place)) { // it was wide before
        if (kind != TEXT_OUT) return call(wparam, known->wide);
        const auto wide = static_cast<WCHAR *>(const_cast<void *>(known->wide));
        const LRESULT count = call(known->wide_w, wide);
        known->answered = true;
        if (count >= 0 && message == WM_GETTEXT && known->narrow_w) static_cast<char *>(place)[put_narrow(wide, length(wide, known->wide_w), static_cast<char *>(place), known->narrow_w - 1)] = 0;
        return count;
    }
    if (kind == TEXT_IN) {
        const std::vector<WCHAR> text = widened(static_cast<const char *>(place));
        const Carried held(message, place, text.data());
        return call(wparam, text.data());
    }
    if (kind == CREATED) {
        Names names;
        const CREATESTRUCTA wide = names.to_wide(*static_cast<const CREATESTRUCTA *>(place));
        const Carried held(message, place, &wide);
        return call(wparam, &wide);
    }
    const size_t room = room_of(message, wparam, place), end = message != EM_LINE; // EM_GETLINE writes no zero
    std::vector<WCHAR> text(std::max<size_t>(room, 1) + 1);
    if (message == EM_LINE) text[0] = static_cast<WCHAR>(room);
    const Carried held(message, place, text.data(), wparam, wparam);
    const LRESULT count = call(wparam, text.data());
    if (count < 0 || !room) return count;
    const LRESULT made = put_narrow(text.data(), length(text.data(), std::min(static_cast<size_t>(count), room)), static_cast<char *>(place), room - end);
    if (end) static_cast<char *>(place)[made] = 0;
    return made;
}

// -- From the program --------------------------------------------------------------------------------------

template <class Call> static LRESULT from_program(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam, Call call)
{
    const Kind kind = kind_of(hwnd, message, lparam);
    const auto place = reinterpret_cast<void *>(lparam);
    auto with = [&](WPARAM w, const void *l) { return static_cast<LRESULT>(call(w, reinterpret_cast<LPARAM>(l))); };
    if (kind == LETTER) return with(letter(wparam, false), place);
    if (kind == PLAIN) return with(wparam, place);
    const Pair *known = pair_of(message, &Pair::wide, place);
    if (known && kind != TEXT_OUT) return with(wparam, known->narrow);
    if (kind == TEXT_IN) {
        const std::string text = narrowed(static_cast<const WCHAR *>(place));
        const Carried held(message, text.c_str(), place);
        return with(wparam, text.c_str());
    }
    if (kind == CREATED) {
        Names names;
        CREATESTRUCTA create = *static_cast<const CREATESTRUCTA *>(place);
        create.lpszName = names.to_narrow(create.lpszName, 0), create.lpszClass = names.to_narrow(create.lpszClass, 1);
        const Carried held(message, &create, place);
        return with(wparam, &create);
    }
    const size_t room = room_of(message, wparam, place), end = message != EM_LINE;
    if (!room) return with(wparam, place);
    CPINFO page = {};
    const size_t bytes = room * (GetCPInfo(CP_ACP, &page) ? std::max<size_t>(page.MaxCharSize, 1) : 1);
    std::vector<char> own(known ? 0 : bytes + 2);
    char *narrow = known ? static_cast<char *>(const_cast<void *>(known->narrow)) : own.data();
    const WPARAM narrow_w = known ? known->narrow_w : message == WM_GETTEXT ? bytes : wparam;
    if (message == EM_LINE) *reinterpret_cast<WORD *>(narrow) = static_cast<WORD>(known ? room : std::min<size_t>(bytes, 0xffff));
    const Carried held(message, narrow, place, narrow_w, wparam);
    const LRESULT count = with(narrow_w, narrow);
    if (held.answered() || count < 0) return count;
    const LRESULT made = put_wide(narrow, end ? std::strlen(narrow) : static_cast<size_t>(count), static_cast<WCHAR *>(place), room - end);
    if (end) static_cast<WCHAR *>(place)[made] = 0;
    return made;
}

static LRESULT send_wide(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
    { return from_program(hwnd, message, wparam, lparam, [&](WPARAM w, LPARAM l) { return SendMessageA(hwnd, message, w, l); }); }
static LRESULT own_SendMessageW(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) { return at_its_thread(hwnd, [=] { return send_wide(hwnd, message, wparam, lparam); }); }
static BOOL own_SendNotifyMessageW(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
    { return later_at_its_thread(hwnd, [=] { return send_wide(hwnd, message, wparam, lparam); }), IsWindow(hwnd); }
static LRESULT own_DefWindowProcW(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
    { return from_program(hwnd, message, wparam, lparam, [&](WPARAM w, LPARAM l) { return DefWindowProcA(hwnd, message, w, l); }); }
static LRESULT own_DefDlgProcW(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
    { return from_program(hwnd, message, wparam, lparam, [&](WPARAM w, LPARAM l) { return DefDlgProcA(hwnd, message, w, l); }); }
static LRESULT own_DefMDIChildProcW(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
    { return from_program(hwnd, message, wparam, lparam, [&](WPARAM w, LPARAM l) { return DefMDIChildProcA(hwnd, message, w, l); }); }
static LRESULT own_DefFrameProcW(HWND hwnd, HWND client, UINT message, WPARAM wparam, LPARAM lparam)
    { return from_program(hwnd, message, wparam, lparam, [&](WPARAM w, LPARAM l) { return DefFrameProcA(hwnd, client, message, w, l); }); }
static LRESULT own_CallWindowProcW(uint64_t procedure, HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
    { return from_program(hwnd, message, wparam, lparam, [&](WPARAM w, LPARAM l) { return CallWindowProcA(entry64<WNDPROC>(procedure), hwnd, message, w, l); }); }

// The program may name one of Windows' wide procedures in a class or to CallWindowProc. The kit calls what stands for it with its own
// 8-bit text, and the program finds the address that it gave.
template <auto Procedure> static LRESULT CALLBACK in_place(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) { return Procedure(hwnd, message, wparam, lparam); }
WNDPROC procedure_of_windows64(uint64_t guest)
{
    static const struct { uint64_t wide; WNDPROC narrow; } all[] = {
        {reinterpret_cast<uint64_t>(own_DefWindowProcW), in_place<DefWindowProcA>}, {reinterpret_cast<uint64_t>(own_DefDlgProcW), in_place<DefDlgProcA>},
        {reinterpret_cast<uint64_t>(own_DefMDIChildProcW), in_place<DefMDIChildProcA>}};
    for (const auto &one : all) {
        if (one.wide != guest) continue;
        entry_made64(reinterpret_cast<const void *>(one.narrow), guest);
        procedure_wide64(guest, true, true);
        return one.narrow;
    }
    return reinterpret_cast<WNDPROC>(guest);
}
static LRESULT own_SendDlgItemMessageW(HWND dialog, int id, UINT message, WPARAM wparam, LPARAM lparam) { return own_SendMessageW(GetDlgItem(dialog, id), message, wparam, lparam); }
static LRESULT own_SendMessageTimeoutW(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam, UINT flags, UINT milliseconds, uint64_t *result)
{
    LRESULT value = 0;
    if (!in_time_at_its_thread(hwnd, flags, milliseconds, &value, [=] { return send_wide(hwnd, message, wparam, lparam); })) return 0;
    if (result) *result = static_cast<uint64_t>(value);
    return 1;
}
static BOOL own_SetWindowTextW(HWND hwnd, const WCHAR *text) { return own_SendMessageW(hwnd, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(text)) != 0; }
static int own_GetWindowTextW(HWND hwnd, WCHAR *text, int size)
{
    if (!text || size <= 0) return 0;
    *text = 0;
    return static_cast<int>(own_SendMessageW(hwnd, WM_GETTEXT, static_cast<WPARAM>(size), reinterpret_cast<LPARAM>(text)));
}
static HWND own_CreateWindowExW(DWORD ex_style, const WCHAR *type, const WCHAR *title, DWORD style, int x, int y, int width, int height, HWND parent, HMENU menu,
                                HINSTANCE module, void *parameter)
{
    Names names;
    const char *const narrow_type = names.to_narrow(reinterpret_cast<const char *>(type), 1), *const narrow_title = names.to_narrow(reinterpret_cast<const char *>(title), 0);
    const Carried held_type(NO_MESSAGE, narrow_type, type), held_title(NO_MESSAGE, narrow_title, title);
    return CreateWindowExA(ex_style, narrow_type, narrow_title, style, x, y, width, height, parent, menu, module, parameter);
}

// Letters wait in the queue as the kit made them.
static BOOL letter_out(BOOL there, MSG *message)
{
    if (there > 0 && kind_of(message->hwnd, message->message, 0) == LETTER) message->wParam = letter(message->wParam, true);
    return there;
}
static MSG letter_in(MSG message)
{
    if (kind_of(message.hwnd, message.message, 0) == LETTER) message.wParam = letter(message.wParam, false);
    return message;
}
static BOOL own_GetMessageW(MSG *message, HWND hwnd, UINT first, UINT last) { return letter_out(GetMessageA(message, hwnd, first, last), message); }
static BOOL own_PeekMessageW(MSG *message, HWND hwnd, UINT first, UINT last, UINT flags) { return letter_out(PeekMessageA(message, hwnd, first, last, flags), message); }
static BOOL own_PostMessageW(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
    { return PostMessageA(hwnd, message, kind_of(hwnd, message, 0) == LETTER ? letter(wparam, false) : wparam, lparam); }
static LRESULT own_DispatchMessageW(const MSG *message) { const MSG m = letter_in(*message); return DispatchMessageA(&m); }
static BOOL own_IsDialogMessageW(HWND dialog, MSG *message) { MSG m = letter_in(*message); return IsDialogMessageA(dialog, &m); }
static int own_TranslateAcceleratorW(HWND hwnd, HACCEL keys, MSG *message) { MSG m = letter_in(*message); return TranslateAcceleratorA(hwnd, keys, &m); }

static BOOL own_IsWindowUnicode(HWND hwnd) { return is_wide64(entry_guest64(reinterpret_cast<const void *>(GetWindowLongPtrA(hwnd, GWLP_WNDPROC)))); }

// -- Hooks ----------------------------------------------------------------------------------------------------

// The kit calls the hooks for messages itself, and one of its own when a window is made. CallNextHookEx finds nothing after those.
struct WindowHook { uint64_t handle; HOOKPROC procedure; bool wide; };
static std::vector<WindowHook> window_hooks;
static std::list<std::pair<DWORD, uint64_t>> running_hooks; // of each thread, the last one first
struct Notice { CREATESTRUCTA *create; HWND after; };
static LRESULT call_hook(const WindowHook hook, int code, WPARAM wparam, LPARAM lparam)
{
    if (code == HCBT_CREATEWND) // the same notice in the form that this hook asked for
        if (const Pair *known = pair_of(HCBT_CREATEWND, hook.wide ? &Pair::narrow : &Pair::wide, reinterpret_cast<const void *>(lparam)))
            lparam = reinterpret_cast<LPARAM>(hook.wide ? known->wide : known->narrow);
    const auto here = running_hooks.insert(running_hooks.begin(), {GetCurrentThreadId(), hook.handle});
    const LRESULT result = hook.procedure(code, wparam, lparam);
    running_hooks.erase(here);
    return result;
}
static int window_made(HWND hwnd, const CREATESTRUCTA *from)
{
    if (window_hooks.empty()) return 0;
    Names names;
    CREATESTRUCTA narrow = *from;
    narrow.hInstance = reinterpret_cast<HINSTANCE>(module_out64(narrow.hInstance));
    CREATESTRUCTA wide = names.to_wide(narrow);
    Notice notice = {&narrow, nullptr}, wide_notice = {&wide, nullptr};
    const Carried held(HCBT_CREATEWND, &notice, &wide_notice);
    return static_cast<int>(call_hook(window_hooks.back(), HCBT_CREATEWND, reinterpret_cast<WPARAM>(hwnd), reinterpret_cast<LPARAM>(&notice)));
}
static uint64_t set_hook(int id, HOOKPROC procedure, DWORD thread, bool wide)
{
    static uint64_t next = 0x7500;
    if (id != WH_CBT || !procedure) return reinterpret_cast<uint64_t>(SetWindowsHookExA(id, procedure, nullptr, thread));
    window_hooks.push_back({next, procedure, wide});
    kit_cbt_hook = window_made;
    return next++;
}
static uint64_t own_SetWindowsHookExA(int id, HOOKPROC procedure, uint64_t, DWORD thread) { return set_hook(id, procedure, thread, false); }
static uint64_t own_SetWindowsHookExW(int id, HOOKPROC procedure, uint64_t, DWORD thread) { return set_hook(id, procedure, thread, true); }
static BOOL own_UnhookWindowsHookEx(uint64_t handle)
{
    for (size_t i = 0; i < window_hooks.size(); ++i) {
        if (window_hooks[i].handle != handle) continue;
        window_hooks.erase(window_hooks.begin() + static_cast<ptrdiff_t>(i));
        if (window_hooks.empty()) kit_cbt_hook = nullptr;
        return TRUE;
    }
    return UnhookWindowsHookEx(reinterpret_cast<HHOOK>(handle));
}
// Windows takes no notice of the handle: the next one is the one before the hook that runs.
static LRESULT own_CallNextHookEx(uint64_t handle, int code, WPARAM wparam, LPARAM lparam)
{
    for (const auto &[thread, running] : running_hooks) {
        if (thread != GetCurrentThreadId()) continue;
        for (size_t i = 1; i < window_hooks.size(); ++i) if (window_hooks[i].handle == running) return call_hook(window_hooks[i - 1], code, wparam, lparam);
        return 0;
    }
    return CallNextHookEx(reinterpret_cast<HHOOK>(handle), code, wparam, lparam);
}

BRIDGE_TABLE64(guest_wide64) {
    OWN64(SendMessageW), OWN64(DefWindowProcW), OWN64(DefDlgProcW), OWN64(DefMDIChildProcW), OWN64(DefFrameProcW), OWN64(CallWindowProcW),
    OWN64(SendDlgItemMessageW), OWN64(SendMessageTimeoutW), OWN64(SendNotifyMessageW), OWN64(SetWindowTextW), OWN64(GetWindowTextW), OWN64(CreateWindowExW), OWN64(GetMessageW),
    OWN64(PeekMessageW), OWN64(PostMessageW), OWN64(DispatchMessageW), OWN64(IsDialogMessageW), OWN64(TranslateAcceleratorW), OWN64(IsWindowUnicode),
    OWN64(SetWindowsHookExA), OWN64(SetWindowsHookExW), OWN64(UnhookWindowsHookEx), OWN64(CallNextHookEx), {nullptr, nullptr, nullptr},
};
