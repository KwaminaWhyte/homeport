// Older Windows calls needed by games of the DirectX 9 era and their runtime DLLs.
#include "bridge.h"
#include "threads.h"

#include <commctrl.h>
#include <mmsystem.h>
#include <shlobj.h>
#include <wincrypt.h>
#include <winsock2.h>
#include <iphlpapi.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

void put_wide(uint32_t at, const std::string &text, uint32_t capacity)
{
    if (!at || !capacity) return;
    uint32_t n = 0;
    for (; n + 1 < capacity && n < text.size(); ++n) M16(at + n * 2) = static_cast<uint8_t>(text[n]);
    M16(at + n * 2) = 0;
}
std::string get_wide(uint32_t at)
{
    std::string out;
    if (!at) return out;
    for (uint32_t i = 0; M16(at + i * 2); ++i) {
        uint16_t c = M16(at + i * 2);
        out += c < 256 ? static_cast<char>(c) : '?';
    }
    return out;
}

static bool guest_trace()
{
    static const bool on = std::getenv("GUEST_TRACE") != nullptr;
    return on;
}
static void log_unimplemented(const char *name, const char *why)
{
    if (guest_trace()) std::fprintf(stderr, "%s: %s\n", name, why);
}
static uint32_t clamp_u32(uint64_t value) { return value > 0xffffffffu ? 0xffffffffu : static_cast<uint32_t>(value); }

void bridge_GetUserNameA(Cpu *c)
{
    const char *name = std::getenv("USER");
    if (!name || !*name) name = "player";
    size_t need = std::strlen(name) + 1;
    uint32_t buf = argument(c, 0), size_at = argument(c, 1);
    uint32_t size = size_at ? M32(size_at) : 0;
    if (!buf || !size_at || size < need) {
        if (size_at) M32(size_at) = (uint32_t)need;
        SetLastError(122);
        finish(c, 0, 2);
        return;
    }
    std::memcpy(&M8(buf), name, need);
    M32(size_at) = (uint32_t)need;
    finish(c, 1, 2);
}
void bridge_GetUserNameW(Cpu *c)
{
    const char *name = std::getenv("USER");
    if (!name || !*name) name = "player";
    size_t need = std::strlen(name) + 1;
    uint32_t buf = argument(c, 0), size_at = argument(c, 1);
    uint32_t size = size_at ? M32(size_at) : 0;
    if (!buf || !size_at || size < need) {
        if (size_at) M32(size_at) = (uint32_t)need;
        SetLastError(122);
        finish(c, 0, 2);
        return;
    }
    put_wide(buf, name, size);
    M32(size_at) = (uint32_t)need;
    finish(c, 1, 2);
}
void bridge_PathAppendW(Cpu *c)
{
    uint32_t path_at = argument(c, 0), more_at = argument(c, 1);
    if (!path_at || !more_at) return finish(c, 0, 2);
    uint32_t len = 0;
    while (M16(path_at + len * 2)) ++len;
    std::string more = get_wide(more_at);
    if (!len || (more.size() && more[0] != '\\' && more[0] != '/')) {
        if (len && M16(path_at + (len - 1) * 2) != '\\' && M16(path_at + (len - 1) * 2) != '/') M16(path_at + len++ * 2) = '\\';
    } else if (more.size() && (more[0] == '\\' || more[0] == '/')) {
        ++len; // collision of path separators: keep one
    }
    put_wide(path_at + len * 2, more, 32768 - len);
    finish(c, 1, 2);
}
void bridge_CoCreateGuid(Cpu *c)
{
    GUID *out = pointer<GUID>(argument(c, 0));
    finish(c, static_cast<uint32_t>(out ? CoCreateGuid(out) : E_INVALIDARG), 1);
}
void bridge_CLSIDFromString(Cpu *c)
{
    const WCHAR *text = pointer<const WCHAR>(argument(c, 0));
    CLSID *out = pointer<CLSID>(argument(c, 1));
    finish(c, static_cast<uint32_t>(text && out ? CLSIDFromString(text, out) : E_INVALIDARG), 2);
}
void bridge_PropVariantClear(Cpu *c)
{
    uint32_t at = argument(c, 0);
    /* The kit's COM layer hands out empty PROPVARIANTs and the guest owns no allocator to release into,
     * so clearing zeroes the 24-byte variant (its size on 32-bit Windows). */
    if (at) std::memset(&M8(at), 0, 24);
    finish(c, static_cast<uint32_t>(S_OK), 1);
}

void bridge_GetClipCursor(Cpu *c)
{
    uint32_t out = argument(c, 0);
    /* The kit grabs the pointer for ClipCursor instead of shrinking its travel, so the clip is the screen. */
    if (out) {
        M32(out) = 0, M32(out + 4) = 0, M32(out + 8) = GetSystemMetrics(SM_CXSCREEN), M32(out + 12) = GetSystemMetrics(SM_CYSCREEN);
    }
    finish(c, out ? 1 : 0, 1);
}
void bridge_MapWindowPoints(Cpu *c)
{
    HWND from = argument(c, 0) ? static_cast<HWND>(object_of(argument(c, 0))) : nullptr;
    HWND to = argument(c, 1) ? static_cast<HWND>(object_of(argument(c, 1))) : nullptr;
    uint32_t at = argument(c, 2), count = argument(c, 3);
    for (uint32_t i = 0; at && i < count; ++i) {
        POINT p = {static_cast<int32_t>(M32(at + i * 8)), static_cast<int32_t>(M32(at + i * 8 + 4))};
        if (from) ClientToScreen(from, &p);
        if (to) ScreenToClient(to, &p);
        M32(at + i * 8) = static_cast<uint32_t>(p.x), M32(at + i * 8 + 4) = static_cast<uint32_t>(p.y);
    }
    finish(c, count, 4);
}
void bridge_CharLowerBuffA(Cpu *c)
{
    char *text = pointer<char>(argument(c, 0));
    uint32_t count = argument(c, 1);
    for (uint32_t i = 0; text && i < count; ++i) text[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(text[i])));
    finish(c, count, 2);
}
void bridge_GetKeyboardLayout(Cpu *c) { finish(c, 0x04090409u, 1); }
/* The kit has no clipboard, so the clipboard calls fail the way Windows fails when no window holds it open. */
static void no_clipboard(Cpu *c, const char *name, size_t args)
{
    log_unimplemented(name, "the kit has no clipboard");
    SetLastError(ERROR_NOT_SUPPORTED);
    finish(c, 0, args);
}
void bridge_OpenClipboard(Cpu *c) { no_clipboard(c, "OpenClipboard", 1); }
void bridge_CloseClipboard(Cpu *c) { no_clipboard(c, "CloseClipboard", 0); }
void bridge_EmptyClipboard(Cpu *c) { no_clipboard(c, "EmptyClipboard", 0); }
void bridge_GetClipboardData(Cpu *c) { no_clipboard(c, "GetClipboardData", 1); }
void bridge_SetClipboardData(Cpu *c) { no_clipboard(c, "SetClipboardData", 2); }

void bridge_wsprintfW(Cpu *c)
{
    uint32_t out = argument(c, 0), fmt = argument(c, 1);
    std::basic_string<WCHAR> text;
    size_t next = 2;
    for (const WCHAR *f = pointer<WCHAR>(fmt); f && *f; ++f) {
        if (*f != '%') { text += *f; continue; }
        std::string spec = "%";
        for (++f; *f && *f < 128 && std::strchr("-#0123456789.", static_cast<char>(*f)); ++f) spec += static_cast<char>(*f);
        bool half = false, long_long = false;
        while (*f == 'h' || *f == 'l' || *f == 'I' || *f == 'w') {
            if (*f == 'h') half = true;
            else if (*f == 'I' && f[1] == '6' && f[2] == '4') { long_long = true; f += 2; }
            else if (*f == 'l' && f[1] == 'l') { long_long = true; ++f; }
            ++f;
        }
        if (!*f) break;
        if (*f == '%') { text += '%'; continue; }
        uint64_t value64 = argument(c, next++);
        if (long_long) value64 |= static_cast<uint64_t>(argument(c, next++)) << 32;
        WCHAR conv = *f;
        char spec_c[32] = {};
        std::memcpy(spec_c, spec.data(), std::min<size_t>(spec.size(), sizeof spec_c - 1));
        if (conv == 's') {
            const WCHAR *p = pointer<WCHAR>(static_cast<uint32_t>(value64));
            if (!p) p = L"(null)";
            for (; *p; ++p) text += *p;
        } else if (conv == 'c') {
            text += static_cast<WCHAR>(value64);
        } else {
            char tmp[1025] = {};
            if (conv == 'd' || conv == 'i') {
                if (long_long) { std::strcat(spec_c, "lld"); std::snprintf(tmp, sizeof tmp, spec_c, static_cast<long long>(value64)); }
                else { std::strcat(spec_c, "d"); std::snprintf(tmp, sizeof tmp, spec_c, half ? static_cast<int16_t>(value64) : static_cast<int32_t>(value64)); }
            } else if (std::strchr("uxX", static_cast<char>(conv))) {
                if (long_long) { std::strcat(spec_c, "llX"); std::snprintf(tmp, sizeof tmp, spec_c, static_cast<unsigned long long>(value64)); }
                else { std::strcat(spec_c, "X"); std::snprintf(tmp, sizeof tmp, spec_c, half ? static_cast<uint16_t>(value64) : static_cast<uint32_t>(value64)); }
            } else if (conv == 'p') {
                std::snprintf(tmp, sizeof tmp, "0x%x", static_cast<uint32_t>(value64));
            }
            for (const char *p = tmp; *p; ++p) text += static_cast<WCHAR>(*p);
        }
    }
    if (text.size() > 1024) text.resize(1024);
    for (size_t i = 0; i <= text.size() && out; ++i) M16(out + static_cast<uint32_t>(i * 2)) = i < text.size() ? text[i] : 0;
    c->eax = static_cast<uint32_t>(text.size());
    c->esp += 4;
}


static void acm_result(Cpu *c, const char *name, size_t args)
{
    log_unimplemented(name, "the kit has no ACM audio codecs");
    finish(c, MMSYSERR_NOTSUPPORTED, args);
}
static void bridge_acmFormatSuggest(Cpu *c) { acm_result(c, "acmFormatSuggest", 5); }
static void bridge_acmStreamOpen(Cpu *c) { if (argument(c, 0)) M32(argument(c, 0)) = 0; acm_result(c, "acmStreamOpen", 8); }
static void bridge_acmStreamConvert(Cpu *c) { acm_result(c, "acmStreamConvert", 3); }
static void bridge_acmStreamPrepareHeader(Cpu *c) { acm_result(c, "acmStreamPrepareHeader", 3); }
static void bridge_acmStreamUnprepareHeader(Cpu *c) { acm_result(c, "acmStreamUnprepareHeader", 3); }
static void bridge_acmStreamSize(Cpu *c) { if (argument(c, 2)) M32(argument(c, 2)) = 0; acm_result(c, "acmStreamSize", 4); }

void bridge_SetFileAttributesW(Cpu *c)
{
    BOOL ok = SetFileAttributesW(pointer<const WCHAR>(argument(c, 0)), argument(c, 1));
    finish(c, static_cast<uint32_t>(ok), 2);
}
void bridge_SetLocalTime(Cpu *c)
{
    /* Changing the machine clock needs SE_SYSTEMTIME_NAME, which a program run here never holds. */
    log_unimplemented("SetLocalTime", "the system clock cannot be changed");
    SetLastError(ERROR_PRIVILEGE_NOT_HELD);
    finish(c, 0, 1);
}
void bridge_GetSystemTimeAdjustment(Cpu *c)
{
    /* Windows' default clock tick; the kit does not adjust system time. */
    if (argument(c, 0)) M32(argument(c, 0)) = 156250;
    if (argument(c, 1)) M32(argument(c, 1)) = 156250;
    if (argument(c, 2)) M32(argument(c, 2)) = 0;
    finish(c, 1, 3);
}
void bridge_FormatMessageA(Cpu *c)
{
    uint32_t flags = argument(c, 0), id = argument(c, 2), buffer = argument(c, 4), size = argument(c, 5);
    if (flags & FORMAT_MESSAGE_ALLOCATE_BUFFER) {
        char temp[256];
        DWORD length = FormatMessageA(flags & ~FORMAT_MESSAGE_ALLOCATE_BUFFER, nullptr, id, argument(c, 3), temp,
                                      sizeof temp, nullptr);
        if (!length) {
            if (buffer) M32(buffer) = 0;
            return finish(c, 0, 7);
        }
        uint32_t block = guest_alloc(length + 1);
        if (!block) {
            if (buffer) M32(buffer) = 0;
            SetLastError(ERROR_NOT_ENOUGH_MEMORY);
            return finish(c, 0, 7);
        }
        std::memcpy(&M8(block), temp, length + 1);
        if (buffer) M32(buffer) = block;
        finish(c, length, 7);
        return;
    }
    DWORD result = FormatMessageA(flags, nullptr, id, argument(c, 3), buffer ? pointer<char>(buffer) : nullptr, size, nullptr);
    finish(c, result, 7);
}
void bridge_FormatMessageW(Cpu *c)
{
    uint32_t flags = argument(c, 0), id = argument(c, 2), buffer = argument(c, 4), size = argument(c, 5);
    if (flags & FORMAT_MESSAGE_ALLOCATE_BUFFER) {
        WCHAR temp[256];
        DWORD length = FormatMessageW(flags & ~FORMAT_MESSAGE_ALLOCATE_BUFFER, nullptr, id, argument(c, 3), temp, 256, nullptr);
        if (!length) {
            if (buffer) M32(buffer) = 0;
            return finish(c, 0, 7);
        }
        uint32_t block = guest_alloc((length + 1) * 2);
        if (!block) {
            if (buffer) M32(buffer) = 0;
            SetLastError(ERROR_NOT_ENOUGH_MEMORY);
            return finish(c, 0, 7);
        }
        for (DWORD i = 0; i <= length; ++i) M16(block + i * 2) = static_cast<uint16_t>(temp[i]);
        if (buffer) M32(buffer) = block;
        finish(c, length, 7);
        return;
    }
    DWORD result = FormatMessageW(flags, nullptr, id, argument(c, 3), buffer ? pointer<WCHAR>(buffer) : nullptr, size, nullptr);
    finish(c, result, 7);
}
void bridge_IsDBCSLeadByteEx(Cpu *c) { finish(c, 0, 2); } /* the kit's code pages (1252, 437, 65001) have no lead bytes */
void bridge_Beep(Cpu *c)
{
    log_unimplemented("Beep", "the kit has no beep device");
    SetLastError(ERROR_NOT_SUPPORTED);
    finish(c, 0, 2);
}
void bridge_RemoveDirectoryA(Cpu *c)
{
    BOOL ok = RemoveDirectoryA(pointer<char>(argument(c, 0)));
    finish(c, static_cast<uint32_t>(ok), 1);
}
void bridge_HeapValidate(Cpu *c) { finish(c, 1, 3); } /* the guest heap has no block headers that could disagree */
void bridge_HeapCompact(Cpu *c)
{
    log_unimplemented("HeapCompact", "the guest heap cannot be compacted");
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    finish(c, 0, 2);
}
void bridge_HeapWalk(Cpu *c)
{
    /* No entry list to walk: one call reports the end, as Windows does after the last entry. */
    SetLastError(ERROR_NO_MORE_ITEMS);
    finish(c, 0, 2);
}
void bridge_GetFileInformationByHandle(Cpu *c)
{
    BY_HANDLE_FILE_INFORMATION info = {};
    BOOL ok = GetFileInformationByHandle(object_of(argument(c, 0)), argument(c, 1) ? &info : nullptr);
    if (ok && argument(c, 1)) std::memcpy(&M8(argument(c, 1)), &info, sizeof info);
    finish(c, static_cast<uint32_t>(ok), 2);
}
void bridge_PeekNamedPipe(Cpu *c)
{
    log_unimplemented("PeekNamedPipe", "pipes are not implemented");
    for (size_t i = 1; i < 6; ++i) if (argument(c, i)) M32(argument(c, i)) = 0;
    SetLastError(ERROR_INVALID_HANDLE);
    finish(c, 0, 6);
}
/* A converted program is a windowed one: GetStdHandle returns no console handle, so the console
 * calls that need one fail with ERROR_INVALID_HANDLE as they do on Windows without a console. */
static void no_console(Cpu *c, const char *name, size_t args)
{
    log_unimplemented(name, "a windowed program has no console handle");
    SetLastError(ERROR_INVALID_HANDLE);
    finish(c, 0, args);
}
void bridge_GetConsoleWindow(Cpu *c) { finish(c, 0, 0); } /* NULL when there is no console */
void bridge_AllocConsole(Cpu *c)
{
    log_unimplemented("AllocConsole", "the kit does not open consoles");
    SetLastError(ERROR_NOT_SUPPORTED);
    finish(c, 0, 0);
}
void bridge_FreeConsole(Cpu *c) { finish(c, 1, 0); } /* no console is ever attached, so nothing is left attached */
void bridge_SetConsoleTitleA(Cpu *c) { no_console(c, "SetConsoleTitleA", 1); }
void bridge_GetConsoleOutputCP(Cpu *c) { finish(c, 437, 0); } /* the OEM code page the kit writes text in */
void bridge_SetConsoleMode(Cpu *c) { no_console(c, "SetConsoleMode", 2); }
void bridge_GetConsoleScreenBufferInfo(Cpu *c)
{
    if (argument(c, 1)) std::memset(&M8(argument(c, 1)), 0, 22);
    no_console(c, "GetConsoleScreenBufferInfo", 2);
}
void bridge_SetConsoleTextAttribute(Cpu *c) { no_console(c, "SetConsoleTextAttribute", 2); }
void bridge_SetConsoleWindowInfo(Cpu *c) { no_console(c, "SetConsoleWindowInfo", 3); }
void bridge_SetConsoleScreenBufferSize(Cpu *c) { no_console(c, "SetConsoleScreenBufferSize", 2); }
void bridge_WriteConsoleA(Cpu *c) { no_console(c, "WriteConsoleA", 5); }
void bridge_ReadConsoleA(Cpu *c) { no_console(c, "ReadConsoleA", 5); }
void bridge_ReadConsoleW(Cpu *c) { no_console(c, "ReadConsoleW", 5); }
void bridge_ReadConsoleInputA(Cpu *c) { no_console(c, "ReadConsoleInputA", 4); }
void bridge_ReadConsoleInputW(Cpu *c) { no_console(c, "ReadConsoleInputW", 4); }
void bridge_PeekConsoleInputA(Cpu *c) { no_console(c, "PeekConsoleInputA", 4); }
void bridge_GetNumberOfConsoleInputEvents(Cpu *c)
{
    if (argument(c, 1)) M32(argument(c, 1)) = 0;
    no_console(c, "GetNumberOfConsoleInputEvents", 2);
}
void bridge_GetPrivateProfileStructW(Cpu *c)
{
    log_unimplemented("GetPrivateProfileStructW", "binary profile structures are not implemented");
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    finish(c, 0, 5);
}
void bridge_WritePrivateProfileStructW(Cpu *c)
{
    log_unimplemented("WritePrivateProfileStructW", "binary profile structures are not implemented");
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    finish(c, 0, 5);
}
void bridge_GetTopWindow(Cpu *c)
{
    log_unimplemented("GetTopWindow", "the kit does not expose its window list");
    finish(c, 0, 1); /* NULL: no window to report */
}
void bridge_GetWindow(Cpu *c)
{
    log_unimplemented("GetWindow", "the kit does not expose its window list");
    finish(c, 0, 2); /* NULL: no such window in the walk */
}
void bridge_GetWindowThreadProcessId(Cpu *c)
{
    if (argument(c, 1)) M32(argument(c, 1)) = GetCurrentProcessId();
    finish(c, GetCurrentThreadId(), 2);
}
void bridge_UnregisterClassA(Cpu *c)
{
    log_unimplemented("UnregisterClassA", "the kit keeps window classes for the life of the program");
    SetLastError(ERROR_NOT_SUPPORTED);
    finish(c, 0, 2);
}
void bridge_ChangeDisplaySettingsA(Cpu *c)
{
    uint32_t settings = argument(c, 0);
    if (!settings) return finish(c, DISP_CHANGE_SUCCESSFUL, 2); /* already at the desktop's mode */
    DEVMODEA requested;
    std::memcpy(&requested, pointer<DEVMODEA>(settings), sizeof requested);
    DEVMODEA current = {};
    current.dmSize = sizeof current;
    if (EnumDisplaySettingsA(nullptr, ENUM_CURRENT_SETTINGS, &current) &&
        current.dmPelsWidth == requested.dmPelsWidth && current.dmPelsHeight == requested.dmPelsHeight &&
        current.dmBitsPerPel == requested.dmBitsPerPel) {
        return finish(c, DISP_CHANGE_SUCCESSFUL, 2);
    }
    log_unimplemented("ChangeDisplaySettingsA", "display modes cannot be changed");
    finish(c, static_cast<uint32_t>(DISP_CHANGE_FAILED), 2);
}
struct ResWanted {
    bool is_id;
    unsigned id;
    std::string text;
};
static bool resource_name_at(uint32_t value, bool wide, ResWanted &out)
{
    if (value < 0x10000) {
        out = {true, value, {}};
        return true;
    }
    out = {false, 0, {}};
    if (wide) {
        for (uint32_t i = 0; M16(value + i * 2); ++i) {
            uint16_t c = M16(value + i * 2);
            out.text += c < 128 ? static_cast<char>(c) : '?';
        }
    } else {
        out.text = pointer<char>(value);
    }
    return true;
}
static bool resource_name_matches(uint32_t root, uint32_t entry_name, const ResWanted &wanted)
{
    if (wanted.is_id) return !(entry_name & 0x80000000u) && (entry_name & 0xffff) == wanted.id;
    if (!(entry_name & 0x80000000u)) return false;
    uint32_t text = root + (entry_name & 0x7fffffffu);
    size_t length = M16(text);
    if (length != wanted.text.size()) return false;
    for (size_t i = 0; i < length; ++i) {
        uint16_t c = M16(text + 2 + static_cast<uint32_t>(i) * 2);
        unsigned char w = static_cast<unsigned char>(wanted.text[i]);
        unsigned a = c < 128 ? static_cast<unsigned>(std::toupper(static_cast<int>(c))) : c;
        unsigned b = std::toupper(static_cast<int>(w));
        if (a != b) return false;
    }
    return true;
}
static bool resource_child(uint32_t root, uint32_t directory, const ResWanted &wanted, uint32_t &next, bool &is_directory)
{
    uint32_t at = root + directory;
    unsigned count = M16(at + 12) + M16(at + 14);
    for (unsigned i = 0; i < count; ++i) {
        uint32_t entry = at + 16 + i * 8;
        if (!resource_name_matches(root, M32(entry), wanted)) continue;
        next = M32(entry + 4);
        is_directory = (next & 0x80000000u) != 0;
        return true;
    }
    return false;
}
static bool guest_resource_data(uint32_t base, const ResWanted &type, const ResWanted &name, uint16_t language,
                                uint32_t &address, uint32_t &size)
{
    if (M16(base) != 0x5a4d) return false; // MZ
    uint32_t pe = M32(base + 0x3c);
    if (pe >= 0x10000000u || M32(base + pe) != 0x4550) return false; // PE
    uint32_t optional = base + pe + 24;
    uint16_t magic = M16(optional);
    uint32_t directories = magic == 0x10b ? 96 : magic == 0x20b ? 112 : 0;
    if (!directories) return false;
    uint32_t rva = M32(optional + directories + 16), span = M32(optional + directories + 20);
    (void)span;
    if (!rva || base + rva < base) return false;
    uint32_t root = base + rva, next;
    bool is_directory;
    if (!resource_child(root, 0, type, next, is_directory) || !is_directory) return false;
    uint32_t type_next = next & 0x7fffffffu;
    if (!resource_child(root, type_next, name, next, is_directory) || !is_directory) return false;
    uint32_t name_next = next & 0x7fffffffu;
    uint32_t lang_dir = root + name_next;
    unsigned count = M16(lang_dir + 12) + M16(lang_dir + 14);
    uint32_t chosen = 0;
    bool have = false;
    for (unsigned i = 0; i < count; ++i) {
        uint32_t entry = lang_dir + 16 + i * 8;
        uint32_t entry_name = M32(entry), data = M32(entry + 4);
        if (data & 0x80000000u) continue;
        if (!have) chosen = data, have = true;
        bool is_id = !(entry_name & 0x80000000u);
        if (language && is_id && (entry_name & 0xffff) == language) { chosen = data; break; }
    }
    if (!have) return false;
    uint32_t data_entry = root + chosen;
    uint32_t data_rva = M32(data_entry), data_size = M32(data_entry + 4);
    if (!data_rva || base + data_rva < base) return false;
    address = base + data_rva;
    size = data_size;
    return true;
}
static std::unordered_map<uint32_t, std::pair<uint32_t, uint32_t>> guest_resources;
static uint32_t next_resource_handle = 0x6d000000u;
static uint32_t find_resource(uint32_t module, uint32_t name_arg, uint32_t type_arg, bool wide, bool extended, uint16_t language)
{
    if (module && module != guest_base && guest_module_name(module)) {
        ResWanted type{}, name{};
        resource_name_at(type_arg, wide, type);
        resource_name_at(name_arg, wide, name);
        uint32_t address = 0, size = 0;
        if (!guest_resource_data(module, type, name, language, address, size)) return 0;
        uint32_t handle = next_resource_handle;
        next_resource_handle += 4;
        guest_resources[handle] = {address, size};
        return handle;
    }
    HMODULE host = module ? static_cast<HMODULE>(object_of(module)) : nullptr;
    std::string name_storage, type_storage;
    LPCSTR name = nullptr, type = nullptr;
    if (wide) {
        if (name_arg < 0x10000) name = reinterpret_cast<LPCSTR>(static_cast<uintptr_t>(name_arg));
        else {
            for (uint32_t i = 0; M16(name_arg + i * 2); ++i) {
                uint16_t c = M16(name_arg + i * 2);
                name_storage += c < 128 ? static_cast<char>(c) : '?';
            }
            name = name_storage.c_str();
        }
        if (type_arg < 0x10000) type = reinterpret_cast<LPCSTR>(static_cast<uintptr_t>(type_arg));
        else {
            for (uint32_t i = 0; M16(type_arg + i * 2); ++i) {
                uint16_t c = M16(type_arg + i * 2);
                type_storage += c < 128 ? static_cast<char>(c) : '?';
            }
            type = type_storage.c_str();
        }
    } else {
        name = name_arg < 0x10000 ? reinterpret_cast<LPCSTR>(static_cast<uintptr_t>(name_arg)) : pointer<char>(name_arg);
        type = type_arg < 0x10000 ? reinterpret_cast<LPCSTR>(static_cast<uintptr_t>(type_arg)) : pointer<char>(type_arg);
    }
    HRSRC resource = extended ? FindResourceExA(host, type, name, language) : FindResourceA(host, name, type);
    return resource ? number_of(resource) : 0;
}
static void bridge_FindResourceA(Cpu *c) { finish(c, find_resource(argument(c, 0), argument(c, 1), argument(c, 2), false, false, 0), 3); }
void bridge_FindResourceW(Cpu *c) { finish(c, find_resource(argument(c, 0), argument(c, 1), argument(c, 2), true, false, 0), 3); }
static void bridge_FindResourceExA(Cpu *c) { finish(c, find_resource(argument(c, 0), argument(c, 2), argument(c, 1), false, true, argument(c, 3)), 4); }
static void bridge_FindResourceExW(Cpu *c) { finish(c, find_resource(argument(c, 0), argument(c, 2), argument(c, 1), true, true, argument(c, 3)), 4); }
static void bridge_LoadResource(Cpu *c)
{
    uint32_t handle = argument(c, 1);
    auto found = guest_resources.find(handle);
    if (found != guest_resources.end()) return finish(c, found->second.first, 2);
    HMODULE module = argument(c, 0) ? static_cast<HMODULE>(object_of(argument(c, 0))) : nullptr;
    void *data = LoadResource(module, handle ? static_cast<HRSRC>(object_of(handle)) : nullptr);
    finish(c, data ? guest_from_file(data) : 0, 2);
}
static void bridge_SizeofResource(Cpu *c)
{
    uint32_t handle = argument(c, 1);
    auto found = guest_resources.find(handle);
    if (found != guest_resources.end()) return finish(c, found->second.second, 2);
    HMODULE module = argument(c, 0) ? static_cast<HMODULE>(object_of(argument(c, 0))) : nullptr;
    finish(c, SizeofResource(module, handle ? static_cast<HRSRC>(object_of(handle)) : nullptr), 2);
}
void bridge_SetThreadAffinityMask(Cpu *c) { log_unimplemented("SetThreadAffinityMask", "thread affinity is not implemented"); SetLastError(ERROR_NOT_SUPPORTED); finish(c, 0, 2); }
void bridge_SetCriticalSectionSpinCount(Cpu *c) { finish(c, 0, 2); } /* the kit locks do not spin; previous count is 0 */
void bridge_OpenFile(Cpu *c)
{
    /* OFSTRUCT holds no pointers, so its 32-bit and 64-bit layouts are the same. */
    const char *path = argument(c, 0) ? pointer<const char>(argument(c, 0)) : nullptr;
    OFSTRUCT *info = argument(c, 1) ? pointer<OFSTRUCT>(argument(c, 1)) : nullptr;
    HFILE file = OpenFile(path, info, argument(c, 2));
    finish(c, static_cast<uint32_t>(file), 3);
}
void bridge_QueueUserWorkItem(Cpu *c)
{
    uint32_t callback = argument(c, 0), parameter = argument(c, 1);
    if (callback) {
        guest_helper([callback, parameter] {
            const uint32_t arguments[] = {parameter};
            return guest_callback(callback, arguments, 1);
        });
    }
    finish(c, 1, 3);
}
/* Fibers are not implemented, so every conversion fails honestly instead of handing out a fake fiber. */
void bridge_ConvertThreadToFiber(Cpu *c)
{
    log_unimplemented("ConvertThreadToFiber", "fibers are not implemented");
    SetLastError(ERROR_NOT_SUPPORTED);
    finish(c, 0, 1);
}
void bridge_ConvertFiberToThread(Cpu *c)
{
    log_unimplemented("ConvertFiberToThread", "fibers are not implemented");
    SetLastError(ERROR_NOT_SUPPORTED);
    finish(c, 0, 0);
}
void bridge_DeleteFiber(Cpu *c)
{
    log_unimplemented("DeleteFiber", "fibers are not implemented");
    finish(c, 0, 1);
}
void bridge_SwitchToFiber(Cpu *c)
{
    log_unimplemented("SwitchToFiber", "fibers are not implemented");
    finish(c, 0, 1);
}

void bridge_CryptAcquireContextA(Cpu *c)
{
    HCRYPTPROV provider = 0;
    BOOL ok = CryptAcquireContextA(&provider, pointer<const char>(argument(c, 1)) , pointer<const char>(argument(c, 2)),
        argument(c, 3), argument(c, 4));
    if (argument(c, 0)) M32(argument(c, 0)) = static_cast<uint32_t>(provider);
    finish(c, static_cast<uint32_t>(ok), 5);
}
void bridge_CryptReleaseContext(Cpu *c) { finish(c, static_cast<uint32_t>(CryptReleaseContext(static_cast<HCRYPTPROV>(argument(c, 0)), argument(c, 1))), 2); }
void bridge_CryptGenRandom(Cpu *c)
{
    BOOL ok = CryptGenRandom(static_cast<HCRYPTPROV>(argument(c, 0)), argument(c, 1), pointer<BYTE>(argument(c, 2)));
    finish(c, static_cast<uint32_t>(ok), 3);
}
void bridge_CreateEventW(Cpu *c)
{
    HANDLE h = CreateEventW(nullptr, argument(c, 1), argument(c, 2), argument(c, 3) ? pointer<const WCHAR>(argument(c, 3)) : nullptr);
    finish(c, number_of(h), 4);
}
void bridge_CreateSemaphoreW(Cpu *c)
{
    char name[128] = "";
    if (argument(c, 3)) WideCharToMultiByte(CP_ACP, 0, pointer<const WCHAR>(argument(c, 3)), -1, name, sizeof name, nullptr, nullptr);
    HANDLE h = CreateSemaphoreA(nullptr, static_cast<LONG>(argument(c, 1)), static_cast<LONG>(argument(c, 2)),
                                argument(c, 3) ? name : nullptr);
    finish(c, number_of(h), 4);
}
void bridge_GetFileInformation(Cpu *c)
{
    log_unimplemented("GetFileInformation", "the kit has no counterpart for this call");
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    finish(c, 0, 2);
}
void bridge_SetStretchBltMode(Cpu *c)
{
    static std::unordered_map<uint32_t, int> modes;
    uint32_t dc = argument(c, 0);
    int mode = static_cast<int>(argument(c, 1));
    if (!dc || mode < 1 || mode > 4) { /* BLACKONWHITE .. HALFTONE */
        SetLastError(ERROR_INVALID_PARAMETER);
        return finish(c, 0, 2);
    }
    auto found = modes.find(dc);
    int previous = found == modes.end() ? 3 /* COLORONCOLOR */ : found->second;
    modes[dc] = mode;
    /* The kit's blitter keeps one colour conversion; the mode is remembered and returned but not applied. */
    finish(c, static_cast<uint32_t>(previous), 2);
}
void bridge_CreateDIBSection(Cpu *c)
{
    uint32_t dc = argument(c, 0), info = argument(c, 1), usage = argument(c, 2), bits_out = argument(c, 3);
    if (bits_out) {
        M32(bits_out) = 0;
        /* The kit bitmap's pixels live in its own 64-bit memory, which a 32-bit program cannot address. */
        log_unimplemented("CreateDIBSection", "a program pointer to the DIB bits is not available");
        SetLastError(ERROR_NOT_SUPPORTED);
        return finish(c, 0, 6);
    }
    HBITMAP bitmap = CreateDIBSection(dc ? static_cast<HDC>(object_of(dc)) : nullptr,
        info ? pointer<const BITMAPINFO>(info) : nullptr, usage, nullptr,
        argument(c, 4) ? object_of(argument(c, 4)) : nullptr, argument(c, 5));
    finish(c, number_of(bitmap), 6);
}
void bridge_SetDIBits(Cpu *c)
{
    uint32_t dc_arg = argument(c, 0), bitmap_arg = argument(c, 1);
    UINT start = argument(c, 2), lines = argument(c, 3);
    uint32_t bits = argument(c, 4), info_at = argument(c, 5), usage = argument(c, 6);
    if (!bitmap_arg || !bits || !info_at || usage != DIB_RGB_COLORS) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return finish(c, 0, 7);
    }
    const BITMAPINFO *info = pointer<const BITMAPINFO>(info_at);
    const BITMAPINFOHEADER *header = &info->bmiHeader;
    if (header->biSize < sizeof *header || header->biWidth <= 0 || !header->biHeight || header->biPlanes != 1 ||
        (header->biCompression != BI_RGB && header->biCompression != BI_BITFIELDS)) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return finish(c, 0, 7);
    }
    int height = header->biHeight < 0 ? -header->biHeight : header->biHeight;
    if (start >= (UINT)height) return finish(c, 0, 7);
    if (lines > (UINT)height - start) lines = (UINT)height - start;
    if (!lines) return finish(c, 0, 7);
    HDC dc = CreateCompatibleDC(dc_arg ? static_cast<HDC>(object_of(dc_arg)) : nullptr);
    if (!dc) return finish(c, 0, 7);
    HGDIOBJ old = SelectObject(dc, object_of(bitmap_arg));
    if (!old) {
        DeleteDC(dc);
        SetLastError(ERROR_INVALID_HANDLE);
        return finish(c, 0, 7);
    }
    int top_down = header->biHeight < 0;
    int y = top_down ? (int)start : height - (int)start - (int)lines;
    int copied = SetDIBitsToDevice(dc, 0, y, header->biWidth, lines, 0, 0, 0, lines, pointer<const void>(bits),
                                   info, DIB_RGB_COLORS);
    SelectObject(dc, old);
    DeleteDC(dc);
    finish(c, static_cast<uint32_t>(copied > 0 ? lines : 0), 7);
}

void bridge_ExpandEnvironmentStringsA(Cpu *c)
{
    char buffer[32768] = {};
    uint32_t source = argument(c, 0), destination = argument(c, 1), capacity = argument(c, 2);
    DWORD count = ExpandEnvironmentStringsA(pointer<const char>(source), buffer, sizeof buffer);
    if (destination && capacity) {
        uint32_t used = std::min<DWORD>(count ? count - 1 : 0, capacity ? capacity - 1 : 0);
        std::memcpy(pointer<char>(destination), buffer, used);
        pointer<char>(destination)[used] = 0;
    }
    finish(c, count, 3);
}
void bridge_GlobalMemoryStatus(Cpu *c)
{
    uint32_t out = argument(c, 0);
    if (!out) return finish(c, 0, 1);
    MEMORYSTATUS status = {};
    GlobalMemoryStatus(&status);
    M32(out) = 32, M32(out + 4) = status.dwMemoryLoad;
    M32(out + 8) = clamp_u32(status.dwTotalPhys), M32(out + 12) = clamp_u32(status.dwAvailPhys);
    M32(out + 16) = clamp_u32(status.dwTotalPageFile), M32(out + 20) = clamp_u32(status.dwAvailPageFile);
    M32(out + 24) = 0x7ffeffffu, M32(out + 28) = 0x7ffeffffu;
    finish(c, 0, 1);
}
void bridge_RegOpenKeyA(Cpu *c)
{
    HKEY key = nullptr;
    LONG result = RegOpenKeyA(static_cast<HKEY>(object_of(argument(c, 0))), pointer<const char>(argument(c, 1)), &key);
    if (argument(c, 2)) M32(argument(c, 2)) = key ? number_of(key) : 0;
    finish(c, static_cast<uint32_t>(result), 3);
}
void bridge_RegEnumKeyA(Cpu *c)
{
    LONG result = RegEnumKeyA(static_cast<HKEY>(object_of(argument(c, 0))), argument(c, 1),
        argument(c, 2) ? pointer<char>(argument(c, 2)) : nullptr, argument(c, 3));
    finish(c, static_cast<uint32_t>(result), 4);
}
void bridge_RegGetValueA(Cpu *c)
{
    LONG result = RegGetValueA(static_cast<HKEY>(object_of(argument(c, 0))),
        argument(c, 1) ? pointer<const char>(argument(c, 1)) : nullptr,
        argument(c, 2) ? pointer<const char>(argument(c, 2)) : nullptr, argument(c, 3),
        argument(c, 4) ? pointer<DWORD>(argument(c, 4)) : nullptr,
        argument(c, 5) ? pointer<void>(argument(c, 5)) : nullptr,
        argument(c, 6) ? pointer<DWORD>(argument(c, 6)) : nullptr);
    finish(c, static_cast<uint32_t>(result), 7);
}
void bridge_RegGetValueW(Cpu *c)
{
    LONG result = RegGetValueW(static_cast<HKEY>(object_of(argument(c, 0))),
        argument(c, 1) ? pointer<const WCHAR>(argument(c, 1)) : nullptr,
        argument(c, 2) ? pointer<const WCHAR>(argument(c, 2)) : nullptr, argument(c, 3),
        argument(c, 4) ? pointer<DWORD>(argument(c, 4)) : nullptr,
        argument(c, 5) ? pointer<void>(argument(c, 5)) : nullptr,
        argument(c, 6) ? pointer<DWORD>(argument(c, 6)) : nullptr);
    finish(c, static_cast<uint32_t>(result), 7);
}
void bridge_SHGetFolderPathA(Cpu *c)
{
    char path[MAX_PATH] = {};
    HWND owner = argument(c, 0) ? static_cast<HWND>(object_of(argument(c, 0))) : nullptr;
    HRESULT result = SHGetFolderPathA(owner, static_cast<int>(argument(c, 1)), nullptr, argument(c, 3), path);
    if (argument(c, 4)) {
        if (SUCCEEDED(result)) std::strcpy(pointer<char>(argument(c, 4)), path);
        else pointer<char>(argument(c, 4))[0] = 0;
    }
    finish(c, static_cast<uint32_t>(result), 5);
}
void bridge_SHGetFolderPathW(Cpu *c)
{
    HWND owner = argument(c, 0) ? static_cast<HWND>(object_of(argument(c, 0))) : nullptr;
    HRESULT result = SHGetFolderPathW(owner, static_cast<int>(argument(c, 1)), nullptr, argument(c, 3),
                                      pointer<WCHAR>(argument(c, 4)));
    finish(c, static_cast<uint32_t>(result), 5);
}
static void bridge_InitCommonControls(Cpu *c) { InitCommonControls(); finish(c, 0, 0); }
static void bridge_LoadAccelerators(Cpu *c)
{
    log_unimplemented("LoadAccelerators", "accelerator tables are not implemented");
    SetLastError(ERROR_NOT_SUPPORTED);
    finish(c, 0, 2);
}
static void bridge_TranslateAccelerator(Cpu *c) { finish(c, 0, 3); } /* no table was loaded, so nothing translates */
static void bridge_DestroyAccelerator(Cpu *c)
{
    SetLastError(ERROR_INVALID_HANDLE);
    finish(c, 0, 1);
}
static void bridge_RegSetValueA(Cpu *c)
{
    HKEY key = argument(c, 0) ? static_cast<HKEY>(object_of(argument(c, 0))) : nullptr;
    const char *subkey = argument(c, 1) ? pointer<char>(argument(c, 1)) : nullptr;
    const char *data = argument(c, 3) ? pointer<char>(argument(c, 3)) : "";
    /* Microsoft documents cbData as ignored; the size comes from the ending zero. */
    DWORD size = static_cast<DWORD>(std::strlen(data) + 1);
    HKEY opened = nullptr;
    LONG result = ERROR_SUCCESS;
    if (subkey) {
        result = RegCreateKeyExA(key, subkey, 0, nullptr, 0, KEY_WRITE, nullptr, &opened, nullptr);
        if (result == ERROR_SUCCESS) key = opened;
    }
    if (result == ERROR_SUCCESS) result = RegSetValueExA(key, "", 0, REG_SZ, reinterpret_cast<const BYTE *>(data), size);
    if (opened) RegCloseKey(opened);
    finish(c, static_cast<uint32_t>(result), 5);
}
static void bridge_ConvertDefaultLocale(Cpu *c)
{
    uint32_t locale = argument(c, 0);
    if (!locale || locale == LOCALE_USER_DEFAULT) locale = GetUserDefaultLCID();
    else if (locale == LOCALE_SYSTEM_DEFAULT) locale = GetSystemDefaultLCID();
    finish(c, locale, 1);
}
/* dbghelp reports failure, like the kit's own entries: macOS and Linux write their crash reports. */
static void no_symbols(Cpu *c, const char *name, size_t args)
{
    log_unimplemented(name, "debug symbols are not available");
    SetLastError(ERROR_NOT_SUPPORTED);
    finish(c, 0, args);
}
void bridge_SymGetModuleInfo64(Cpu *c) { no_symbols(c, "SymGetModuleInfo64", 4); }
static DWORD sym_options;
void bridge_SymGetOptions(Cpu *c) { finish(c, sym_options, 0); }
void bridge_SymSetOptions(Cpu *c)
{
    DWORD previous = sym_options;
    sym_options = argument(c, 0);
    finish(c, previous, 1);
}
void bridge_SymLoadModule64(Cpu *c) { no_symbols(c, "SymLoadModule64", 7); }
void bridge_SymGetLineFromAddr64(Cpu *c) { no_symbols(c, "SymGetLineFromAddr64", 5); }
void bridge_SymGetSymFromAddr64(Cpu *c) { no_symbols(c, "SymGetSymFromAddr64", 5); }
void bridge_MiniDumpWriteDump(Cpu *c) { no_symbols(c, "MiniDumpWriteDump", 7); }

/* IP_ADAPTER_INFO as a 32-bit program sees it (640 bytes, IP_ADDR_STRING is 40). The kit's
 * GetAdaptersAddresses has the real addresses; this turns them into the older layout. */
static void adapter_ip(char *out, uint32_t address)
{
    const unsigned char *bytes = reinterpret_cast<const unsigned char *>(&address);
    char text[16];
    std::snprintf(text, sizeof text, "%u.%u.%u.%u", bytes[0], bytes[1], bytes[2], bytes[3]);
    std::memcpy(out, text, std::strlen(text) + 1);
}
static void adapter_mask(char *out, unsigned prefix)
{
    unsigned char bytes[4];
    for (int i = 0; i < 4; ++i) {
        unsigned bits = prefix > (unsigned)(8 * i) ? prefix - 8 * i : 0;
        bytes[i] = bits >= 8 ? 0xff : bits ? (unsigned char)(0xff << (8 - bits)) : 0;
    }
    char text[16];
    std::snprintf(text, sizeof text, "%u.%u.%u.%u", bytes[0], bytes[1], bytes[2], bytes[3]);
    std::memcpy(out, text, std::strlen(text) + 1);
}
static void adapter_text(char *out, size_t room, const WCHAR *text)
{
    size_t at = 0;
    if (text) {
        for (; text[at] && at + 1 < room; ++at) out[at] = text[at] < 128 ? (char)text[at] : '?';
    }
    if (room) out[at] = 0;
}
void bridge_GetAdaptersInfo(Cpu *c)
{
    uint32_t out = argument(c, 0), size_at = argument(c, 1);
    if (!size_at) return finish(c, ERROR_INVALID_PARAMETER, 2);
    ULONG size = 0;
    ULONG result = GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_GATEWAYS, nullptr, nullptr, &size);
    if (result == ERROR_NO_DATA) {
        M32(size_at) = 0;
        return finish(c, ERROR_NO_DATA, 2);
    }
    if (result != ERROR_BUFFER_OVERFLOW && result != NO_ERROR) return finish(c, result, 2);
    std::vector<uint64_t> storage(size / 8 + 1);
    PIP_ADAPTER_ADDRESSES first = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(storage.data());
    if (size) {
        result = GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_GATEWAYS, nullptr, first, &size);
        if (result == ERROR_NO_DATA) {
            M32(size_at) = 0;
            return finish(c, ERROR_NO_DATA, 2);
        }
        if (result != NO_ERROR) return finish(c, result, 2);
    } else {
        first = nullptr;
    }
    const uint32_t ADAPTER = 640, LIST = 428, ADDRESS = 40;
    uint32_t count = 0;
    for (auto *a = first; a; a = a->Next) ++count;
    uint32_t needed = count * ADAPTER;
    uint32_t room = M32(size_at);
    M32(size_at) = needed;
    if (!out || room < needed) return finish(c, ERROR_BUFFER_OVERFLOW, 2);
    std::memset(&M8(out), 0, needed);
    uint32_t at = out;
    for (auto *a = first; a; a = a->Next, at += ADAPTER) {
        M32(at) = a->Next ? at + ADAPTER : 0; /* Next */
        if (a->AdapterName) {
            size_t length = std::strlen(a->AdapterName);
            if (length > 259) length = 259;
            std::memcpy(pointer<char>(at + 8), a->AdapterName, length + 1);
        }
        adapter_text(pointer<char>(at + 268), 132, a->Description ? a->Description : a->FriendlyName);
        M32(at + 400) = 0; /* AddressLength: the kit does not give a hardware address */
        M32(at + 412) = a->IfIndex;
        M32(at + 416) = a->IfType;
        IP_ADAPTER_UNICAST_ADDRESS *unicast = a->FirstUnicastAddress;
        if (unicast && unicast->Address.lpSockaddr && unicast->Address.iSockaddrLength >= (INT)sizeof(sockaddr_in) &&
            unicast->Address.lpSockaddr->sa_family == AF_INET) {
            auto *in = reinterpret_cast<const sockaddr_in *>(unicast->Address.lpSockaddr);
            adapter_ip(pointer<char>(at + LIST + 4), in->sin_addr.s_addr);
            adapter_mask(pointer<char>(at + LIST + 20), unicast->OnLinkPrefixLength);
        }
        IP_ADAPTER_GATEWAY_ADDRESS_LH *gateway = a->FirstGatewayAddress;
        if (gateway && gateway->Address.lpSockaddr && gateway->Address.iSockaddrLength >= (INT)sizeof(sockaddr_in) &&
            gateway->Address.lpSockaddr->sa_family == AF_INET) {
            auto *in = reinterpret_cast<const sockaddr_in *>(gateway->Address.lpSockaddr);
            adapter_ip(pointer<char>(at + LIST + ADDRESS + 4), in->sin_addr.s_addr);
        }
    }
    finish(c, NO_ERROR, 2);
}

} // namespace

BRIDGE_TABLE(guest_bridge_extra) {
    {"GetUserNameA", bridge_GetUserNameA}, {"GetUserNameW", bridge_GetUserNameW},
    {"PathAppendW", bridge_PathAppendW},
    {"CoCreateGuid", bridge_CoCreateGuid}, {"CLSIDFromString", bridge_CLSIDFromString}, {"PropVariantClear", bridge_PropVariantClear},
    {"GetClipCursor", bridge_GetClipCursor}, {"MapWindowPoints", bridge_MapWindowPoints},
    {"CharLowerBuffA", bridge_CharLowerBuffA}, {"GetKeyboardLayout", bridge_GetKeyboardLayout},
    {"OpenClipboard", bridge_OpenClipboard}, {"CloseClipboard", bridge_CloseClipboard}, {"EmptyClipboard", bridge_EmptyClipboard},
    {"GetClipboardData", bridge_GetClipboardData}, {"SetClipboardData", bridge_SetClipboardData}, {"wsprintfW", bridge_wsprintfW},
    {"acmFormatSuggest", bridge_acmFormatSuggest}, {"acmStreamOpen", bridge_acmStreamOpen}, {"acmStreamConvert", bridge_acmStreamConvert},
    {"acmStreamPrepareHeader", bridge_acmStreamPrepareHeader}, {"acmStreamUnprepareHeader", bridge_acmStreamUnprepareHeader},
    {"acmStreamSize", bridge_acmStreamSize},
    {"SetFileAttributesW", bridge_SetFileAttributesW}, {"SetLocalTime", bridge_SetLocalTime},
    {"GetSystemTimeAdjustment", bridge_GetSystemTimeAdjustment},
    {"FormatMessageA", bridge_FormatMessageA}, {"FormatMessageW", bridge_FormatMessageW},
    {"IsDBCSLeadByteEx", bridge_IsDBCSLeadByteEx}, {"Beep", bridge_Beep},
    {"RemoveDirectoryA", bridge_RemoveDirectoryA}, {"HeapValidate", bridge_HeapValidate}, {"HeapCompact", bridge_HeapCompact}, {"HeapWalk", bridge_HeapWalk},
    {"GetFileInformationByHandle", bridge_GetFileInformationByHandle}, {"PeekNamedPipe", bridge_PeekNamedPipe},
    {"GetConsoleWindow", bridge_GetConsoleWindow}, {"AllocConsole", bridge_AllocConsole}, {"FreeConsole", bridge_FreeConsole},
    {"SetConsoleTitleA", bridge_SetConsoleTitleA}, {"GetConsoleOutputCP", bridge_GetConsoleOutputCP}, {"SetConsoleMode", bridge_SetConsoleMode},
    {"GetConsoleScreenBufferInfo", bridge_GetConsoleScreenBufferInfo},
    {"SetConsoleTextAttribute", bridge_SetConsoleTextAttribute}, {"SetConsoleWindowInfo", bridge_SetConsoleWindowInfo},
    {"SetConsoleScreenBufferSize", bridge_SetConsoleScreenBufferSize}, {"WriteConsoleA", bridge_WriteConsoleA},
    {"ReadConsoleA", bridge_ReadConsoleA}, {"ReadConsoleW", bridge_ReadConsoleW}, {"ReadConsoleInputA", bridge_ReadConsoleInputA},
    {"ReadConsoleInputW", bridge_ReadConsoleInputW}, {"PeekConsoleInputA", bridge_PeekConsoleInputA},
    {"GetNumberOfConsoleInputEvents", bridge_GetNumberOfConsoleInputEvents},
    {"GetPrivateProfileStructW", bridge_GetPrivateProfileStructW}, {"WritePrivateProfileStructW", bridge_WritePrivateProfileStructW},
    {"GetTopWindow", bridge_GetTopWindow}, {"GetWindow", bridge_GetWindow}, {"GetWindowThreadProcessId", bridge_GetWindowThreadProcessId},
    {"UnregisterClassA", bridge_UnregisterClassA}, {"ChangeDisplaySettingsA", bridge_ChangeDisplaySettingsA},
    {"FindResourceA", bridge_FindResourceA}, {"FindResourceW", bridge_FindResourceW},
    {"FindResourceExA", bridge_FindResourceExA}, {"FindResourceExW", bridge_FindResourceExW},
    {"ConvertDefaultLocale", bridge_ConvertDefaultLocale}, {"RegSetValueA", bridge_RegSetValueA},
    {"COMCTL32#17", bridge_InitCommonControls},
    {"LoadAcceleratorsA", bridge_LoadAccelerators}, {"LoadAcceleratorsW", bridge_LoadAccelerators},
    {"TranslateAcceleratorA", bridge_TranslateAccelerator}, {"TranslateAcceleratorW", bridge_TranslateAccelerator},
    {"DestroyAcceleratorTable", bridge_DestroyAccelerator},
    {"LoadResource", bridge_LoadResource}, {"SizeofResource", bridge_SizeofResource},
    {"SetThreadAffinityMask", bridge_SetThreadAffinityMask},
    {"SetCriticalSectionSpinCount", bridge_SetCriticalSectionSpinCount},
    {"OpenFile", bridge_OpenFile}, {"QueueUserWorkItem", bridge_QueueUserWorkItem},
    {"ConvertThreadToFiber", bridge_ConvertThreadToFiber}, {"ConvertFiberToThread", bridge_ConvertFiberToThread},
    {"DeleteFiber", bridge_DeleteFiber}, {"SwitchToFiber", bridge_SwitchToFiber},
    {"CryptAcquireContextA", bridge_CryptAcquireContextA}, {"CryptReleaseContext", bridge_CryptReleaseContext},
    {"CryptGenRandom", bridge_CryptGenRandom}, {"CreateEventW", bridge_CreateEventW}, {"CreateSemaphoreW", bridge_CreateSemaphoreW},
    {"SetStretchBltMode", bridge_SetStretchBltMode}, {"CreateDIBSection", bridge_CreateDIBSection}, {"SetDIBits", bridge_SetDIBits},
    {"ExpandEnvironmentStringsA", bridge_ExpandEnvironmentStringsA}, {"GlobalMemoryStatus", bridge_GlobalMemoryStatus},
    {"RegOpenKeyA", bridge_RegOpenKeyA}, {"RegEnumKeyA", bridge_RegEnumKeyA},
    {"RegGetValueA", bridge_RegGetValueA}, {"RegGetValueW", bridge_RegGetValueW},
    {"SHGetFolderPathA", bridge_SHGetFolderPathA}, {"SHGetFolderPathW", bridge_SHGetFolderPathW},
    {"SymGetModuleInfo64", bridge_SymGetModuleInfo64}, {"SymGetOptions", bridge_SymGetOptions}, {"SymSetOptions", bridge_SymSetOptions},
    {"SymLoadModule64", bridge_SymLoadModule64}, {"SymGetLineFromAddr64", bridge_SymGetLineFromAddr64},
    {"SymGetSymFromAddr64", bridge_SymGetSymFromAddr64}, {"MiniDumpWriteDump", bridge_MiniDumpWriteDump},
    {"GetAdaptersInfo", bridge_GetAdaptersInfo},
    {nullptr, nullptr},
};
