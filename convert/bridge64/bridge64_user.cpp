// Windows, dialogs and drawing for a 64-bit program, where the kit's own function will not do as it is: structures that
// hold a function or the module of the program, the wide forms that the kit lacks, and calls that it does not have at all.
#include "bridge64_calls.h"
#include "format64.h"
#include "threads64.h"
#include "../../kit/src/window/hooks.h"
#include "../../kit/src/window/kit.h"

#include <cstdlib>
#include <map>
#include <unordered_map>

extern "C" void kit_thread_ended(DWORD thread); // kit/src/window/window_tree.c
extern "C" LRESULT CALLBACK kit_dialog_proc(HWND, UINT, WPARAM, LPARAM);
extern "C" void kit_key(WPARAM code, bool down, bool repeat);

enum { NO_CLASS = 1411 }; // ERROR_CLASS_DOES_NOT_EXIST
static BOOL fails(DWORD error) { return SetLastError(error), FALSE; }
// A name for the kit's 8-bit functions, or the number that stands in its place.
struct Name {
    std::string text;
    const char *plain;
    explicit Name(const WCHAR *wide) : text(IS_INTRESOURCE(wide) ? "" : narrow64(wide)), plain(IS_INTRESOURCE(wide) ? reinterpret_cast<const char *>(wide) : text.c_str()) {}
};

// -- Classes ------------------------------------------------------------------------------

// The program's own description of each class, for GetClassInfo. The wide structure is the same but for its text.
static std::map<std::string, WNDCLASSEXA> classes;
static std::string lower(std::string text)
{
    for (char &c : text) c = static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c);
    return text;
}
static std::string class_key(const char *name) { return IS_INTRESOURCE(name) ? "#" + std::to_string(reinterpret_cast<uintptr_t>(name)) : lower(name); }
static std::string class_key(const WCHAR *name) { return IS_INTRESOURCE(name) ? class_key(reinterpret_cast<const char *>(name)) : lower(narrow64(name)); }
template <class C> static ATOM made_class(C wc, const void *whole, ATOM (*make)(const C *))
{
    WNDCLASSEXA known = {};
    std::memcpy(static_cast<void *>(&known), whole, sizeof known);
    wc.lpfnWndProc = entry64(wc.lpfnWndProc), wc.hInstance = module_in64(reinterpret_cast<uint64_t>(wc.hInstance));
    const uint64_t guest = reinterpret_cast<uint64_t>(known.lpfnWndProc);
    const ATOM atom = make(&wc);
    if (atom && guest_module_at64(guest) >= 0) procedure_wide64(guest, std::is_same_v<C, WNDCLASSW> || std::is_same_v<C, WNDCLASSEXW>, true);
    if (atom) classes[class_key(wc.lpszClassName)] = known, classes["#" + std::to_string(atom)] = known;
    return atom;
}
template <class C> static ATOM made_small_class(const C *wc, ATOM (*make)(const C *)) // without the size in front and the small icon
{
    WNDCLASSEXA whole = {};
    whole.cbSize = sizeof whole, whole.style = wc->style;
    std::memcpy(static_cast<void *>(&whole.lpfnWndProc), &wc->lpfnWndProc, sizeof *wc - offsetof(C, lpfnWndProc));
    return made_class(*wc, &whole, make);
}
static ATOM own_RegisterClassA(const WNDCLASSA *wc) { return made_small_class(wc, RegisterClassA); }
static ATOM own_RegisterClassW(const WNDCLASSW *wc) { return made_small_class(wc, RegisterClassW); }
static ATOM own_RegisterClassExA(const WNDCLASSEXA *wc) { return made_class(*wc, wc, RegisterClassExA); }
static ATOM own_RegisterClassExW(const WNDCLASSEXW *wc) { return made_class(*wc, wc, RegisterClassExW); }
template <class T> static BOOL class_info(const T *name, void *out, bool small)
{
    auto found = classes.find(class_key(name));
    if (found == classes.end()) return fails(NO_CLASS);
    const WNDCLASSEXA &c = found->second;
    if (!small) return std::memcpy(out, &c, sizeof c), TRUE;
    auto to = static_cast<WNDCLASSA *>(out);
    to->style = c.style;
    std::memcpy(static_cast<void *>(&to->lpfnWndProc), &c.lpfnWndProc, sizeof *to - offsetof(WNDCLASSA, lpfnWndProc));
    return TRUE;
}
static BOOL own_GetClassInfoA(uint64_t, const char *name, void *out) { return class_info(name, out, true); }
static BOOL own_GetClassInfoW(uint64_t, const WCHAR *name, void *out) { return class_info(name, out, true); }
static BOOL own_GetClassInfoExA(uint64_t, const char *name, void *out) { return class_info(name, out, false); }
static BOOL own_GetClassInfoExW(uint64_t, const WCHAR *name, void *out) { return class_info(name, out, false); }
static BOOL own_UnregisterClassA(const char *name, uint64_t) { return classes.erase(class_key(name)) ? TRUE : fails(NO_CLASS); } // the kit keeps it
static BOOL own_UnregisterClassW(const WCHAR *name, uint64_t) { return classes.erase(class_key(name)) ? TRUE : fails(NO_CLASS); }

// -- What a window keeps -----------------------------------------------------------------------

static uint64_t procedure_out(LONG_PTR value) // the program calls one of the kit's own directly, or through CallWindowProc
{
    auto procedure = reinterpret_cast<WNDPROC>(value);
    const uint64_t guest = entry_guest64(reinterpret_cast<const void *>(procedure));
    if (guest && guest == static_cast<uint64_t>(value) && guest_module_at64(guest) < 0 && !guest_may_step64(guest)) // nor a thunk that the program wrote
        guest_know64(guest, [](Cpu64 *c, uint64_t target) { call_function64(c, reinterpret_cast<WNDPROC>(target)); }, "a window procedure of Windows");
    return guest;
}
static bool holds_procedure(HWND hwnd, int index) { return index == GWLP_WNDPROC || (index == DWLP_DLGPROC && kit_window_is_dialog(hwnd)); }
static LONG_PTR own_GetWindowLongPtrA(HWND hwnd, int index)
{
    const LONG_PTR value = GetWindowLongPtrA(hwnd, index);
    if (holds_procedure(hwnd, index)) return static_cast<LONG_PTR>(procedure_out(value));
    return index == GWLP_HINSTANCE ? static_cast<LONG_PTR>(module_out64(reinterpret_cast<HINSTANCE>(value))) : value;
}
template <bool Wide> static LONG_PTR set_window_long(HWND hwnd, int index, LONG_PTR value)
{
    if (!holds_procedure(hwnd, index)) return SetWindowLongPtrA(hwnd, index, value);
    const auto guest = static_cast<uint64_t>(value);
    if (guest_module_at64(guest) >= 0) procedure_wide64(guest, Wide, false);
    const LONG_PTR entry = index == GWLP_WNDPROC ? reinterpret_cast<LONG_PTR>(entry64<WNDPROC>(guest)) : reinterpret_cast<LONG_PTR>(entry64<DLGPROC>(guest));
    return static_cast<LONG_PTR>(procedure_out(SetWindowLongPtrA(hwnd, index, entry)));
}
// The windows of a thread that ends go with it. The program hears nothing of that, as the thread its procedures would run on has
// gone. One of the kit's controls that the program watched has to give its memory back all the same.
static bool of_the_program(LONG_PTR procedure)
{
    const uint64_t guest = entry_guest64(reinterpret_cast<const void *>(procedure));
    return guest && (guest_module_at64(guest) >= 0 || guest_may_step64(guest));
}
static BOOL CALLBACK hears_no_more(HWND hwnd, LPARAM thread)
{
    if (GetWindowThreadProcessId(hwnd, nullptr) == static_cast<DWORD>(thread)) {
        const LONG_PTR kind = static_cast<LONG_PTR>(GetClassLongPtrA(hwnd, GCLP_WNDPROC));
        if (kit_window_is_dialog(hwnd)) SetWindowLongPtrA(hwnd, DWLP_DLGPROC, 0);
        if (of_the_program(GetWindowLongPtrA(hwnd, GWLP_WNDPROC))) SetWindowLongPtrA(hwnd, GWLP_WNDPROC, of_the_program(kind) ? reinterpret_cast<LONG_PTR>(DefWindowProcA) : kind);
    }
    if (!(GetWindowLongPtrA(hwnd, GWL_STYLE) & WS_CHILD)) EnumChildWindows(hwnd, hears_no_more, thread);
    return TRUE;
}
void thread_windows_end(uint32_t thread)
{
    EnumWindows(hears_no_more, thread);
    kit_thread_ended(thread);
}
static LONG own_GetWindowLongA(HWND hwnd, int index) { return static_cast<LONG>(GetWindowLongA(hwnd, index)); }
static LONG own_SetWindowLongA(HWND hwnd, int index, LONG value) { return static_cast<LONG>(SetWindowLongA(hwnd, index, value)); }
static uint64_t own_GetClassLongPtrA(HWND hwnd, int index)
{
    const ULONG_PTR value = GetClassLongPtrA(hwnd, index);
    return index == GCLP_WNDPROC ? procedure_out(static_cast<LONG_PTR>(value)) : value;
}
template <bool Wide> static uint64_t set_class_long(HWND hwnd, int index, LONG_PTR value)
{
    if (index != GCLP_WNDPROC) return SetClassLongPtrA(hwnd, index, value);
    if (guest_module_at64(static_cast<uint64_t>(value)) >= 0) procedure_wide64(static_cast<uint64_t>(value), Wide, false);
    return procedure_out(static_cast<LONG_PTR>(SetClassLongPtrA(hwnd, index, reinterpret_cast<LONG_PTR>(entry64<WNDPROC>(static_cast<uint64_t>(value))))));
}
static DWORD own_GetClassLongA(HWND hwnd, int index) { return static_cast<DWORD>(GetClassLongPtrA(hwnd, index)); }
static DWORD own_SetClassLongA(HWND hwnd, int index, LONG value) { return static_cast<DWORD>(SetClassLongPtrA(hwnd, index, value)); }
static std::map<std::pair<HWND, std::string>, HANDLE> properties;
static BOOL own_SetPropA(HWND hwnd, const char *name, HANDLE value) { return properties[{hwnd, class_key(name)}] = value, TRUE; }
static HANDLE own_GetPropA(HWND hwnd, const char *name)
{
    auto found = properties.find({hwnd, class_key(name)});
    return found == properties.end() ? nullptr : found->second;
}
static HANDLE own_RemovePropA(HWND hwnd, const char *name)
{
    HANDLE before = own_GetPropA(hwnd, name);
    properties.erase({hwnd, class_key(name)});
    return before;
}
static BOOL own_SetPropW(HWND hwnd, const WCHAR *name, HANDLE value) { return own_SetPropA(hwnd, Name(name).plain, value); }
static HANDLE own_GetPropW(HWND hwnd, const WCHAR *name) { return own_GetPropA(hwnd, Name(name).plain); }
static HANDLE own_RemovePropW(HWND hwnd, const WCHAR *name) { return own_RemovePropA(hwnd, Name(name).plain); }

// -- Messages and timers ----------------------------------------------------------------------

static UINT_PTR own_SetTimer(HWND hwnd, UINT_PTR id, UINT elapse, TIMERPROC procedure) { return SetTimer(hwnd, id, elapse, procedure); }
static UINT_PTR own_SetCoalescableTimer(HWND hwnd, UINT_PTR id, UINT elapse, TIMERPROC procedure, ULONG) { return SetTimer(hwnd, id, elapse, procedure); }
static LRESULT own_CallWindowProcA(uint64_t procedure, HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
    { return CallWindowProcA(entry64<WNDPROC>(procedure), hwnd, message, wparam, lparam); }
static LRESULT own_SendMessageTimeoutA(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam, UINT, UINT, uint64_t *result)
{
    const LRESULT value = SendMessageA(hwnd, message, wparam, lparam);
    if (result) *result = static_cast<uint64_t>(value);
    return 1;
}
static LONG own_GetMessageTime() { return static_cast<LONG>(GetTickCount()); }
static DWORD own_GetMessagePos()
{
    POINT p = {};
    GetCursorPos(&p);
    return static_cast<DWORD>((p.x & 0xffff) | p.y << 16);
}
static LPARAM own_GetMessageExtraInfo() { return 0; }
static UINT own_RegisterWindowMessageW(const WCHAR *name) { return RegisterWindowMessageA(Name(name).plain); }
static UINT own_RegisterClipboardFormatA(const char *name) { return RegisterWindowMessageA(name); } // they share their numbers
static BOOL own_OpenClipboard(HWND) { return fails(ERROR_ACCESS_DENIED); }
static BOOL own_CloseClipboard() { return fails(ERROR_ACCESS_DENIED); }
static BOOL own_EmptyClipboard() { return fails(ERROR_ACCESS_DENIED); }
static HANDLE own_GetClipboardData(UINT) { return nullptr; }
static HANDLE own_SetClipboardData(UINT, HANDLE) { return nullptr; }
static BOOL own_IsClipboardFormatAvailable(UINT) { return FALSE; }
static void own_keybd_event(BYTE key, BYTE, DWORD flags, uint64_t) { kit_key(key, !(flags & 2), false); }

// -- Dialogs with wide names, and windows around others --------------------------------------------------

static HWND own_CreateDialogParamW(HINSTANCE module, const WCHAR *name, HWND owner, DLGPROC procedure, LPARAM parameter)
    { return CreateDialogParamA(module, Name(name).plain, owner, procedure, parameter); }
static HWND own_FindWindowW(const WCHAR *type, const WCHAR *title) { return FindWindowA(type ? Name(type).plain : nullptr, title ? Name(title).plain : nullptr); }
static DWORD own_GetWindowThreadProcessId(HWND, DWORD *process) { return process ? *process = GetCurrentProcessId() : 0, GetCurrentThreadId(); }
static HWND own_GetWindow(HWND, UINT) { return nullptr; } // the kit does not tell which windows it has
static HWND own_GetTopWindow(HWND) { return nullptr; }
static HWND own_GetAncestor(HWND hwnd, UINT how)
{
    if (how == 1 /* GA_PARENT */) return GetParent(hwnd);
    for (HWND up = GetParent(hwnd); up; up = GetParent(up)) hwnd = up;
    return hwnd;
}
static BOOL own_IsChild(HWND parent, HWND hwnd)
{
    while (hwnd && (hwnd = GetParent(hwnd)) != parent) {}
    return hwnd != nullptr;
}
static BOOL own_IsZoomed(HWND) { return FALSE; }
static BOOL own_BringWindowToTop(HWND hwnd) { return SetForegroundWindow(hwnd); }
static int own_MapWindowPoints(HWND from, HWND to, POINT *points, UINT count)
{
    POINT start = {}, now = {};
    for (UINT i = 0; i < count; ++i) {
        if (!i) start = points[0];
        if (from) ClientToScreen(from, &points[i]);
        if (to) ScreenToClient(to, &points[i]);
        if (!i) now = points[0];
    }
    return static_cast<int>(static_cast<DWORD>(((now.x - start.x) & 0xffff) | (now.y - start.y) << 16));
}
static BOOL own_RedrawWindow(HWND hwnd, const RECT *rect, HRGN, UINT flags)
{
    const BOOL done = flags & 1 ? InvalidateRect(hwnd, rect, (flags & 4) != 0) : TRUE; // RDW_INVALIDATE, RDW_ERASE
    if (flags & 0x100) UpdateWindow(hwnd);                                           // RDW_UPDATENOW
    return done;
}
static BOOL own_GetClipCursor(RECT *out) { return SetRect(out, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)); }
static BOOL own_GetCursorInfo(void *info) // its size, whether it shows, the cursor and its place
{
    auto out = static_cast<DWORD *>(info);
    HCURSOR cursor = GetCursor();
    out[1] = cursor != nullptr, std::memcpy(out + 2, &cursor, sizeof cursor);
    return GetCursorPos(reinterpret_cast<POINT *>(out + 4));
}
static BOOL own_GetMonitorInfoW(HMONITOR monitor, void *info)
{
    auto out = static_cast<DWORD *>(info);
    const bool named = out[0] > 40;
    MONITORINFOEXA narrow = {};
    narrow.cbSize = sizeof narrow;
    if (!GetMonitorInfoA(monitor, reinterpret_cast<LPMONITORINFO>(&narrow))) return FALSE;
    std::memcpy(out + 1, reinterpret_cast<const DWORD *>(&narrow) + 1, 36);
    if (named) for (int i = 0; i < 32; ++i) reinterpret_cast<WCHAR *>(out + 10)[i] = static_cast<BYTE>(narrow.szDevice[i]);
    return TRUE;
}
// The wide structures of the screen's modes and devices: the same, with characters of two bytes.
static void widen(WCHAR *out, const char *from, int count) { for (int i = 0; i < count; ++i) out[i] = static_cast<BYTE>(from[i]); }
static const size_t MODE_FORM = offsetof(DEVMODEA, dmFormName), MODE_AFTER = offsetof(DEVMODEA, dmLogPixels);
static BOOL own_EnumDisplaySettingsW(const WCHAR *device, DWORD number, void *mode)
{
    DEVMODEA m = {};
    m.dmSize = sizeof m;
    if (!EnumDisplaySettingsA(device ? Name(device).plain : nullptr, number, &m)) return FALSE;
    m.dmSize = 220;
    auto out = static_cast<char *>(mode);
    widen(reinterpret_cast<WCHAR *>(out), reinterpret_cast<const char *>(m.dmDeviceName), 32);
    std::memcpy(out + 64, reinterpret_cast<const char *>(&m) + 32, MODE_FORM - 32);
    widen(reinterpret_cast<WCHAR *>(out + 32 + MODE_FORM), reinterpret_cast<const char *>(m.dmFormName), 32);
    std::memcpy(out + 96 + MODE_FORM, reinterpret_cast<const char *>(&m) + MODE_AFTER, sizeof m - MODE_AFTER);
    return TRUE;
}
static BOOL own_EnumDisplaySettingsExA(const char *device, DWORD number, DEVMODEA *mode, DWORD) { return EnumDisplaySettingsA(device, number, mode); }
static BOOL own_EnumDisplaySettingsExW(const WCHAR *device, DWORD number, void *mode, DWORD) { return own_EnumDisplaySettingsW(device, number, mode); }
static LONG own_ChangeDisplaySettingsW(const char *mode, DWORD flags)
{
    if (!mode) return ChangeDisplaySettingsA(nullptr, flags);
    DEVMODEA m = {};
    std::memcpy(reinterpret_cast<char *>(&m) + 32, mode + 64, MODE_FORM - 32);
    const int given = m.dmSize - 64; // that much longer are its two names
    std::memcpy(reinterpret_cast<char *>(&m) + MODE_AFTER, mode + 96 + MODE_FORM, static_cast<size_t>(std::clamp(given - static_cast<int>(MODE_AFTER), 0, static_cast<int>(sizeof m - MODE_AFTER))));
    m.dmSize = static_cast<WORD>(std::max(given, 0));
    return ChangeDisplaySettingsA(&m, flags);
}
static LONG own_ChangeDisplaySettingsExA(const char *, DEVMODEA *mode, HWND, DWORD flags, void *) { return ChangeDisplaySettingsA(mode, flags); }
static LONG own_ChangeDisplaySettingsExW(const WCHAR *, const char *mode, HWND, DWORD flags, void *) { return own_ChangeDisplaySettingsW(mode, flags); }
static BOOL own_EnumDisplayDevicesW(const WCHAR *device, DWORD number, void *info, DWORD flags)
{
    DISPLAY_DEVICEA d = {};
    d.cb = sizeof d;
    if (!EnumDisplayDevicesA(device ? Name(device).plain : nullptr, number, &d, flags)) return FALSE;
    auto out = static_cast<char *>(info);
    widen(reinterpret_cast<WCHAR *>(out + 4), d.DeviceName, 32);
    widen(reinterpret_cast<WCHAR *>(out + 68), d.DeviceString, 128);
    std::memcpy(out + 324, &d.StateFlags, 4);
    if (*reinterpret_cast<DWORD *>(info) >= 840) widen(reinterpret_cast<WCHAR *>(out + 328), d.DeviceID, 128), widen(reinterpret_cast<WCHAR *>(out + 584), d.DeviceKey, 128);
    return TRUE;
}
static SHORT own_VkKeyScanA(char c)
{
    for (int key = 0x20; key < 0xe0; ++key) if (MapVirtualKeyA(static_cast<UINT>(key), 2) == static_cast<UINT>(c >= 'a' && c <= 'z' ? c - 32 : c)) return static_cast<SHORT>(key | (c >= 'A' && c <= 'Z' ? 0x100 : 0));
    return -1;
}
static UINT own_MapVirtualKeyExA(UINT code, UINT how, HKL) { return MapVirtualKeyA(code, how); }
// It is taken, and nothing ever comes: controllers are asked for again and again anyway.
static uint64_t own_RegisterDeviceNotificationA(HANDLE who, void *what, DWORD) { return who && what ? 0xde71ce : (fails(ERROR_INVALID_PARAMETER), 0); }
static BOOL own_ChangeWindowMessageFilterEx(HWND hwnd, UINT, DWORD what, void *) { return IsWindow(hwnd) ? what <= 2 || fails(ERROR_INVALID_PARAMETER) : fails(ERROR_INVALID_WINDOW_HANDLE); } // no other program sends any
static BOOL own_ChangeWindowMessageFilter(UINT, DWORD) { return TRUE; }
static BOOL own_UnregisterDeviceNotification(uint64_t news) { return news == 0xde71ce ? TRUE : fails(ERROR_INVALID_HANDLE); }
static BOOL own_SetProcessDPIAware() { return TRUE; }
static BOOL own_SetProcessDpiAwarenessContext(uint64_t) { return TRUE; }
static HRESULT own_SetProcessDpiAwareness(int) { return S_OK; }
static UINT own_GetDpiForSystem() { return 96; }
static UINT own_GetDpiForWindow(HWND) { return 96; }
static HRESULT own_GetDpiForMonitor(HMONITOR, int, UINT *x, UINT *y) { return *x = *y = 96, S_OK; }
static HRESULT own_DwmIsCompositionEnabled(BOOL *on) { return *on = TRUE, S_OK; }
static HRESULT own_DwmSetWindowAttribute(HWND, DWORD, const void *, DWORD) { return S_OK; }

// -- Drawing --------------------------------------------------------------------------------------------------

struct Palette { WORD count; PALETTEENTRY entries[256]; }; // kept, but drawing has whole colours and needs none
static uint64_t own_CreatePalette(const LOGPALETTE *from)
{
    auto p = new Palette{};
    p->count = std::min<WORD>(from->palNumEntries, 256);
    std::memcpy(p->entries, from->palPalEntry, p->count * sizeof *p->entries);
    return reinterpret_cast<uint64_t>(p);
}
static uint64_t own_SelectPalette(HDC dc, uint64_t palette, BOOL)
{
    static std::unordered_map<HDC, uint64_t> selected;
    return std::exchange(selected[dc], palette);
}
static UINT own_RealizePalette(HDC) { return 0; }
static UINT palette_part(const Palette *p, UINT start, UINT count) { return !p || start > p->count ? 0 : std::min<UINT>(count, p->count - start); }
static UINT own_GetPaletteEntries(const Palette *p, UINT start, UINT count, PALETTEENTRY *out)
{
    if (!out) return p ? p->count : 0;
    count = palette_part(p, start, count);
    if (count) std::memcpy(out, p->entries + start, count * sizeof *out);
    return count;
}
static UINT own_SetPaletteEntries(Palette *p, UINT start, UINT count, const PALETTEENTRY *from)
{
    count = palette_part(p, start, count);
    if (count) std::memcpy(p->entries + start, from, count * sizeof *from);
    return count;
}
static HDC own_GetWindowDC(HWND hwnd) { return GetDC(hwnd); } // the title bar is the Mac's
static HDC own_GetDCEx(HWND hwnd, HRGN, DWORD) { return GetDC(hwnd); }
static HBRUSH own_CreateBrushIndirect(const LOGBRUSH *b) { return b->lbStyle == 1 ? static_cast<HBRUSH>(GetStockObject(NULL_BRUSH)) : CreateSolidBrush(b->lbColor); }
static HBRUSH own_CreatePatternBrush(HBITMAP) { return CreateSolidBrush(0xc0c0c0); } // solid brushes only
static BOOL own_SetPixelV(HDC dc, int x, int y, COLORREF colour) { return SetPixel(dc, x, y, colour) != CLR_INVALID; }
static int own_SetStretchBltMode(HDC, int) { return 3; } // COLORONCOLOR, the only one there is
static int own_GetStretchBltMode(HDC) { return 3; }
static int own_StretchDIBits(HDC dc, int x, int y, int w, int h, int sx, int sy, int sw, int sh, const void *bits, const BITMAPINFO *info, UINT usage, DWORD rop)
{
    if (kit_dib_is_packed(info)) {
        const void *plain;
        BITMAPINFO *unpacked = kit_dib_unpacked(info, bits, 0, &plain);
        const int done = unpacked ? own_StretchDIBits(dc, x, y, w, h, sx, sy, sw, sh, plain, unpacked, usage, rop) : 0;
        return std::free(unpacked), done;
    }
    const BITMAPINFOHEADER &head = info->bmiHeader;
    const int height = std::abs(head.biHeight);
    void *pixels = nullptr;
    HBITMAP bitmap = CreateDIBSection(dc, info, usage, &pixels, nullptr, 0);
    if (!bitmap) return 0;
    std::memcpy(pixels, bits, static_cast<size_t>((head.biWidth * head.biBitCount + 31) / 32 * 4) * static_cast<size_t>(height));
    HDC from = CreateCompatibleDC(dc);
    HGDIOBJ before = SelectObject(from, bitmap);
    if (head.biHeight > 0) sy = height - sy - sh; // counted from the lowest line
    const BOOL done = StretchBlt(dc, x, y, w, h, from, sx, sy, sw, sh, rop);
    SelectObject(from, before);
    DeleteDC(from), DeleteObject(bitmap);
    return done ? height : 0;
}
static BOOL own_ExtTextOutW(HDC dc, int x, int y, UINT how, const RECT *rect, const WCHAR *text, UINT count, const INT *apart)
{
    std::string narrow;
    for (UINT i = 0; i < count; ++i) narrow += text[i] < 256 ? static_cast<char>(text[i]) : '?';
    return ExtTextOutA(dc, x, y, how, rect, narrow.c_str(), count, apart);
}
static BOOL own_GetTextExtentPointA(HDC dc, const char *text, int count, SIZE *out) { return GetTextExtentPoint32A(dc, text, count, out); }
static BOOL own_GetTextExtentPointW(HDC dc, const WCHAR *text, int count, SIZE *out) { return GetTextExtentPoint32W(dc, text, count, out); }
static BOOL own_GetTextMetricsW(HDC dc, void *metrics) // the same, with characters of two bytes
{
    TEXTMETRICA m;
    if (!GetTextMetricsA(dc, &m)) return FALSE;
    auto out = static_cast<BYTE *>(metrics);
    std::memcpy(out, &m, 44);
    const WCHAR letters[] = {m.tmFirstChar, m.tmLastChar, m.tmDefaultChar, m.tmBreakChar};
    std::memcpy(out + 44, letters, sizeof letters);
    std::memcpy(out + 52, &m.tmItalic, 5);
    return TRUE;
}
static int own_GetTextCharsetInfo(HDC dc, void *signature, DWORD)
{
    if (signature) std::memset(signature, 0, 24); // FONTSIGNATURE
    TEXTMETRICA metrics;
    return kit_own_page() && GetTextMetricsA(dc, &metrics) ? metrics.tmCharSet : 0; // else all is western: ANSI_CHARSET
}
static int own_GetTextCharset(HDC dc) { return own_GetTextCharsetInfo(dc, nullptr, 0); }
static HINSTANCE own_ShellExecuteW(HWND hwnd, const WCHAR *verb, const WCHAR *file, const WCHAR *more, const WCHAR *folder, int show)
{
    return ShellExecuteA(hwnd, verb ? Name(verb).plain : nullptr, file ? Name(file).plain : nullptr, more ? Name(more).plain : nullptr, folder ? Name(folder).plain : nullptr, show);
}
static WCHAR **own_CommandLineToArgvW(const WCHAR *line, int *count) // one block, which LocalFree gives back
{
    std::vector<std::basic_string<char16_t>> words;
    const WCHAR *p = line;
    while (true) {
        while (!words.empty() && (*p == ' ' || *p == '\t')) ++p;
        if (!*p) break;
        std::basic_string<char16_t> word;
        const bool program = words.empty(); // its name knows no backslash as a sign
        for (bool quoted = false; *p && (quoted || (*p != ' ' && *p != '\t'));) {
            size_t slashes = 0;
            while (!program && p[slashes] == '\\') ++slashes;
            if (slashes) {
                const bool mark = p[slashes] == '"';
                word.append(mark ? slashes / 2 : slashes, u'\\');
                p += slashes;
                if (mark && slashes % 2) word += u'"', ++p;
            } else if (*p == '"') {
                if (!program && quoted && p[1] == '"') word += u'"', p += 2;
                else quoted = !quoted, ++p;
            } else word += static_cast<char16_t>(*p++);
        }
        words.push_back(word);
    }
    size_t letters = 0;
    for (const auto &word : words) letters += word.size() + 1;
    const size_t table = (words.size() + 1) * sizeof(WCHAR *);
    auto out = static_cast<WCHAR **>(LocalAlloc(LMEM_FIXED, table + letters * sizeof(WCHAR)));
    auto at = reinterpret_cast<WCHAR *>(reinterpret_cast<char *>(out) + table);
    for (size_t i = 0; i < words.size(); ++i) {
        out[i] = at;
        std::memcpy(at, words[i].c_str(), (words[i].size() + 1) * sizeof(WCHAR));
        at += words[i].size() + 1;
    }
    out[words.size()] = nullptr;
    *count = static_cast<int>(words.size());
    return out;
}

// wsprintf writes 1024 characters at the most, with the end.
static int own_wvsprintfA(char *out, const char *format, const uint64_t *arguments)
{
    std::string text = format64(format, arguments, FORMAT_OLD);
    text.resize(std::min<size_t>(text.size(), 1023));
    std::memcpy(out, text.c_str(), text.size() + 1);
    return static_cast<int>(text.size());
}
static int own_wvsprintfW(WCHAR *out, const WCHAR *format, const uint64_t *arguments)
{
    std::u16string text = format64(format, arguments, FORMAT_OLD);
    text.resize(std::min<size_t>(text.size(), 1023));
    std::memcpy(out, text.c_str(), (text.size() + 1) * 2);
    return static_cast<int>(text.size());
}
static void raw_wsprintfA(Cpu64 *c)
{
    auto rest = reinterpret_cast<const uint64_t *>(rest64(c, 2));
    finish64(c, static_cast<uint32_t>(own_wvsprintfA(reinterpret_cast<char *>(c->rcx), reinterpret_cast<const char *>(c->rdx), rest)));
}
static void raw_wsprintfW(Cpu64 *c)
{
    auto rest = reinterpret_cast<const uint64_t *>(rest64(c, 2));
    finish64(c, static_cast<uint32_t>(own_wvsprintfW(reinterpret_cast<WCHAR *>(c->rcx), reinterpret_cast<const WCHAR *>(c->rdx), rest)));
}

// Wide forms without text of their own.
#define SAME64(wide, other) {#wide, automatic64<&other>, reinterpret_cast<const void *>(&other)}
BRIDGE_TABLE64(guest_user64) {
    OWN64(RegisterClassA), OWN64(RegisterClassW), OWN64(RegisterClassExA), OWN64(RegisterClassExW), OWN64(GetClassInfoA), OWN64(GetClassInfoW), OWN64(GetClassInfoExA),
    OWN64(GetClassInfoExW), OWN64(UnregisterClassA), OWN64(UnregisterClassW), OWN64(GetWindowLongPtrA), SAME64(GetWindowLongPtrW, own_GetWindowLongPtrA),
    SAME64(SetWindowLongPtrA, set_window_long<false>), SAME64(SetWindowLongPtrW, set_window_long<true>), OWN64(GetWindowLongA), SAME64(GetWindowLongW, own_GetWindowLongA), OWN64(SetWindowLongA),
    SAME64(SetWindowLongW, own_SetWindowLongA), OWN64(GetClassLongPtrA), SAME64(GetClassLongPtrW, own_GetClassLongPtrA), SAME64(SetClassLongPtrA, set_class_long<false>),
    SAME64(SetClassLongPtrW, set_class_long<true>), OWN64(GetClassLongA), SAME64(GetClassLongW, own_GetClassLongA), OWN64(SetClassLongA),
    SAME64(SetClassLongW, own_SetClassLongA), OWN64(SetPropA), OWN64(GetPropA), OWN64(RemovePropA), OWN64(SetPropW), OWN64(GetPropW), OWN64(RemovePropW),
    OWN64(SetTimer), OWN64(SetCoalescableTimer), OWN64(CallWindowProcA),
    OWN64(SendMessageTimeoutA), OWN64(GetMessageTime), OWN64(GetMessagePos), OWN64(GetMessageExtraInfo),
    OWN64(RegisterWindowMessageW), OWN64(RegisterClipboardFormatA), SAME64(RegisterClipboardFormatW, own_RegisterWindowMessageW), OWN64(OpenClipboard),
    OWN64(CloseClipboard), OWN64(EmptyClipboard), OWN64(GetClipboardData), OWN64(SetClipboardData), OWN64(IsClipboardFormatAvailable), OWN64(keybd_event),
    OWN64(CreateDialogParamW),
    SAME64(CreateDialogIndirectParamW, CreateDialogIndirectParamA), SAME64(DialogBoxIndirectParamW, DialogBoxIndirectParamA),
    OWN64(FindWindowW), OWN64(GetWindowThreadProcessId), OWN64(GetWindow), OWN64(GetTopWindow), OWN64(GetAncestor), OWN64(IsChild), OWN64(IsZoomed),
    OWN64(BringWindowToTop), SAME64(ShowWindowAsync, ShowWindow), OWN64(MapWindowPoints), OWN64(RedrawWindow), OWN64(GetClipCursor), OWN64(GetCursorInfo),
    OWN64(GetMonitorInfoW), OWN64(EnumDisplaySettingsW), OWN64(EnumDisplaySettingsExA), OWN64(EnumDisplaySettingsExW), CALL64(ChangeDisplaySettingsA),
    OWN64(ChangeDisplaySettingsW), OWN64(ChangeDisplaySettingsExA), OWN64(ChangeDisplaySettingsExW), OWN64(EnumDisplayDevicesW), OWN64(VkKeyScanA), SAME64(MapVirtualKeyW, MapVirtualKeyA), OWN64(MapVirtualKeyExA), SAME64(MapVirtualKeyExW, own_MapVirtualKeyExA),
    OWN64(ChangeWindowMessageFilter), OWN64(ChangeWindowMessageFilterEx), OWN64(RegisterDeviceNotificationA), SAME64(RegisterDeviceNotificationW, own_RegisterDeviceNotificationA), OWN64(UnregisterDeviceNotification),
    OWN64(SetProcessDPIAware), OWN64(SetProcessDpiAwarenessContext), OWN64(SetProcessDpiAwareness), OWN64(GetDpiForSystem), OWN64(GetDpiForWindow),
    OWN64(GetDpiForMonitor), OWN64(DwmIsCompositionEnabled), OWN64(DwmSetWindowAttribute), OWN64(CreatePalette), OWN64(SelectPalette), OWN64(RealizePalette),
    OWN64(GetPaletteEntries), OWN64(SetPaletteEntries), OWN64(GetWindowDC), OWN64(GetDCEx), OWN64(CreateBrushIndirect), OWN64(CreatePatternBrush), OWN64(SetPixelV),
    OWN64(SetStretchBltMode), OWN64(GetStretchBltMode), OWN64(StretchDIBits), OWN64(ExtTextOutW), OWN64(GetTextExtentPointA), OWN64(GetTextExtentPointW),
    OWN64(GetTextMetricsW), OWN64(GetTextCharsetInfo), OWN64(GetTextCharset), OWN64(ShellExecuteW), OWN64(CommandLineToArgvW), OWN64(wvsprintfA), OWN64(wvsprintfW), RAW64(wsprintfA), RAW64(wsprintfW),
    SAME64(AlphaBlend, GdiAlphaBlend), SAME64(GradientFill, GdiGradientFill), SAME64(GdiTransparentBlt, TransparentBlt), {nullptr, nullptr, nullptr},
};
