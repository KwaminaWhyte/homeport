// Older Windows calls needed by games of the DirectX 9 era and their runtime DLLs.
#include "../../kit/src/platform/posix/format_message.h"
#include "bridge.h"
#include "../../kit/src/window/kit.h"
#include "threads.h"
#include "../../kit/src/compat/gdi_native.h"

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
#include <memory>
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
    if (at) {
        const uint32_t kind = M16(at);
        if (kind == 30 || kind == 31 || kind == 72) guest_task_free(M32(at + 8)); // VT_LPSTR, VT_LPWSTR, VT_CLSID
        else if (kind == 65 || kind == 0x1011) guest_task_free(M32(at + 12));    // VT_BLOB, VT_VECTOR | VT_UI1
        else if (kind == 13 && M32(at + 8)) {                                    // VT_UNKNOWN
            IUnknown *object = com_any_object(M32(at + 8));
            if (!object->Release()) com_ended(object);
        }
        std::memset(&M8(at), 0, 16);
    }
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
// The program's lists have four bytes for each.
uint64_t insert_number(void *list, int index) { return M32(guest_address(list) + 4 * static_cast<uint32_t>(index)); }
const void *insert_text(uint64_t address) { return pointer<const void>(static_cast<uint32_t>(address)); }
template <bool Wide> void format_message(Cpu *c)
{
    const uint32_t flags = argument(c, 0), source = argument(c, 1), buffer = argument(c, 4), size = argument(c, 5), unit = Wide ? 2 : 1;
    uint32_t list = argument(c, 6);
    if (!buffer) return SetLastError(ERROR_INVALID_PARAMETER), finish(c, 0, 7);
    if (list && !(flags & FORMAT_MESSAGE_ARGUMENT_ARRAY)) list = M32(list);
    if (flags & FORMAT_MESSAGE_ALLOCATE_BUFFER) M32(buffer) = 0;
    const void *from = !source ? nullptr : flags & FORMAT_MESSAGE_FROM_STRING ? pointer<const void>(source) : flags & FORMAT_MESSAGE_FROM_HMODULE ? object_of(source) : nullptr;
    const KitInserts inserts = {list ? pointer(list) : nullptr, insert_number, insert_text, 8};
    size_t length = 0;
    std::unique_ptr<void, decltype(&std::free)> made(kit_format_message(flags, from, argument(c, 2), list ? &inserts : nullptr, Wide, &length), std::free);
    if (!made) return finish(c, 0, 7);
    const uint32_t whole = static_cast<uint32_t>(length) + 1;
    uint32_t to = buffer;
    if (flags & FORMAT_MESSAGE_ALLOCATE_BUFFER) M32(buffer) = to = guest_alloc(std::max(whole, size) * unit);
    else if (whole > size) return SetLastError(ERROR_INSUFFICIENT_BUFFER), finish(c, 0, 7);
    if (!to) return SetLastError(ERROR_NOT_ENOUGH_MEMORY), finish(c, 0, 7);
    std::memcpy(&M8(to), made.get(), whole * unit);
    finish(c, whole - 1, 7);
}
void bridge_IsDBCSLeadByteEx(Cpu *c) { finish(c, kit_lead_byte(argument(c, 0), static_cast<uint8_t>(argument(c, 1))), 2); }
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
void bridge_HeapValidate(Cpu *c) { finish(c, !argument(c, 2) || guest_is_block(argument(c, 2)), 3); }
void bridge_HeapCompact(Cpu *c)
{
    log_unimplemented("HeapCompact", "the guest heap cannot be compacted");
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    finish(c, 0, 2);
}
void bridge_HeapWalk(Cpu *c) // the regions are left out, and all heaps are one
{
    const uint32_t entry = argument(c, 1);
    GuestBlock block = {M32(entry), 0, 0, false};
    const bool more = guest_next_block(&block);
    if (more) {
        std::memset(&M8(entry), 0, 28);
        M32(entry) = block.address, M32(entry + 4) = block.size;
        M8(entry + 8) = 16, M8(entry + 9) = static_cast<uint8_t>(block.piece), M16(entry + 10) = block.freed ? 0 : 4; // PROCESS_HEAP_ENTRY_BUSY
    } else SetLastError(ERROR_NO_MORE_ITEMS);
    finish(c, more, 2);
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
    DWORD told[3] = {}; // copied, there, left of this message
    const BOOL good = PeekNamedPipe(object_of(argument(c, 0)), argument(c, 1) ? &M8(argument(c, 1)) : nullptr, argument(c, 2), &told[0], &told[1], &told[2]);
    for (size_t i = 0; i < 3; ++i) if (argument(c, i + 3)) M32(argument(c, i + 3)) = told[i];
    finish(c, static_cast<uint32_t>(good), 6);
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
static uint32_t resource_size(uint32_t module, uint32_t handle)
{
    const auto found = guest_resources.find(handle);
    if (found != guest_resources.end()) return found->second.second;
    return SizeofResource(module ? static_cast<HMODULE>(object_of(module)) : nullptr, handle ? static_cast<HRSRC>(object_of(handle)) : nullptr);
}
static uint32_t load_resource(uint32_t module, uint32_t handle)
{
    const auto found = guest_resources.find(handle);
    if (found != guest_resources.end()) return found->second.first;
    void *data = LoadResource(module ? static_cast<HMODULE>(object_of(module)) : nullptr, handle ? static_cast<HRSRC>(object_of(handle)) : nullptr);
    uint32_t address = data ? guest_from_file(data) : 0;
    if (data && !address) { // of a file that was loaded as data, which is not in the program's memory yet
        const uint32_t size = resource_size(module, handle);
        address = guest_alloc(size ? size : 1);
        std::memcpy(pointer<char>(address), data, size);
        guest_resources[handle] = {address, size};
    }
    return address;
}
static void bridge_LoadResource(Cpu *c) { finish(c, load_resource(argument(c, 0), argument(c, 1)), 2); }
static void bridge_SizeofResource(Cpu *c) { finish(c, resource_size(argument(c, 0), argument(c, 1)), 2); }
void bridge_SetThreadAffinityMask(Cpu *c) { log_unimplemented("SetThreadAffinityMask", "thread affinity is not implemented"); SetLastError(ERROR_NOT_SUPPORTED); finish(c, 0, 2); }
void bridge_SetCriticalSectionSpinCount(Cpu *c) { finish(c, 0, 2); } /* the kit locks do not spin; previous count is 0 */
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
// The program draws on the pixels itself, so they are in its own memory.
void bridge_CreateDIBSection(Cpu *c)
{
    uint32_t info = argument(c, 1), bits_out = argument(c, 3), bits = 0;
    if (bits_out) M32(bits_out) = 0;
    HBITMAP bitmap = CreateDIBSection(take<HDC>(argument(c, 0)), info ? pointer<const BITMAPINFO>(info) : nullptr, argument(c, 2), nullptr,
        argument(c, 4) ? object_of(argument(c, 4)) : nullptr, argument(c, 5));
    RRGdiBitmapInfo made;
    if (bitmap && rr_gdi_bitmap_info(reinterpret_cast<RRGdiObject *>(bitmap), &made)) {
        bits = guest_alloc(static_cast<uint32_t>(made.stride) * static_cast<uint32_t>(made.height));
        if (!bits || !rr_gdi_lend_bits(reinterpret_cast<RRGdiObject *>(bitmap), &M8(bits), [](void *gone) { guest_free(guest_address(gone)); })) {
            DeleteObject(bitmap);
            SetLastError(ERROR_NOT_ENOUGH_MEMORY);
            return finish(c, 0, 6);
        }
    }
    if (bits_out) M32(bits_out) = bits;
    finish(c, number_of(bitmap), 6);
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

bool guest_find_resource(uint32_t module, uint32_t name, uint32_t type, uint32_t &address, uint32_t &size, bool wide) // for bridge_d3dx_pictures.cpp
{
    const uint32_t handle = find_resource(module, name, type, wide, false, 0);
    if (!handle) return false;
    size = resource_size(module, handle);
    return (address = load_resource(module, handle)) != 0;
}
bool guest_find_resource(uint32_t module, uint32_t name, uint32_t type, uint32_t &address, uint32_t &size) // for bridge_x_files.cpp
{
    return guest_find_resource(module, name, type, address, size, false);
}

BRIDGE_TABLE(guest_bridge_extra) {
    {"GetUserNameA", bridge_GetUserNameA}, {"GetUserNameW", bridge_GetUserNameW},
    {"PathAppendW", bridge_PathAppendW},
    {"CoCreateGuid", bridge_CoCreateGuid}, {"CLSIDFromString", bridge_CLSIDFromString}, {"PropVariantClear", bridge_PropVariantClear},
    {"GetClipCursor", bridge_GetClipCursor}, {"MapWindowPoints", bridge_MapWindowPoints},
    {"CharLowerBuffA", bridge_CharLowerBuffA}, 
    {"wsprintfW", bridge_wsprintfW},
    {"SetFileAttributesW", bridge_SetFileAttributesW}, {"SetLocalTime", bridge_SetLocalTime},
    {"GetSystemTimeAdjustment", bridge_GetSystemTimeAdjustment},
    {"FormatMessageA", format_message<false>}, {"FormatMessageW", format_message<true>},
    {"IsDBCSLeadByteEx", bridge_IsDBCSLeadByteEx}, {"Beep", bridge_Beep},
    {"RemoveDirectoryA", bridge_RemoveDirectoryA}, {"HeapValidate", bridge_HeapValidate}, {"HeapCompact", bridge_HeapCompact}, {"HeapWalk", bridge_HeapWalk},
    {"GetFileInformationByHandle", bridge_GetFileInformationByHandle}, {"PeekNamedPipe", bridge_PeekNamedPipe},
    {"GetPrivateProfileStructW", bridge_GetPrivateProfileStructW}, {"WritePrivateProfileStructW", bridge_WritePrivateProfileStructW},
    {"FindResourceA", bridge_FindResourceA}, {"FindResourceW", bridge_FindResourceW},
    {"FindResourceExA", bridge_FindResourceExA}, {"FindResourceExW", bridge_FindResourceExW},
    {"ConvertDefaultLocale", bridge_ConvertDefaultLocale}, {"RegSetValueA", bridge_RegSetValueA},
    {"LoadResource", bridge_LoadResource}, {"SizeofResource", bridge_SizeofResource},
    {"SetThreadAffinityMask", bridge_SetThreadAffinityMask},
    {"SetCriticalSectionSpinCount", bridge_SetCriticalSectionSpinCount},
    {"CryptAcquireContextA", bridge_CryptAcquireContextA}, {"CryptReleaseContext", bridge_CryptReleaseContext},
    {"CryptGenRandom", bridge_CryptGenRandom}, {"CreateEventW", bridge_CreateEventW}, {"CreateSemaphoreW", bridge_CreateSemaphoreW},
    {"CreateDIBSection", bridge_CreateDIBSection},
    {"ExpandEnvironmentStringsA", bridge_ExpandEnvironmentStringsA},
    {"RegOpenKeyA", bridge_RegOpenKeyA}, {"RegEnumKeyA", bridge_RegEnumKeyA},
    {"RegGetValueA", bridge_RegGetValueA}, {"RegGetValueW", bridge_RegGetValueW},
    {"SHGetFolderPathA", bridge_SHGetFolderPathA}, {"SHGetFolderPathW", bridge_SHGetFolderPathW},
    {"GetAdaptersInfo", bridge_GetAdaptersInfo},
    {nullptr, nullptr},
};
