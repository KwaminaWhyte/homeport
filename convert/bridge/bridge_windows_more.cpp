// Windows among themselves, their scroll bars, properties, icons and cursors, and the screen and keyboard they are on.
#include "bridge_windows.h"

#include <commctrl.h>

SAME_LAYOUT(SCROLLINFO, 28);
SAME_LAYOUT(DEVMODEA, 156);
SAME_LAYOUT(DISPLAY_DEVICEA, 424);
template <> inline HKL take<HKL>(uint32_t value) { return reinterpret_cast<HKL>(static_cast<uintptr_t>(value)); } // a number, not a handle

SAME_LAYOUT(DRAWTEXTPARAMS, 20);
SAME_LAYOUT(TIME_ZONE_INFORMATION, 172);

namespace {

void bridge_SendInput(Cpu *c) // the last member of a mouse's or key's part is as long as a pointer
{
    struct Input32 { uint32_t kind, words[6]; };
    const uint32_t count = argument(c, 0), at = argument(c, 1);
    uint32_t sent = 0;
    if (!at || argument(c, 2) != sizeof(Input32)) return SetLastError(ERROR_INVALID_PARAMETER), finish(c, 0, 3);
    for (; sent < count; ++sent) {
        const Input32 *in = pointer<const Input32>(at + sent * uint32_t(sizeof(Input32)));
        INPUT input = {};
        input.type = in->kind;
        if (in->kind == INPUT_KEYBOARD) input.ki = {LOWORD(in->words[0]), HIWORD(in->words[0]), in->words[1], in->words[2], in->words[3]};
        else input.mi = {LONG(in->words[0]), LONG(in->words[1]), in->words[2], in->words[3], in->words[4], in->words[5]};
        if (!SendInput(1, &input, sizeof input)) break;
    }
    finish(c, sent, 3);
}
void bridge_PtInRect(Cpu *c) // a point by value is two arguments
{
    auto rect = pointer<RECT>(argument(c, 0));
    finish(c, rect && PtInRect(rect, {static_cast<LONG>(argument(c, 1)), static_cast<LONG>(argument(c, 2))}), 3);
}
POINT point_at(Cpu *c, size_t first) { return {static_cast<LONG>(argument(c, first)), static_cast<LONG>(argument(c, first + 1))}; }
void bridge_WindowFromPoint(Cpu *c) { finish(c, number_of(WindowFromPoint(point_at(c, 0))), 2); }
void bridge_ChildWindowFromPoint(Cpu *c) { finish(c, number_of(ChildWindowFromPoint(take<HWND>(argument(c, 0)), point_at(c, 1))), 3); }
void bridge_ChildWindowFromPointEx(Cpu *c) { finish(c, number_of(ChildWindowFromPointEx(take<HWND>(argument(c, 0)), point_at(c, 1), argument(c, 3))), 4); }
void bridge_MonitorFromPoint(Cpu *c) { finish(c, number_of(MonitorFromPoint(point_at(c, 0), argument(c, 2))), 3); }

// The program may open and close windows while it looks at each.
BOOL CALLBACK add_window(HWND hwnd, LPARAM list) { return reinterpret_cast<std::vector<HWND> *>(list)->push_back(hwnd), TRUE; }
void tell(Cpu *c, const std::vector<HWND> &all, uint32_t procedure, uint32_t number, size_t arguments)
{
    uint32_t go_on = 1;
    for (size_t i = 0; i < all.size() && go_on; ++i) {
        if (!IsWindow(all[i])) continue;
        const uint32_t values[] = {number_of(all[i]), number};
        go_on = guest_callback(procedure, values, 2);
    }
    finish(c, go_on, arguments);
}
void bridge_EnumWindows(Cpu *c)
{
    std::vector<HWND> all;
    EnumWindows(add_window, reinterpret_cast<LPARAM>(&all));
    tell(c, all, argument(c, 0), argument(c, 1), 2);
}
void bridge_EnumChildWindows(Cpu *c)
{
    std::vector<HWND> all;
    EnumChildWindows(take<HWND>(argument(c, 0)), add_window, reinterpret_cast<LPARAM>(&all));
    tell(c, all, argument(c, 1), argument(c, 2), 3);
}
void bridge_EnumThreadWindows(Cpu *c)
{
    std::vector<HWND> all;
    EnumThreadWindows(argument(c, 0), add_window, reinterpret_cast<LPARAM>(&all));
    tell(c, all, argument(c, 1), argument(c, 2), 3);
}
void bridge_GetWindowThreadProcessId(Cpu *c)
{
    DWORD process = 0, thread = GetWindowThreadProcessId(take<HWND>(argument(c, 0)), &process);
    if (thread && argument(c, 1)) M32(argument(c, 1)) = process;
    finish(c, thread, 2);
}
void bridge_FindWindowExW(Cpu *c)
{
    TextOrNumber kind(argument(c, 2), true), title(argument(c, 3), true);
    finish(c, number_of(FindWindowExA(take<HWND>(argument(c, 0)), take<HWND>(argument(c, 1)), kind, title)), 4);
}

// A property is any number that the program likes, often an address.
template <bool Wide> void set_prop(Cpu *c)
{
    auto value = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(argument(c, 2)));
    finish(c, static_cast<uint32_t>(SetPropA(take<HWND>(argument(c, 0)), TextOrNumber(argument(c, 1), Wide), value)), 3);
}
template <auto F, bool Wide> void prop(Cpu *c)
{
    finish(c, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(F(take<HWND>(argument(c, 0)), TextOrNumber(argument(c, 1), Wide)))), 2);
}

void bridge_TrackMouseEvent(Cpu *c)
{
    uint32_t at = argument(c, 0);
    TRACKMOUSEEVENT wanted = {sizeof wanted, M32(at + 4), take<HWND>(M32(at + 8)), M32(at + 12)};
    BOOL done = TrackMouseEvent(&wanted);
    if (wanted.dwFlags != M32(at + 4)) M32(at + 4) = wanted.dwFlags, M32(at + 8) = number_of(wanted.hwndTrack), M32(at + 12) = wanted.dwHoverTime; // it asked what is set
    finish(c, static_cast<uint32_t>(done), 1);
}

void bridge_RegisterWindowMessageW(Cpu *c) { finish(c, RegisterWindowMessageA(ansi_text(argument(c, 0)).c_str()), 1); }

// Icons and cursors

void bridge_GetIconInfo(Cpu *c)
{
    ICONINFO info = {};
    uint32_t out = argument(c, 1);
    BOOL done = GetIconInfo(static_cast<HICON>(object_or_number(argument(c, 0))), &info);
    if (done) {
        const uint32_t values[] = {static_cast<uint32_t>(info.fIcon), info.xHotspot, info.yHotspot, number_of(info.hbmMask), number_of(info.hbmColor)};
        std::memcpy(&M8(out), values, sizeof values);
    }
    finish(c, static_cast<uint32_t>(done), 2);
}
void bridge_CreateIconIndirect(Cpu *c)
{
    uint32_t at = argument(c, 0);
    ICONINFO info = {static_cast<BOOL>(M32(at)), M32(at + 4), M32(at + 8), take<HBITMAP>(M32(at + 12)), take<HBITMAP>(M32(at + 16))};
    finish(c, number_of(CreateIconIndirect(&info)), 1);
}
void bridge_GetCursorInfo(Cpu *c)
{
    CURSORINFO info = {};
    info.cbSize = sizeof info;
    uint32_t out = argument(c, 0);
    BOOL done = M32(out) == 20 && GetCursorInfo(&info);
    if (done) M32(out + 4) = info.flags, M32(out + 8) = number_of(info.hCursor), std::memcpy(&M8(out + 12), &info.ptScreenPos, 8);
    else SetLastError(ERROR_INVALID_PARAMETER);
    finish(c, static_cast<uint32_t>(done), 1);
}
void bridge_LoadCursorFromFileW(Cpu *c) { finish(c, number_of(LoadCursorFromFileA(ansi_text(argument(c, 0)).c_str())), 1); }
void bridge_LoadImageW(Cpu *c)
{
    TextOrNumber name(argument(c, 1), true);
    finish(c, number_of(LoadImageA(take<HINSTANCE>(argument(c, 0)), name, argument(c, 2), static_cast<int>(argument(c, 3)), static_cast<int>(argument(c, 4)), argument(c, 5))), 6);
}

// The screen. DEVMODEW has its two names in 16-bit letters, 32 each.

enum : uint32_t { NAME = 32, MIDDLE = 38, REST = 156 - 2 * NAME - MIDDLE, WIDE_SIZE = 220 };
void settings_from_wide(uint32_t at, DEVMODEA &to)
{
    auto bytes = reinterpret_cast<char *>(&to);
    std::memcpy(bytes + NAME, &M8(at + 2 * NAME), MIDDLE);
    std::memcpy(bytes + 2 * NAME + MIDDLE, &M8(at + 4 * NAME + MIDDLE), REST);
    to.dmSize = sizeof to;
}
void bridge_EnumDisplaySettingsW(Cpu *c)
{
    uint32_t out = argument(c, 2);
    DEVMODEA mode = {};
    mode.dmSize = sizeof mode;
    BOOL done = EnumDisplaySettingsA(TextOrNumber(argument(c, 0), true), argument(c, 1), &mode);
    if (done) {
        uint16_t size = M16(out + 68), extra = M16(out + 70);
        auto bytes = reinterpret_cast<const char *>(&mode);
        put_wide(bytes, out, NAME);
        std::memcpy(&M8(out + 2 * NAME), bytes + NAME, MIDDLE);
        std::memset(&M8(out + 2 * NAME + MIDDLE), 0, 2 * NAME);
        std::memcpy(&M8(out + 4 * NAME + MIDDLE), bytes + 2 * NAME + MIDDLE, REST);
        M16(out + 68) = size ? size : static_cast<uint16_t>(WIDE_SIZE), M16(out + 70) = extra;
    }
    finish(c, static_cast<uint32_t>(done), 3);
}
template <bool Wide, bool Ex> void change_display_settings(Cpu *c)
{
    uint32_t at = argument(c, Ex);
    DEVMODEA mode = {};
    if (at && Wide) settings_from_wide(at, mode);
    else if (at) std::memcpy(&mode, &M8(at), std::min<size_t>(sizeof mode, std::max<size_t>(M16(at + 36), 124))); // older programs have a shorter one
    LONG result = ChangeDisplaySettingsExA(Ex ? static_cast<const char *>(TextOrNumber(argument(c, 0), Wide)) : nullptr, at ? &mode : nullptr, nullptr, argument(c, Ex ? 3 : 1), nullptr);
    finish(c, static_cast<uint32_t>(result), Ex ? 5 : 2);
}

} // namespace

BRIDGE_TABLE(guest_bridge_windows_more) {
    OWN(SendInput), CALL(SystemTimeToTzSpecificLocalTime), OWN(PtInRect), OWN(WindowFromPoint), OWN(ChildWindowFromPoint), OWN(ChildWindowFromPointEx), OWN(MonitorFromPoint), CALL(MonitorFromWindow),
    OWN(EnumWindows), OWN(EnumChildWindows), OWN(EnumThreadWindows), OWN(GetWindowThreadProcessId), OWN(FindWindowExW), CALL(FindWindowExA),
    CALL(GetWindow), CALL(GetTopWindow), CALL(GetAncestor), CALL(IsChild), CALL(SetParent), CALL(BringWindowToTop), CALL(CloseWindow), CALL(IsZoomed), CALL(ShowOwnedPopups), CALL(FlashWindow),
    CALL(BeginDeferWindowPos), CALL(DeferWindowPos), CALL(EndDeferWindowPos), CALL(GetMessageTime), CALL(GetMessagePos), CALL(SetWindowRgn), CALL(GetWindowRgn), CALL(ValidateRgn),
    CALL(GetDCEx), CALL(WindowFromDC), CALL(GetUpdateRect), CALL(GetUpdateRgn), CALL(GetWindowTextW), CALL(GetWindowTextLengthW),
    {"SetPropA", set_prop<false>}, {"SetPropW", set_prop<true>}, {"GetPropA", prop<GetPropA, false>}, {"GetPropW", prop<GetPropA, true>}, {"RemovePropA", prop<RemovePropA, false>}, {"RemovePropW", prop<RemovePropA, true>},
    CALL(SetScrollInfo), CALL(GetScrollInfo), CALL(SetScrollPos), CALL(GetScrollPos), CALL(SetScrollRange), CALL(GetScrollRange), CALL(ShowScrollBar), CALL(EnableScrollBar), CALL(ScrollWindow), CALL(ScrollWindowEx),
    CALL(CreateCaret), CALL(DestroyCaret), CALL(SetCaretPos), CALL(GetCaretPos), CALL(ShowCaret), CALL(HideCaret), CALL(GetCaretBlinkTime), CALL(SetCaretBlinkTime),
    OWN(TrackMouseEvent), {"_TrackMouseEvent", bridge_TrackMouseEvent}, OWN(RegisterWindowMessageW),
    OWN(GetIconInfo), OWN(CreateIconIndirect), CALL(CreateIcon), CALL(CreateCursor), CALL(CreateIconFromResource), CALL(CreateIconFromResourceEx), CALL(LookupIconIdFromDirectory), CALL(LookupIconIdFromDirectoryEx),
    CALL(CopyIcon), CALL(CopyImage), CALL(DrawIcon), CALL(DrawIconEx), CALL(GetCursor), OWN(GetCursorInfo), CALL(LoadCursorFromFileA), OWN(LoadCursorFromFileW), OWN(LoadImageW),
    CALL(DrawEdge), CALL(DrawFocusRect), CALL(DrawFrameControl), CALL(DrawTextW), CALL(DrawTextExA), CALL(DrawTextExW),
    CALL(EnumDisplaySettingsA), OWN(EnumDisplaySettingsW), CALL(EnumDisplayDevicesA), {"ChangeDisplaySettingsA", change_display_settings<false, false>},
    {"ChangeDisplaySettingsW", change_display_settings<true, false>}, {"ChangeDisplaySettingsExA", change_display_settings<false, true>}, {"ChangeDisplaySettingsExW", change_display_settings<true, true>},
    CALL(GetKeyboardType), CALL(GetKeyboardLayout), CALL(GetKeyboardLayoutNameA), CALL(LoadKeyboardLayoutA), CALL(ActivateKeyboardLayout), CALL(UnloadKeyboardLayout), CALL(GetKeyboardLayoutList),
    CALL(MapVirtualKeyExA), {"MapVirtualKeyExW", automatic<MapVirtualKeyExA>}, CALL(LoadKeyboardLayoutW), CALL(GetKeyboardLayoutNameW), CALL(SetDlgItemTextW), CALL(GetDlgItemTextW), {"MapVirtualKeyW", automatic<MapVirtualKeyA>}, CALL(ToAsciiEx), CALL(ToUnicode), CALL(VkKeyScanA), CALL(VkKeyScanExA), CALL(SetKeyboardState), CALL(RegisterHotKey), CALL(UnregisterHotKey),
    CALL(SwapMouseButton), CALL(WinHelpA), CALL(ExitWindowsEx), CALL(GetDialogBaseUnits), CALL(CharToOemA), CALL(OemToCharA), CALL(CharToOemBuffA), CALL(OemToCharBuffA), CALL(CharToOemW), CALL(OemToCharW), {"GetInputState", [](Cpu *c) { finish(c, 1, 0); }},
    CALL(CharNextA), CALL(CharPrevA), CALL(CharLowerA), CALL(IsCharAlphaA), CALL(IsCharAlphaNumericA),
    {nullptr, nullptr},
};
