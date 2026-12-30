// Windows, messages, dialogs and painting. The program's own procedures run behind one procedure on the kit's side.
#include "threads.h"
#include "bridge_windows.h"
#include "../../kit/src/window/kit.h"
#include "../../kit/src/window/hooks.h"
#include "../../kit/src/compat/gdi_native.h"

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
struct Hook { int id; uint32_t procedure, thread; };
static std::map<uint32_t, Hook> hooks;
static uint32_t next_hook = 0x7500;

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
        give_message(block, *message, false);
        std::memcpy(before, &M8(block), 28);
        result = call_hook_before(next_hook, id, c, w, block);
        if (std::memcmp(before, &M8(block), 28)) *message = message_at(block, false);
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
static std::string formatted(const char *f, uint32_t next)
{
    std::string out;
    auto value = [&next] { next += 4; return M32(next - 4); };
    for (; *f; ++f) {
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
        uint64_t value64 = value();
        if (long_long) value64 |= static_cast<uint64_t>(value()) << 32;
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
    return out;
}
// wsprintf takes its arguments from the program's stack, and the program removes them. wvsprintf gets their address.
static void bridge_wsprintfA(Cpu *c)
{
    std::string out = formatted(pointer<char>(argument(c, 1)), c->esp + 12);
    std::memcpy(&M8(argument(c, 0)), out.c_str(), out.size() + 1);
    c->eax = static_cast<uint32_t>(out.size());
    c->esp += 4;
}
static void bridge_wvsprintfA(Cpu *c)
{
    std::string out = formatted(pointer<char>(argument(c, 1)), argument(c, 2));
    std::memcpy(&M8(argument(c, 0)), out.c_str(), out.size() + 1);
    finish(c, out.size(), 3);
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
    if (argument(c, 2) & 4 && kit_dib_is_packed(info)) {
        HGDIOBJ old = SelectObject(memory, bitmap);
        SetDIBitsToDevice(memory, 0, 0, static_cast<DWORD>(width), static_cast<DWORD>(height), 0, 0, 0, static_cast<UINT>(height), pointer(argument(c, 3)), info, argument(c, 5));
        SelectObject(memory, old);
    } else if (argument(c, 2) & 4) { // CBM_INIT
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
static void get_monitor_info_wide(Cpu *c) // the longer kind has the screen's name after it
{
    uint32_t out = argument(c, 1), size = M32(out);
    bridge_GetMonitorInfoA(c);
    if (size >= 104) put_wide("\\\\.\\DISPLAY1", out + 40, 32);
}
static void bridge_FindWindowW(Cpu *c)
{
    /* The kit's FindWindowA reports no other window (one app per game); pass the names through the
     * same way so the answer is the same as for the 8-bit call. */
    std::string class_text = argument(c, 0) ? ansi_text(argument(c, 0)) : "";
    std::string title_text = argument(c, 1) ? ansi_text(argument(c, 1)) : "";
    HWND found = FindWindowA(argument(c, 0) ? class_text.c_str() : nullptr, argument(c, 1) ? title_text.c_str() : nullptr);
    finish(c, number_of(found), 2);
}
static void bridge_RegisterDeviceNotificationA(Cpu *c)
{
    // It is taken, and nothing ever comes: controllers are asked for again and again anyway.
    if (!argument(c, 0) || !argument(c, 1)) SetLastError(ERROR_INVALID_PARAMETER);
    finish(c, argument(c, 0) && argument(c, 1) ? 0xde71ce : 0, 3);
}
static void bridge_DisableProcessWindowsGhosting(Cpu *c) { finish(c, 0, 0); } /* Windows' own picture of a window whose program stands still */
static void bridge_LockSetForegroundWindow(Cpu *c) { finish(c, 1, 1); } /* one app, so already locked */
static void bridge_GetTextCharsetInfo(Cpu *c)
{
    uint32_t signature = argument(c, 1);
    if (signature) std::memset(&M8(signature), 0, 24); /* FONTSIGNATURE */
    TEXTMETRICA metrics;
    const bool own = kit_own_page() && GetTextMetricsA(take<HDC>(argument(c, 0)), &metrics); /* else all is western: ANSI_CHARSET */
    finish(c, own ? metrics.tmCharSet : 0, 3);
}
template <auto F> static void wide_name(Cpu *c) // LoadIconW and the like: a number or a wide name
{
    uint32_t name = argument(c, 1);
    std::string text = name < 0x10000 ? "" : ansi_text(name);
    finish(c, number_of(F(take<HINSTANCE>(argument(c, 0)), name < 0x10000 ? pointer<char>(name) : text.c_str())), 2);
}
template <int Arguments, uint32_t Result = 0> static void answer(Cpu *c) { finish(c, Result, Arguments); }

BRIDGE_TABLE(guest_bridge_user) {
    OWN(GetTextCharsetInfo), OWN(EnumDisplayMonitors), OWN(GetMonitorInfoA), {"GetMonitorInfoW", get_monitor_info_wide}, OWN(CreateDIBitmap), {"GetWindowDC", automatic<GetDC>}, {"RegisterClipboardFormatA", bridge_RegisterName},
    // Themes and composed windows are off, as in the classic look.
    {"IsAppThemed", answer<0>}, {"OpenThemeData", answer<2>}, {"CloseThemeData", answer<1>}, {"GetWindowTheme", answer<1>},
    {"GetCurrentThemeName", answer<6, 0x80004005>}, {"EnableThemeDialogTexture", answer<2, 0x80004001 /* E_NOTIMPL */>},
    OWN(SetWindowsHookExA), {"SetWindowsHookExW", bridge_SetWindowsHookExA}, OWN(UnhookWindowsHookEx), OWN(CallNextHookEx),
    OWN(GetSysColorBrush), {"LoadAcceleratorsW", wide_name<LoadAcceleratorsA>}, {"LoadIconW", wide_name<LoadIconA>}, {"LoadCursorW", wide_name<LoadCursorA>},
    {"LoadBitmapW", wide_name<LoadBitmapA>}, {"LoadMenuW", wide_name<LoadMenuA>},
    OWN(BeginPaint), OWN(EndPaint), OWN(wsprintfA), OWN(wvsprintfA), CALL(AdjustWindowRect), OWN(FindWindowW),
    OWN(DisableProcessWindowsGhosting), OWN(RegisterDeviceNotificationA), {"RegisterDeviceNotificationW", bridge_RegisterDeviceNotificationA}, {"UnregisterDeviceNotification", [](Cpu *c) { finish(c, argument(c, 0) == 0xde71ce, 1); }}, OWN(LockSetForegroundWindow),
    {nullptr, nullptr},
};
