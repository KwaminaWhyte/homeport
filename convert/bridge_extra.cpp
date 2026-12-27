// Older Windows calls needed by games of the DirectX 9 era and their runtime DLLs.
#include "bridge.h"
#include "threads.h"

#include <commctrl.h>
#include <mmsystem.h>
#include <shlobj.h>
#include <wincrypt.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>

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
void bridge_SHGetSpecialFolderPathW(Cpu *c)
{
    char path[MAX_PATH] = {};
    HWND owner = argument(c, 0) ? static_cast<HWND>(object_of(argument(c, 0))) : nullptr;
    BOOL ok = SHGetSpecialFolderPathA(owner, path, static_cast<int>(argument(c, 2)), argument(c, 3));
    if (ok) put_wide(argument(c, 1), path, MAX_PATH);
    finish(c, static_cast<uint32_t>(ok), 4);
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
void bridge_PropVariantClear(Cpu *c) { finish(c, static_cast<uint32_t>(S_OK), 1); }

void bridge_ClipCursor(Cpu *c) { finish(c, 1, 1); }
void bridge_GetClipCursor(Cpu *c)
{
    uint32_t out = argument(c, 0);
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
void bridge_OpenClipboard(Cpu *c) { finish(c, 0, 1); }
void bridge_CloseClipboard(Cpu *c) { finish(c, 1, 0); }
void bridge_EmptyClipboard(Cpu *c) { finish(c, 1, 0); }
void bridge_GetClipboardData(Cpu *c) { finish(c, 0, 1); }
void bridge_SetClipboardData(Cpu *c) { finish(c, 0, 2); }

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


void acm_result(Cpu *c, size_t args) { finish(c, MMSYSERR_NOTSUPPORTED, args); }
void bridge_acmFormatSuggest(Cpu *c) { acm_result(c, 5); }
void bridge_acmStreamOpen(Cpu *c) { if (argument(c, 0)) M32(argument(c, 0)) = 0; acm_result(c, 8); }
void bridge_acmStreamConvert(Cpu *c) { acm_result(c, 3); }
void bridge_acmStreamPrepareHeader(Cpu *c) { acm_result(c, 3); }
void bridge_acmStreamUnprepareHeader(Cpu *c) { acm_result(c, 3); }
void bridge_acmStreamSize(Cpu *c) { if (argument(c, 2)) M32(argument(c, 2)) = 0; acm_result(c, 4); }

void bridge_GetSystemDirectoryW(Cpu *c) { put_wide(argument(c, 0), "C:\\Windows\\System32", argument(c, 1)); finish(c, argument(c, 0) ? 19 : 0, 2); }
void bridge_GetSystemWindowsDirectoryW(Cpu *c) { put_wide(argument(c, 0), "C:\\Windows", argument(c, 1)); finish(c, argument(c, 0) ? 10 : 0, 2); }
void bridge_GetLongPathNameW(Cpu *c)
{
    uint32_t from = argument(c, 0), to = argument(c, 1), cap = argument(c, 2);
    std::string text = get_wide(from);
    if (to && cap) put_wide(to, text, cap);
    finish(c, static_cast<uint32_t>(text.size()), 3);
}
void bridge_SetFileAttributesW(Cpu *c) { finish(c, 1, 2); }
void bridge_SetLocalTime(Cpu *c) { finish(c, 1, 1); }
void bridge_GetSystemTimeAdjustment(Cpu *c)
{
    if (argument(c, 0)) M32(argument(c, 0)) = 156250;
    if (argument(c, 1)) M32(argument(c, 1)) = 156250;
    if (argument(c, 2)) M32(argument(c, 2)) = 0;
    finish(c, 1, 3);
}
void bridge_GetStringTypeExW(Cpu *c) { finish(c, 0, 5); }
void bridge_FormatMessageW(Cpu *c) { finish(c, 0, 7); }
void bridge_IsDBCSLeadByteEx(Cpu *c) { finish(c, 0, 2); }
void bridge_DebugBreak(Cpu *c) { finish(c, 0, 0); }
void bridge_Beep(Cpu *c) { finish(c, 1, 2); }
void bridge_RemoveDirectoryA(Cpu *c)
{
    BOOL ok = RemoveDirectoryA(pointer<char>(argument(c, 0)));
    finish(c, static_cast<uint32_t>(ok), 1);
}
void bridge_HeapValidate(Cpu *c) { finish(c, 1, 3); }
void bridge_HeapCompact(Cpu *c) { finish(c, 0, 2); }
void bridge_HeapWalk(Cpu *c) { finish(c, 0, 2); }
void bridge_GetFileInformationByHandle(Cpu *c)
{
    BY_HANDLE_FILE_INFORMATION info = {};
    BOOL ok = GetFileInformationByHandle(object_of(argument(c, 0)), argument(c, 1) ? &info : nullptr);
    if (ok && argument(c, 1)) std::memcpy(&M8(argument(c, 1)), &info, sizeof info);
    finish(c, static_cast<uint32_t>(ok), 2);
}
void bridge_PeekNamedPipe(Cpu *c)
{
    for (size_t i = 1; i < 6; ++i) if (argument(c, i)) M32(argument(c, i)) = 0;
    finish(c, 0, 6);
}
void bridge_GetConsoleWindow(Cpu *c) { finish(c, 0, 0); }
void bridge_AllocConsole(Cpu *c) { finish(c, 1, 0); }
void bridge_FreeConsole(Cpu *c) { finish(c, 1, 0); }
void bridge_SetConsoleTitleA(Cpu *c) { finish(c, 1, 1); }
void bridge_GetConsoleOutputCP(Cpu *c) { finish(c, 437, 0); }
void bridge_SetConsoleMode(Cpu *c) { finish(c, 1, 2); }
void bridge_GetConsoleMode(Cpu *c) { if (argument(c, 1)) M32(argument(c, 1)) = 0; finish(c, 1, 2); }
void bridge_GetConsoleScreenBufferInfo(Cpu *c) { if (argument(c, 1)) std::memset(&M8(argument(c, 1)), 0, 22); finish(c, 0, 2); }
void bridge_SetConsoleTextAttribute(Cpu *c) { finish(c, 1, 2); }
void bridge_SetConsoleWindowInfo(Cpu *c) { finish(c, 1, 3); }
void bridge_SetConsoleScreenBufferSize(Cpu *c) { finish(c, 1, 2); }
void bridge_WriteConsoleA(Cpu *c) { finish(c, 0, 5); }
void bridge_ReadConsoleA(Cpu *c) { finish(c, 0, 5); }
void bridge_ReadConsoleW(Cpu *c) { finish(c, 0, 5); }
void bridge_ReadConsoleInputA(Cpu *c) { finish(c, 0, 4); }
void bridge_ReadConsoleInputW(Cpu *c) { finish(c, 0, 4); }
void bridge_PeekConsoleInputA(Cpu *c) { finish(c, 0, 4); }
void bridge_GetNumberOfConsoleInputEvents(Cpu *c) { if (argument(c, 1)) M32(argument(c, 1)) = 0; finish(c, 0, 2); }
void bridge_GetPrivateProfileStructW(Cpu *c) { finish(c, 0, 5); }
void bridge_WritePrivateProfileStructW(Cpu *c) { finish(c, 0, 5); }
void bridge_GetTopWindow(Cpu *c) { finish(c, 0, 1); }
void bridge_GetWindow(Cpu *c) { finish(c, 0, 2); }
void bridge_GetWindowThreadProcessId(Cpu *c)
{
    if (argument(c, 1)) M32(argument(c, 1)) = GetCurrentProcessId();
    finish(c, GetCurrentThreadId(), 2);
}
void bridge_UnregisterClassA(Cpu *c) { finish(c, 1, 2); }
void bridge_ChangeDisplaySettingsA(Cpu *c) { finish(c, 0 /* DISP_CHANGE_SUCCESSFUL */, 2); }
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
void bridge_SetThreadAffinityMask(Cpu *c) { finish(c, 1, 2); }
void bridge_SetCriticalSectionSpinCount(Cpu *c) { finish(c, 0, 2); }
void bridge_LockFile(Cpu *c) { finish(c, 1, 5); }
void bridge_UnlockFile(Cpu *c) { finish(c, 1, 5); }
void bridge_OpenFile(Cpu *c) { finish(c, 0xffffffffu, 3); }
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
void bridge_ConvertThreadToFiber(Cpu *c) { finish(c, 1, 1); }
void bridge_ConvertFiberToThread(Cpu *c) { finish(c, 1, 0); }
void bridge_DeleteFiber(Cpu *c) { finish(c, 0, 1); }
void bridge_SwitchToFiber(Cpu *c) { finish(c, 0, 1); }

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
    HANDLE h = CreateSemaphoreA(nullptr, static_cast<LONG>(argument(c, 1)), static_cast<LONG>(argument(c, 2)), nullptr);
    finish(c, number_of(h), 4);
}
void bridge_GetFileInformation(Cpu *c) { finish(c, 0, 2); }
void bridge_SetStretchBltMode(Cpu *c) { finish(c, 1, 2); }
void bridge_CreateDIBSection(Cpu *c) { if (argument(c, 3)) M32(argument(c, 3)) = 0; finish(c, 0, 6); }
void bridge_SetDIBits(Cpu *c) { finish(c, 0, 7); }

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
    M32(out + 8) = static_cast<uint32_t>(status.dwTotalPhys), M32(out + 12) = static_cast<uint32_t>(status.dwAvailPhys);
    M32(out + 16) = static_cast<uint32_t>(status.dwTotalPageFile), M32(out + 20) = static_cast<uint32_t>(status.dwAvailPageFile);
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
void bridge_SHGetFolderPathA(Cpu *c)
{
    char path[MAX_PATH] = {};
    HWND owner = argument(c, 0) ? static_cast<HWND>(object_of(argument(c, 0))) : nullptr;
    HRESULT result = SHGetFolderPathA(owner, static_cast<int>(argument(c, 1)), nullptr, argument(c, 3), path);
    if (SUCCEEDED(result) && argument(c, 4)) std::strcpy(pointer<char>(argument(c, 4)), path);
    finish(c, static_cast<uint32_t>(result), 5);
}
void bridge_SHGetFolderPathW(Cpu *c)
{
    HWND owner = argument(c, 0) ? static_cast<HWND>(object_of(argument(c, 0))) : nullptr;
    HRESULT result = SHGetFolderPathW(owner, static_cast<int>(argument(c, 1)), nullptr, argument(c, 3),
                                      pointer<WCHAR>(argument(c, 4)));
    finish(c, static_cast<uint32_t>(result), 5);
}
static void bridge_GetShortPathNameA(Cpu *c)
{
    const char *source = pointer<const char>(argument(c, 0));
    size_t length = source ? std::strlen(source) : 0;
    uint32_t out = argument(c, 1), capacity = argument(c, 2);
    if (out && capacity) {
        size_t copy = std::min<size_t>(length, capacity - 1);
        std::memcpy(pointer<char>(out), source, copy);
        pointer<char>(out)[copy] = 0;
    }
    finish(c, static_cast<uint32_t>(length + 1), 3);
}
static void bridge_GetShortPathNameW(Cpu *c)
{
    uint32_t in = argument(c, 0), out = argument(c, 1), capacity = argument(c, 2);
    size_t length = 0;
    while (in && M16(in + static_cast<uint32_t>(length) * 2)) ++length;
    if (out && capacity) {
        size_t copy = std::min<size_t>(length, capacity - 1);
        for (size_t i = 0; i < copy; ++i) M16(out + static_cast<uint32_t>(i) * 2) = M16(in + static_cast<uint32_t>(i) * 2);
        M16(out + static_cast<uint32_t>(copy) * 2) = 0;
    }
    finish(c, static_cast<uint32_t>(length + 1), 3);
}
static void bridge_GetLastActivePopup(Cpu *c)
{
    uint32_t hwnd = argument(c, 0);
    if (!hwnd) hwnd = number_of(GetActiveWindow());
    finish(c, hwnd, 1);
}
static void bridge_InitCommonControls(Cpu *c) { InitCommonControls(); finish(c, 0, 0); }
static void bridge_LoadAccelerators(Cpu *c) { finish(c, 1, 2); }
static void bridge_TranslateAccelerator(Cpu *c) { finish(c, 0, 3); }
static void bridge_DestroyAccelerator(Cpu *c) { finish(c, 1, 1); }
static void bridge_RegSetValueA(Cpu *c)
{
    HKEY key = argument(c, 0) ? static_cast<HKEY>(object_of(argument(c, 0))) : nullptr;
    const char *subkey = argument(c, 1) ? pointer<char>(argument(c, 1)) : nullptr;
    const char *data = argument(c, 3) ? pointer<char>(argument(c, 3)) : "";
    DWORD size = argument(c, 4);
    if (!size) size = static_cast<DWORD>(std::strlen(data) + 1);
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
void bridge_SymGetModuleInfo64(Cpu *c) { finish(c, 0, 4); }
void bridge_SymGetOptions(Cpu *c) { finish(c, 0, 0); }
void bridge_SymSetOptions(Cpu *c) { finish(c, 0, 1); }
void bridge_SymLoadModule64(Cpu *c) { finish(c, 0, 7); }
void bridge_SymGetLineFromAddr64(Cpu *c) { finish(c, 0, 5); }
void bridge_SymGetSymFromAddr64(Cpu *c) { finish(c, 0, 5); }
void bridge_MiniDumpWriteDump(Cpu *c) { finish(c, 0, 7); }
void bridge_GetAdaptersInfo(Cpu *c)
{
    if (argument(c, 1)) M32(argument(c, 1)) = 0;
    finish(c, 232 /* ERROR_NO_DATA */, 2);
}

} // namespace

BRIDGE_TABLE(guest_bridge_extra) {
    {"GetUserNameA", bridge_GetUserNameA}, {"GetUserNameW", bridge_GetUserNameW},
    {"SHGetSpecialFolderPathW", bridge_SHGetSpecialFolderPathW}, {"PathAppendW", bridge_PathAppendW},
    {"CoCreateGuid", bridge_CoCreateGuid}, {"CLSIDFromString", bridge_CLSIDFromString}, {"PropVariantClear", bridge_PropVariantClear},
    {"ClipCursor", bridge_ClipCursor}, {"GetClipCursor", bridge_GetClipCursor}, {"MapWindowPoints", bridge_MapWindowPoints},
    {"CharLowerBuffA", bridge_CharLowerBuffA}, {"GetKeyboardLayout", bridge_GetKeyboardLayout},
    {"OpenClipboard", bridge_OpenClipboard}, {"CloseClipboard", bridge_CloseClipboard}, {"EmptyClipboard", bridge_EmptyClipboard},
    {"GetClipboardData", bridge_GetClipboardData}, {"SetClipboardData", bridge_SetClipboardData}, {"wsprintfW", bridge_wsprintfW},
    {"acmFormatSuggest", bridge_acmFormatSuggest}, {"acmStreamOpen", bridge_acmStreamOpen}, {"acmStreamConvert", bridge_acmStreamConvert},
    {"acmStreamPrepareHeader", bridge_acmStreamPrepareHeader}, {"acmStreamUnprepareHeader", bridge_acmStreamUnprepareHeader},
    {"acmStreamSize", bridge_acmStreamSize},
    {"GetSystemDirectoryW", bridge_GetSystemDirectoryW}, {"GetSystemWindowsDirectoryW", bridge_GetSystemWindowsDirectoryW},
    {"GetLongPathNameW", bridge_GetLongPathNameW}, {"SetFileAttributesW", bridge_SetFileAttributesW}, {"SetLocalTime", bridge_SetLocalTime},
    {"GetSystemTimeAdjustment", bridge_GetSystemTimeAdjustment}, {"GetStringTypeExW", bridge_GetStringTypeExW}, {"FormatMessageW", bridge_FormatMessageW},
    {"IsDBCSLeadByteEx", bridge_IsDBCSLeadByteEx}, {"DebugBreak", bridge_DebugBreak}, {"Beep", bridge_Beep},
    {"RemoveDirectoryA", bridge_RemoveDirectoryA}, {"HeapValidate", bridge_HeapValidate}, {"HeapCompact", bridge_HeapCompact}, {"HeapWalk", bridge_HeapWalk},
    {"GetFileInformationByHandle", bridge_GetFileInformationByHandle}, {"PeekNamedPipe", bridge_PeekNamedPipe},
    {"GetConsoleWindow", bridge_GetConsoleWindow}, {"AllocConsole", bridge_AllocConsole}, {"FreeConsole", bridge_FreeConsole},
    {"SetConsoleTitleA", bridge_SetConsoleTitleA}, {"GetConsoleOutputCP", bridge_GetConsoleOutputCP}, {"SetConsoleMode", bridge_SetConsoleMode},
    {"GetConsoleMode", bridge_GetConsoleMode}, {"GetConsoleScreenBufferInfo", bridge_GetConsoleScreenBufferInfo},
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
    {"GetLastActivePopup", bridge_GetLastActivePopup}, {"COMCTL32#17", bridge_InitCommonControls},
    {"LoadAcceleratorsA", bridge_LoadAccelerators}, {"LoadAcceleratorsW", bridge_LoadAccelerators},
    {"TranslateAcceleratorA", bridge_TranslateAccelerator}, {"TranslateAcceleratorW", bridge_TranslateAccelerator},
    {"DestroyAcceleratorTable", bridge_DestroyAccelerator},
    {"GetShortPathNameA", bridge_GetShortPathNameA}, {"GetShortPathNameW", bridge_GetShortPathNameW},
    {"LoadResource", bridge_LoadResource}, {"SizeofResource", bridge_SizeofResource},
    {"SetThreadAffinityMask", bridge_SetThreadAffinityMask},
    {"SetCriticalSectionSpinCount", bridge_SetCriticalSectionSpinCount}, {"LockFile", bridge_LockFile}, {"UnlockFile", bridge_UnlockFile},
    {"OpenFile", bridge_OpenFile}, {"QueueUserWorkItem", bridge_QueueUserWorkItem},
    {"ConvertThreadToFiber", bridge_ConvertThreadToFiber}, {"ConvertFiberToThread", bridge_ConvertFiberToThread},
    {"DeleteFiber", bridge_DeleteFiber}, {"SwitchToFiber", bridge_SwitchToFiber},
    {"CryptAcquireContextA", bridge_CryptAcquireContextA}, {"CryptReleaseContext", bridge_CryptReleaseContext},
    {"CryptGenRandom", bridge_CryptGenRandom}, {"CreateEventW", bridge_CreateEventW}, {"CreateSemaphoreW", bridge_CreateSemaphoreW},
    {"SetStretchBltMode", bridge_SetStretchBltMode}, {"CreateDIBSection", bridge_CreateDIBSection}, {"SetDIBits", bridge_SetDIBits},
    {"ExpandEnvironmentStringsA", bridge_ExpandEnvironmentStringsA}, {"GlobalMemoryStatus", bridge_GlobalMemoryStatus},
    {"RegOpenKeyA", bridge_RegOpenKeyA}, {"RegEnumKeyA", bridge_RegEnumKeyA},
    {"SHGetFolderPathA", bridge_SHGetFolderPathA}, {"SHGetFolderPathW", bridge_SHGetFolderPathW},
    {"SymGetModuleInfo64", bridge_SymGetModuleInfo64}, {"SymGetOptions", bridge_SymGetOptions}, {"SymSetOptions", bridge_SymSetOptions},
    {"SymLoadModule64", bridge_SymLoadModule64}, {"SymGetLineFromAddr64", bridge_SymGetLineFromAddr64},
    {"SymGetSymFromAddr64", bridge_SymGetSymFromAddr64}, {"MiniDumpWriteDump", bridge_MiniDumpWriteDump},
    {"GetAdaptersInfo", bridge_GetAdaptersInfo},
    {nullptr, nullptr},
};
