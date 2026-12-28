// Memory, files, resources, and what the C library linked into the program asks for when it starts and ends.
#include "bridge.h"

#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <unordered_set>
#include <vector>

std::string narrow(const uint16_t *text);

extern "C" char **environ;

static bool guest_trace()
{
    static const bool on = std::getenv("GUEST_TRACE") != nullptr;
    return on;
}
static void log_unimplemented(const char *name, const char *why)
{
    if (guest_trace()) std::fprintf(stderr, "%s: %s\n", name, why);
}

// Memory belongs to the program's own 4 GB.
static uint32_t allocate(uint32_t size, bool zero)
{
    uint32_t address = guest_alloc(size);
    if (address && zero) std::memset(&M8(address), 0, size);
    return address;
}
static uint32_t reallocate(uint32_t old, uint32_t size, bool zero)
{
    uint32_t before = guest_size(old), address = allocate(size, false);
    if (!address) return 0;
    std::memcpy(&M8(address), &M8(old), std::min(size, before));
    if (zero && size > before) std::memset(&M8(address + before), 0, size - before);
    guest_free(old);
    return address;
}
static const uint32_t PROCESS_HEAP = 0x50000000u;
static void bridge_GetProcessHeap(Cpu *c) { finish(c, PROCESS_HEAP, 0); }
static void bridge_HeapCreate(Cpu *c) { finish(c, PROCESS_HEAP, 3); }
static void bridge_HeapDestroy(Cpu *c) { finish(c, 1, 1); } /* one guest heap, which outlives any handle */
static void bridge_HeapAlloc(Cpu *c) { finish(c, allocate(argument(c, 2), argument(c, 1) & HEAP_ZERO_MEMORY), 3); }
static void bridge_HeapFree(Cpu *c) { guest_free(argument(c, 2)); finish(c, 1, 3); }
static void bridge_HeapSize(Cpu *c) { finish(c, guest_size(argument(c, 2)), 3); }
static void bridge_HeapReAlloc(Cpu *c)
{
    if (argument(c, 1) & 0x10) { // HEAP_REALLOC_IN_PLACE_ONLY
        finish(c, 0, 4);
        return;
    }
    finish(c, reallocate(argument(c, 2), argument(c, 3), argument(c, 1) & HEAP_ZERO_MEMORY), 4);
}
static void bridge_GlobalAlloc(Cpu *c) { finish(c, allocate(argument(c, 1), argument(c, 0) & LMEM_ZEROINIT), 2); } // a handle is the address itself
static void bridge_GlobalReAlloc(Cpu *c) { finish(c, reallocate(argument(c, 0), argument(c, 1), argument(c, 2) & LMEM_ZEROINIT), 3); }
static void bridge_GlobalFree(Cpu *c) { guest_free(argument(c, 0)); finish(c, 0, 1); }
static void bridge_GlobalLock(Cpu *c) { finish(c, argument(c, 0), 1); }
static void bridge_GlobalUnlock(Cpu *c) { finish(c, 1, 1); } /* GlobalLock returns the pointer itself and keeps no count */
static void bridge_GlobalSize(Cpu *c) { finish(c, guest_size(argument(c, 0)), 1); }
static void bridge_VirtualAlloc(Cpu *c)
{
    uint32_t address = argument(c, 0), size = argument(c, 1), type = argument(c, 2);
    if (!address || type & MEM_RESERVE) address = guest_reserve(address, size);
    if (address && type & MEM_COMMIT) guest_commit(address, size);
    finish(c, address, 4);
}
static void bridge_VirtualFree(Cpu *c) { finish(c, 1, 3); } /* the arena is never given back to the host */
// The whole 4 GB can be asked about, but only a page at a time.
static void bridge_VirtualQuery(Cpu *c)
{
    uint32_t page = argument(c, 0) & ~0xfffu, out = argument(c, 1);
    if (argument(c, 2) < 28) return finish(c, 0, 3);
    bool image = page >= guest_base && page - guest_base < M32(guest_base + M32(guest_base + 60) + 80), there = guest_is_committed(page);
    M32(out) = page, M32(out + 4) = image ? guest_base : page, M32(out + 8) = PAGE_READWRITE, M32(out + 12) = 0x1000;
    M32(out + 16) = there ? MEM_COMMIT : MEM_FREE, M32(out + 20) = there ? PAGE_READWRITE : PAGE_NOACCESS, M32(out + 24) = !there ? 0 : image ? 0x1000000 : 0x20000;
    finish(c, 28, 3);
}
static void bridge_VirtualProtect(Cpu *c) { M32(argument(c, 3)) = PAGE_READWRITE; finish(c, 1, 4); } /* every guest page stays readable and writable */

static void bridge_LockResource(Cpu *c) { finish(c, argument(c, 0), 1); }
static void bridge_FreeResource(Cpu *c) { finish(c, 0, 1); }

// Files. Wide names are for the C library, which opens every file with them.
static void bridge_CreateFileA(Cpu *c)
{
    finish(c, number_of(CreateFileA(pointer<char>(argument(c, 0)), argument(c, 1), argument(c, 2), nullptr, argument(c, 4), argument(c, 5), nullptr)), 7);
}
static void bridge_CreateFileW(Cpu *c)
{
    finish(c, number_of(CreateFileW(pointer<const WCHAR>(argument(c, 0)), argument(c, 1), argument(c, 2), nullptr, argument(c, 4), argument(c, 5), nullptr)), 7);
}
template <class Buffer, BOOL(WINAPI *F)(HANDLE, Buffer, DWORD, LPDWORD, LPOVERLAPPED)> static void read_or_write(Cpu *c)
{
    uint32_t overlap_at = argument(c, 4);
    OVERLAPPED overlap = {};
    if (overlap_at) {
        overlap.Internal = M32(overlap_at);
        overlap.InternalHigh = M32(overlap_at + 4);
        overlap.Offset = M32(overlap_at + 8);
        overlap.OffsetHigh = M32(overlap_at + 12);
        uint32_t event = M32(overlap_at + 16);
        overlap.hEvent = event ? object_of(event) : nullptr;
    }
    DWORD moved = 0;
    BOOL result = argument(c, 0)
        ? F(object_of(argument(c, 0)), pointer(argument(c, 1)), argument(c, 2), &moved, overlap_at ? &overlap : nullptr)
        : FALSE;
    if (argument(c, 3)) M32(argument(c, 3)) = moved;
    if (overlap_at) {
        M32(overlap_at) = static_cast<uint32_t>(overlap.Internal);
        M32(overlap_at + 4) = static_cast<uint32_t>(overlap.InternalHigh);
    }
    finish(c, static_cast<uint32_t>(result), 5);
}
static void bridge_GetOverlappedResult(Cpu *c)
{
    uint32_t overlap_at = argument(c, 1);
    DWORD moved = 0;
    BOOL result = FALSE;
    if (overlap_at) {
        OVERLAPPED overlap = {};
        overlap.Internal = M32(overlap_at);
        overlap.InternalHigh = M32(overlap_at + 4);
        overlap.Offset = M32(overlap_at + 8);
        overlap.OffsetHigh = M32(overlap_at + 12);
        uint32_t event = M32(overlap_at + 16);
        overlap.hEvent = event ? object_of(event) : nullptr;
        result = GetOverlappedResult(argument(c, 0) ? object_of(argument(c, 0)) : nullptr, &overlap, &moved, argument(c, 3));
        M32(overlap_at) = static_cast<uint32_t>(overlap.Internal);
        M32(overlap_at + 4) = static_cast<uint32_t>(overlap.InternalHigh);
    }
    if (argument(c, 2)) M32(argument(c, 2)) = moved;
    finish(c, static_cast<uint32_t>(result), 4);
}
static void bridge_SetFilePointerEx(Cpu *c)
{
    LARGE_INTEGER by, now = {};
    by.LowPart = argument(c, 1), by.HighPart = static_cast<LONG>(argument(c, 2));
    BOOL result = SetFilePointerEx(object_of(argument(c, 0)), by, &now, argument(c, 4));
    if (argument(c, 3)) M64(argument(c, 3)) = static_cast<uint64_t>(now.QuadPart);
    finish(c, static_cast<uint32_t>(result), 5);
}
static void bridge_GetFileType(Cpu *c)
{
    uint32_t file = argument(c, 0);
    finish(c, file ? GetFileType(object_of(file)) : 0, 1);
}
/* A windowed program starts with no standard handles; SetStdHandle records whatever the program chose. */
static uint32_t std_handles[3];
static int std_handle_index(uint32_t which)
{
    if (which == static_cast<uint32_t>(-10)) return 0;
    if (which == static_cast<uint32_t>(-11)) return 1;
    if (which == static_cast<uint32_t>(-12)) return 2;
    return -1;
}
static void bridge_GetStdHandle(Cpu *c)
{
    int index = std_handle_index(argument(c, 0));
    if (index < 0) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return finish(c, 0xffffffffu, 1);
    }
    finish(c, std_handles[index], 1);
}
static void bridge_SetStdHandle(Cpu *c)
{
    int index = std_handle_index(argument(c, 0));
    if (index < 0) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return finish(c, 0, 2);
    }
    std_handles[index] = argument(c, 1);
    finish(c, 1, 2);
}
static DWORD module_file_name(uint32_t handle, char *name, DWORD size)
{
    if (!size) return 0;
    if (!handle || handle == guest_base) return GetModuleFileNameA(nullptr, name, size);
    if (const char *module = guest_module_name(handle)) {
        char own[MAX_PATH];
        DWORD count = GetModuleFileNameA(nullptr, own, sizeof own);
        std::string path = own;
        size_t slash = path.find_last_of("\\/");
        path = (slash == std::string::npos ? std::string() : path.substr(0, slash + 1)) + module;
        DWORD used = (DWORD)std::min<size_t>(path.size(), size - 1);
        std::memcpy(name, path.data(), used);
        name[used] = 0;
        return used;
    }
    return GetModuleFileNameA(static_cast<HMODULE>(object_of(handle)), name, size);
}
static void bridge_GetModuleFileNameA(Cpu *c)
{
    char name[MAX_PATH * 4];
    DWORD count = module_file_name(argument(c, 0), name, sizeof name), size = argument(c, 2), out = argument(c, 1);
    if (out && size) {
        DWORD used = std::min<DWORD>(count, size - 1);
        std::memcpy(&M8(out), name, used);
        M8(out + used) = 0;
        count = used;
    }
    finish(c, count, 3);
}
static void bridge_GetModuleFileNameW(Cpu *c)
{
    char name[MAX_PATH * 4];
    DWORD room = argument(c, 2), out = argument(c, 1);
    if (!out || !room) {
        SetLastError(ERROR_INVALID_PARAMETER);
        finish(c, 0, 3);
        return;
    }
    module_file_name(argument(c, 0), name, sizeof name);
    WCHAR wide[MAX_PATH * 4];
    int made = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, name, -1, wide, MAX_PATH * 4);
    if (made <= 0) made = MultiByteToWideChar(CP_ACP, 0, name, -1, wide, MAX_PATH * 4);
    if (made <= 0) {
        M16(out) = 0;
        SetLastError(ERROR_NO_UNICODE_TRANSLATION);
        finish(c, 0, 3);
        return;
    }
    DWORD length = static_cast<DWORD>(made - 1);
    if (length >= room) {
        for (DWORD i = 0; i + 1 < room; ++i) M16(out + i * 2) = static_cast<uint16_t>(wide[i]);
        M16(out + (room - 1) * 2) = 0;
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        finish(c, room, 3);
        return;
    }
    for (DWORD i = 0; i <= length; ++i) M16(out + i * 2) = static_cast<uint16_t>(wide[i]);
    finish(c, length, 3);
}

// Start-up and shut-down.
static uint32_t cleared(uint32_t address, uint32_t size) { std::memset(&M8(address), 0, size); return address; }
static void bridge_GetStartupInfo(Cpu *c) { M32(cleared(argument(c, 0), 68)) = 68; finish(c, 0, 1); }
static uint32_t command_line(bool wide)
{
    const char *text = GetCommandLineA();
    if (!wide) {
        size_t size = std::strlen(text) + 1;
        uint32_t line = guest_alloc(static_cast<uint32_t>(size));
        std::memcpy(&M8(line), text, size);
        return line;
    }
    int needed = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, nullptr, 0);
    if (needed <= 0) needed = MultiByteToWideChar(CP_ACP, 0, text, -1, nullptr, 0);
    if (needed <= 0) needed = static_cast<int>(std::strlen(text)) + 1;
    std::vector<WCHAR> broad(static_cast<size_t>(needed), 0);
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, broad.data(), needed) <= 0 &&
        MultiByteToWideChar(CP_ACP, 0, text, -1, broad.data(), needed) <= 0) {
        for (size_t i = 0; i < broad.size(); ++i) broad[i] = static_cast<uint8_t>(text[i]);
    }
    uint32_t line = guest_alloc(static_cast<uint32_t>(broad.size() * 2));
    for (size_t i = 0; i < broad.size(); ++i) M16(line + static_cast<uint32_t>(i * 2)) = broad[i];
    return line;
}
static void bridge_GetCommandLineA(Cpu *c) { static uint32_t line = command_line(false); finish(c, line, 0); }
static void bridge_GetCommandLineW(Cpu *c) { static uint32_t line = command_line(true); finish(c, line, 0); }

/* The environment block: each entry NAME=VALUE, ended by an empty entry. The host environment is
 * UTF-8, so the wide form widens it and the 8-bit form hands out its bytes. */
static std::unordered_set<uint32_t> env_blocks;
static std::vector<WCHAR> widen_env_entry(const char *text)
{
    int needed = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, nullptr, 0);
    if (needed <= 0) needed = MultiByteToWideChar(CP_ACP, 0, text, -1, nullptr, 0);
    if (needed <= 1) return {};
    std::vector<WCHAR> out(static_cast<size_t>(needed), 0);
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, out.data(), needed) <= 0)
        MultiByteToWideChar(CP_ACP, 0, text, -1, out.data(), needed);
    out.resize(static_cast<size_t>(needed - 1));
    return out;
}
static uint32_t environment_block(bool wide)
{
    uint32_t block = 0;
    if (!wide) {
        size_t total = 2;
        for (char **entry = environ; entry && *entry; ++entry) total += std::strlen(*entry) + 1;
        block = guest_alloc(static_cast<uint32_t>(total));
        if (!block) return 0;
        char *out = pointer<char>(block);
        size_t at = 0;
        for (char **entry = environ; entry && *entry; ++entry) {
            size_t length = std::strlen(*entry);
            std::memcpy(out + at, *entry, length);
            at += length + 1;
        }
        out[at] = 0;
    } else {
        std::vector<std::vector<WCHAR>> entries;
        size_t total = 2;
        for (char **entry = environ; entry && *entry; ++entry) {
            auto wide_entry = widen_env_entry(*entry);
            if (wide_entry.empty()) continue;
            total += wide_entry.size() + 1;
            entries.push_back(std::move(wide_entry));
        }
        block = guest_alloc(static_cast<uint32_t>(total * 2));
        if (!block) return 0;
        size_t at = 0;
        for (const auto &entry : entries) {
            for (WCHAR ch : entry) M16(block + static_cast<uint32_t>(at++ * 2)) = ch;
            M16(block + static_cast<uint32_t>(at++ * 2)) = 0;
        }
        M16(block + static_cast<uint32_t>(at * 2)) = 0;
    }
    env_blocks.insert(block);
    return block;
}
static void bridge_GetEnvironmentStringsA(Cpu *c) { finish(c, environment_block(false), 0); }
static void bridge_GetEnvironmentStringsW(Cpu *c) { finish(c, environment_block(true), 0); }
static void bridge_FreeEnvironmentStrings(Cpu *c)
{
    uint32_t block = argument(c, 0);
    auto found = env_blocks.find(block);
    if (found != env_blocks.end()) {
        env_blocks.erase(found);
        guest_free(block);
    }
    finish(c, 1, 1);
}
static void bridge_GetVersion(Cpu *c) { finish(c, 0x23f00206u, 0); } // Windows 8.1, as GetVersion reports without a manifest
static void bridge_GetVersionExA(Cpu *c)
{
    uint32_t out = argument(c, 0), size = M32(out);
    M32(cleared(out, size)) = size;
    M32(out + 4) = 10, M32(out + 8) = 0, M32(out + 12) = 19045, M32(out + 16) = 2; // Windows 10
    finish(c, 1, 1);
}
static void bridge_IsProcessorFeaturePresent(Cpu *c)
{
    uint32_t feature = argument(c, 0);
    finish(c, feature == 6 || feature == 10 || feature == 23, 1); // SSE, SSE2, and the instruction that ends a program at once
}
static void bridge_ExitProcess(Cpu *c)
{
    int code = static_cast<int>(argument(c, 0));
    std::fflush(nullptr);
    std::exit(code);
}
static void bridge_TerminateProcess(Cpu *c)
{
    if (argument(c, 0) != 0xffffffffu) {
        SetLastError(ERROR_ACCESS_DENIED);
        return finish(c, 0, 2);
    }
    c->esp += 4;
    bridge_ExitProcess(c);
}

// Threads and locks are in threads.cpp, exceptions in exceptions.cpp.
template <int Arguments, uint32_t Result = 1> static void nothing(Cpu *c) { finish(c, Result, Arguments); }
static void bridge_InterlockedExchange(Cpu *c) // the program's threads take turns, so nobody comes between
{
    uint32_t at = argument(c, 0), before = M32(at);
    M32(at) = argument(c, 1);
    finish(c, before, 2);
}
static void bridge_InitializeSListHead(Cpu *c) { M64(argument(c, 0)) = 0; finish(c, 0, 1); }
static void bridge_InterlockedPushEntrySList(Cpu *c)
{
    uint32_t head = argument(c, 0), entry = argument(c, 1), first = M32(head);
    M32(entry) = first, M32(head) = entry;
    finish(c, first, 2);
}
static void bridge_InterlockedFlushSList(Cpu *c)
{
    uint32_t first = M32(argument(c, 0));
    M32(argument(c, 0)) = 0;
    finish(c, first, 1);
}
static void same_pointer(Cpu *c) { finish(c, argument(c, 0), 1); } // EncodePointer, DecodePointer

// Text and languages: code page 1252 and US English.
static void bridge_IsValidCodePage(Cpu *c)
{
    uint32_t page = argument(c, 0);
    finish(c, page == 1252 || page == 437 || page == 65001, 1);
}
static void bridge_CompareStringW(Cpu *c)
{
    auto text = [&](size_t i) { return reinterpret_cast<const WCHAR *>(pointer<uint16_t>(argument(c, i))); };
    auto fold = [&](WCHAR x) { return argument(c, 1) & 1 && x >= 'A' && x <= 'Z' ? x + 32 : static_cast<int>(x); }; // NORM_IGNORECASE
    const WCHAR *a = text(2), *b = text(4);
    int na = static_cast<int>(argument(c, 3)), nb = static_cast<int>(argument(c, 5)), order = 0;
    for (int i = 0; !order; ++i) {
        int x = na < 0 ? fold(a[i]) : i < na ? fold(a[i]) : 0, y = nb < 0 ? fold(b[i]) : i < nb ? fold(b[i]) : 0;
        order = x - y;
        if (!x || !y) break;
    }
    finish(c, order < 0 ? 1 : order > 0 ? 3 : 2, 6);
}
/* Version checks: condition bits for the eight version fields sit in the low three bits of each
 * field's group in the 64-bit mask, as Windows' VER_SET_CONDITION macro builds them. */
enum { VER_EQUAL = 1, VER_GREATER, VER_GREATER_EQUAL, VER_LESS, VER_LESS_EQUAL, VER_AND, VER_OR };
static const DWORD VERSION_FIELDS[8] = {0x0001, 0x0002, 0x0004, 0x0008, 0x0010, 0x0020, 0x0040, 0x0080};
static void bridge_VerSetConditionMask(Cpu *c)
{
    uint64_t mask = M64(c->esp + 4);
    DWORD types = argument(c, 2), condition = argument(c, 3) & 7;
    for (unsigned i = 0; i < 8; ++i) {
        if (!(types & (1u << i))) continue;
        mask &= ~((uint64_t)7 << (3 * i));
        mask |= static_cast<uint64_t>(condition) << (3 * i);
    }
    finish(c, mask, 4);
}
static bool version_condition(DWORD have, DWORD want, DWORD condition)
{
    switch (condition) {
    case VER_EQUAL: return have == want;
    case VER_GREATER: return have > want;
    case VER_GREATER_EQUAL: return have >= want;
    case VER_LESS: return have < want;
    case VER_LESS_EQUAL: return have <= want;
    default: return have == want;
    }
}
static void bridge_VerifyVersionInfoA(Cpu *c)
{
    uint32_t info = argument(c, 0), types = argument(c, 1);
    uint64_t mask = M64(c->esp + 12);
    if (!info) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return finish(c, 0, 4);
    }
    /* The kit reports Windows 10 22H2 (19045) on NT (see GetVersionExA); service packs and suites are empty. */
    const DWORD current[8] = {0, 10, 19045, 2, 0, 0, 0, 1 /* VER_NT_WORKSTATION */};
    const DWORD wanted[8] = {M32(info + 8), M32(info + 4), M32(info + 12), M32(info + 16), 0, 0, 0, 1};
    bool matches = true;
    for (unsigned i = 0; i < 8 && matches; ++i) {
        if (!(types & (1u << i))) continue;
        DWORD condition = static_cast<DWORD>((mask >> (3 * i)) & 7);
        matches = version_condition(current[i], wanted[i], condition);
    }
    if (!matches) SetLastError(ERROR_OLD_WIN_VERSION);
    finish(c, matches ? 1 : 0, 4);
}
static void bridge_GetSystemInfo(Cpu *c)
{
    uint32_t out = cleared(argument(c, 0), 36);
    long count = sysconf(_SC_NPROCESSORS_ONLN);
    if (count < 1) count = 1;
    if (count > 32) count = 32;
    uint32_t mask = count == 32 ? 0xffffffffu : (1u << count) - 1;
    M32(out + 4) = 4096, M32(out + 8) = 0x10000, M32(out + 12) = 0x7ffeffff, M32(out + 16) = mask,
        M32(out + 20) = static_cast<uint32_t>(count), M32(out + 24) = 586, M32(out + 28) = 0x10000;
    finish(c, 0, 1);
}

static void bridge_GetProfileIntA(Cpu *c) { finish(c, argument(c, 2), 3); } // no WIN.INI
static void bridge_GetPrivateProfileIntA(Cpu *c)
{
    char text[32];
    GetPrivateProfileStringA(pointer<char>(argument(c, 0)), pointer<char>(argument(c, 1)), "", text, sizeof text, pointer<char>(argument(c, 3)));
    finish(c, *text ? static_cast<uint32_t>(std::strtol(text, nullptr, 10)) : argument(c, 2), 4);
}

// Paths. The answer is a place inside the text it was given.
static void bridge_PathFindFileNameA(Cpu *c)
{
    const char *path = pointer<char>(argument(c, 0)), *name = path;
    for (const char *p = path; *p; ++p) {
        if (std::strchr("\\/:", *p) && p[1] && p[1] != '\\' && p[1] != '/') name = p + 1;
    }
    finish(c, guest_address(name), 1);
}
static void bridge_PathFindExtensionA(Cpu *c)
{
    const char *path = pointer<char>(argument(c, 0)), *dot = nullptr, *p = path;
    for (; *p; ++p) {
        if (*p == '.') dot = p;
        else if (*p == '\\' || *p == ' ') dot = nullptr;
    }
    finish(c, guest_address(dot ? dot : p), 1);
}
static void bridge_PathRemoveFileSpecA(Cpu *c)
{
    char *path = pointer<char>(argument(c, 0)), *cut = path;
    for (char *p = path; *p; ++p) {
        if (*p == '\\') cut = p == path || p[-1] == ':' ? p + 1 : p; // a root keeps its slash
        else if (*p == ':') cut = p + 1;
    }
    bool changed = *cut;
    *cut = 0;
    finish(c, changed, 1);
}
static void bridge_PathIsUNCA(Cpu *c) { finish(c, !std::strncmp(pointer<char>(argument(c, 0)), "\\\\", 2), 1); }
static void bridge_PathStripToRootA(Cpu *c)
{
    char *path = pointer<char>(argument(c, 0));
    bool drive = path[0] && path[1] == ':';
    if (drive) path[2] = '\\', path[3] = 0;
    else *path = 0;
    finish(c, drive, 1);
}


// More interlocked operations on the program's own memory.
static void bridge_InterlockedIncrement(Cpu *c)
{
    uint32_t at = argument(c, 0), value = M32(at) + 1;
    M32(at) = value;
    finish(c, value, 1);
}
static void bridge_InterlockedDecrement(Cpu *c)
{
    uint32_t at = argument(c, 0), value = M32(at) - 1;
    M32(at) = value;
    finish(c, value, 1);
}
static void bridge_InterlockedExchangeAdd(Cpu *c)
{
    uint32_t at = argument(c, 0), before = M32(at);
    M32(at) = before + argument(c, 1);
    finish(c, before, 2);
}
static void bridge_InterlockedCompareExchange(Cpu *c)
{
    uint32_t at = argument(c, 0), before = M32(at);
    if (before == argument(c, 2)) M32(at) = argument(c, 1);
    finish(c, before, 3);
}

// File mapping views live in the kit's address space; the program gets a copy in its own memory.
struct GuestView { void *host; size_t size; bool writable; };
static std::map<uint32_t, GuestView> guest_views;
static void bridge_MapViewOfFile(Cpu *c)
{
    HANDLE handle = object_of(argument(c, 0));
    DWORD access = argument(c, 1), offset_high = argument(c, 2), offset_low = argument(c, 3);
    SIZE_T bytes = argument(c, 4);
    void *host = MapViewOfFile(handle, access, offset_high, offset_low, bytes);
    if (!host) return finish(c, 0, 5);
    size_t size = bytes;
    if (!size) {
        uint64_t total = rr95_mapping_size(handle), offset = ((uint64_t)offset_high << 32) | offset_low;
        if (total <= offset || total - offset > 0xffffffffu) {
            UnmapViewOfFile(host);
            SetLastError(ERROR_INVALID_PARAMETER);
            return finish(c, 0, 5);
        }
        size = static_cast<size_t>(total - offset);
    }
    if (!size || size > 0xffffffffu) {
        UnmapViewOfFile(host);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return finish(c, 0, 5);
    }
    uint32_t guest = guest_alloc(static_cast<uint32_t>(size));
    if (!guest) {
        UnmapViewOfFile(host);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return finish(c, 0, 5);
    }
    std::memcpy(&M8(guest), host, size);
    guest_views[guest] = {host, size, (access & FILE_MAP_WRITE) && rr95_mapping_writable(handle)};
    finish(c, guest, 5);
}
static void bridge_UnmapViewOfFile(Cpu *c)
{
    uint32_t address = argument(c, 0);
    auto found = guest_views.find(address);
    if (found == guest_views.end()) {
        SetLastError(ERROR_INVALID_ADDRESS);
        return finish(c, 0, 1);
    }
    GuestView view = found->second;
    guest_views.erase(found);
    if (view.writable) std::memcpy(view.host, &M8(address), view.size);
    BOOL result = UnmapViewOfFile(view.host);
    guest_free(address);
    finish(c, static_cast<uint32_t>(result), 1);
}

// Time zone, locale and process queries.
static void bridge_GetTimeZoneInformation(Cpu *c)
{
    TIME_ZONE_INFORMATION zone = {};
    DWORD result = GetTimeZoneInformation(&zone);
    if (argument(c, 0)) std::memcpy(&M8(argument(c, 0)), &zone, sizeof zone);
    finish(c, result, 1);
}
static void bridge_IsValidLocale(Cpu *c) { finish(c, IsValidLocale(argument(c, 0), argument(c, 1)), 2); }
static void bridge_HeapSetInformation(Cpu *c) { finish(c, 1, 4); } /* heap settings do not change the guest heap */
static void bridge_GetConsoleCP(Cpu *c) { finish(c, 437, 0); } /* OEM code page of the kit's text */
static void bridge_GetConsoleMode(Cpu *c)
{
    log_unimplemented("GetConsoleMode", "a windowed program has no console handle");
    SetLastError(ERROR_INVALID_HANDLE);
    finish(c, 0, 2);
}
static void bridge_SetErrorMode(Cpu *c) { finish(c, SetErrorMode(argument(c, 0)), 1); }
static void bridge_HeapQueryInformation(Cpu *c)
{
    uint32_t info_class = argument(c, 1), out = argument(c, 2), length = argument(c, 3), returned = argument(c, 4);
    if (info_class != 0 /* HeapCompatibilityInformation */ || !out || length < sizeof(DWORD) || !returned) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return finish(c, 0, 5);
    }
    M32(out) = 0; /* the guest heap does not use the low-fragmentation heap */
    M32(returned) = sizeof(DWORD);
    finish(c, 1, 5);
}

/* Starting another program is not supported: the kit runs one converted program as the process. The
 * wide form does not narrow its strings at all; both report the documented failure error. */
static void bridge_CreateProcessA(Cpu *c)
{
    if (!argument(c, 0) && !argument(c, 1)) {
        SetLastError(ERROR_INVALID_PARAMETER);
    } else {
        log_unimplemented("CreateProcessA", "the kit cannot start another program");
        SetLastError(ERROR_NOT_SUPPORTED);
    }
    if (argument(c, 9)) std::memset(&M8(argument(c, 9)), 0, 16);
    finish(c, 0, 10);
}
static void bridge_CreateProcessW(Cpu *c)
{
    if (!argument(c, 0) && !argument(c, 1)) {
        SetLastError(ERROR_INVALID_PARAMETER);
    } else {
        log_unimplemented("CreateProcessW", "the kit cannot start another program");
        SetLastError(ERROR_NOT_SUPPORTED);
    }
    if (argument(c, 9)) std::memset(&M8(argument(c, 9)), 0, 16);
    finish(c, 0, 10);
}

// Console, thread and process helpers.
static void bridge_WriteConsoleW(Cpu *c)
{
    log_unimplemented("WriteConsoleW", "a windowed program has no console handle");
    SetLastError(ERROR_INVALID_HANDLE);
    finish(c, 0, 5);
}
static void bridge_SetThreadExecutionState(Cpu *c)
{
    static DWORD state = 0x80000000u; /* ES_CONTINUOUS */
    DWORD previous = state;
    state = argument(c, 0);
    finish(c, previous, 1);
}
static void bridge_SetThreadIdealProcessor(Cpu *c) { finish(c, 0, 2); } /* 0 means no preferred processor was recorded */
static void bridge_OpenProcess(Cpu *c)
{
    if (argument(c, 2) == GetCurrentProcessId()) return finish(c, number_of(GetCurrentProcess()), 3);
    SetLastError(ERROR_ACCESS_DENIED);
    finish(c, 0, 3);
}
static void bridge_CreatePipe(Cpu *c)
{
    if (argument(c, 0)) M32(argument(c, 0)) = 0;
    if (argument(c, 1)) M32(argument(c, 1)) = 0;
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    finish(c, 0, 4);
}
static void bridge_FatalAppExitA(Cpu *c)
{
    const char *message = pointer<char>(argument(c, 1));
    if (message) std::fprintf(stderr, "%s\n", message);
    std::fflush(nullptr);
    std::exit(255);
}
static void bridge_EnumSystemLocalesA(Cpu *c)
{
    static const char *const locales[] = {
        "0409", "0407", "040c", "0410", "0c0a", "0413", "0416", "0411", "0804", "0404", "0809", "0c09",
        "1009", "0816", "040b", "041d", "0406", "0414", "0415", "0419", "0405", "040e", "0408", "041f",
        "0412", "041e", "0421", "0422", "0423", "0424", "0425", "0426", "0427", "0429", "042a", "042b",
        "042c", "042d", "043e", "043f", "0440", "0441", "0443", "0444", "0445", "0446", "0447", "0449",
        "044a", "044b", "044c", "044d", "044e", "044f", "0450", "0451", "0452", "0453", "0454", "0456",
    };
    uint32_t procedure = argument(c, 0);
    if (!procedure) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return finish(c, 0, 2);
    }
    for (const char *locale : locales) {
        uint32_t text = guest_copy(locale, std::strlen(locale) + 1);
        const uint32_t arguments[] = {text};
        uint32_t result = guest_callback(procedure, arguments, 1);
        guest_free(text);
        if (!result) break;
    }
    finish(c, 1, 2);
}
static void bridge_GetGeoInfoA(Cpu *c)
{
    const char *value = nullptr;
    switch (argument(c, 1)) {
    case 0x0001: value = "United States"; break;
    case 0x0002: value = "37.09024"; break;
    case 0x0003: value = "-95.712891"; break;
    case 0x0004: value = "US"; break;
    case 0x0005: value = "USA"; break;
    case 0x0006: value = "en-US"; break;
    case 0x0007: value = "1033"; break;
    case 0x0008: value = "United States"; break;
    case 0x0009: value = "United States of America"; break;
    case 0x000a: value = "1"; break;
    case 0x000b: value = "USD"; break;
    case 0x000c: value = "US Dollar"; break;
    case 0x000d: value = "$"; break;
    default: break;
    }
    uint32_t data = argument(c, 2);
    int room = static_cast<int>(argument(c, 3));
    if (!value) {
        if (data && room > 0) pointer<char>(data)[0] = 0;
        SetLastError(ERROR_INVALID_PARAMETER);
        return finish(c, 0, 5);
    }
    int length = static_cast<int>(std::strlen(value)) + 1;
    if (!room && !data) return finish(c, length, 5);
    if (!data || room < length) {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return finish(c, 0, 5);
    }
    std::memcpy(pointer<char>(data), value, length);
    finish(c, length, 5);
}
static void bridge_GetUserGeoID(Cpu *c) { finish(c, 244, 1); }

// psapi.
static void bridge_EnumProcesses(Cpu *c)
{
    uint32_t list = argument(c, 0), bytes = argument(c, 1), needed = argument(c, 2);
    if (needed) M32(needed) = sizeof(DWORD);
    if (list && bytes >= sizeof(DWORD)) {
        M32(list) = GetCurrentProcessId();
        return finish(c, 1, 3);
    }
    SetLastError(ERROR_INSUFFICIENT_BUFFER);
    finish(c, 0, 3);
}
static void bridge_GetModuleBaseNameW(Cpu *c)
{
    char path[MAX_PATH];
    DWORD count = GetModuleFileNameA(nullptr, path, sizeof path), start = 0;
    for (DWORD i = 0; i < count; ++i) {
        if (path[i] == '\\' || path[i] == '/') start = i + 1;
    }
    uint32_t out = argument(c, 2), size = argument(c, 3);
    if (!out || !size) return finish(c, 0, 4);
    DWORD made = 0;
    for (DWORD i = start; i < count && made + 1 < size; ++i) M16(out + made++ * 2) = static_cast<uint8_t>(path[i]);
    M16(out + made * 2) = 0;
    finish(c, made, 4);
}

// dbghelp takes 64-bit structures and addresses; these calls fail instead of reading the program's 32-bit ones.
static void bridge_SymInitialize(Cpu *c)
{
    log_unimplemented("SymInitialize", "debug symbols are not available");
    SetLastError(ERROR_NOT_SUPPORTED);
    finish(c, 0, 3);
}
static void bridge_SymCleanup(Cpu *c)
{
    log_unimplemented("SymCleanup", "debug symbols are not available");
    SetLastError(ERROR_NOT_SUPPORTED);
    finish(c, 0, 1);
}
static void bridge_StackWalk64(Cpu *c)
{
    log_unimplemented("StackWalk64", "debug symbols are not available");
    SetLastError(ERROR_NOT_SUPPORTED);
    finish(c, 0, 9);
}
static void bridge_SymFunctionTableAccess64(Cpu *c) { finish(c, 0, 2); } /* NULL: no table to report */
static void bridge_SymGetModuleBase64(Cpu *c) { finish(c, 0, 2); } /* 0: module base not known */

BRIDGE_TABLE(guest_bridge_kernel) {
    OWN(PathFindFileNameA), OWN(PathFindExtensionA), OWN(PathRemoveFileSpecA), OWN(PathIsUNCA), OWN(PathStripToRootA), CALL(FindFirstFileA),
    CALL(RegCreateKeyExA), OWN(GetProfileIntA), OWN(GetPrivateProfileIntA),
    OWN(IsValidCodePage), OWN(CompareStringW), OWN(VerSetConditionMask), OWN(VerifyVersionInfoA), OWN(GetSystemInfo),
    OWN(GetProcessHeap), OWN(HeapCreate), OWN(HeapDestroy), OWN(HeapAlloc), OWN(HeapFree), OWN(HeapSize), OWN(HeapReAlloc), OWN(GlobalAlloc),
    OWN(GlobalReAlloc), OWN(GlobalFree), OWN(GlobalLock), OWN(GlobalUnlock), OWN(GlobalSize), {"GlobalHandle", bridge_GlobalLock},
    {"LocalAlloc", bridge_GlobalAlloc}, {"LocalReAlloc", bridge_GlobalReAlloc}, {"LocalFree", bridge_GlobalFree}, {"LocalLock", bridge_GlobalLock},
    {"LocalUnlock", bridge_GlobalUnlock}, OWN(VirtualAlloc), OWN(VirtualFree), OWN(VirtualProtect), OWN(VirtualQuery), OWN(LockResource),
    OWN(FreeResource), OWN(CreateFileA), OWN(CreateFileW), {"ReadFile", read_or_write<LPVOID, ReadFile>}, {"WriteFile", read_or_write<LPCVOID, WriteFile>},
    OWN(GetOverlappedResult),
    OWN(SetFilePointerEx), OWN(GetFileType), OWN(GetStdHandle), OWN(SetStdHandle), OWN(GetModuleFileNameA), OWN(GetModuleFileNameW), {"GetStartupInfoA", bridge_GetStartupInfo},
    {"GetStartupInfoW", bridge_GetStartupInfo}, OWN(GetCommandLineA), OWN(GetCommandLineW), {"GetEnvironmentStrings", bridge_GetEnvironmentStringsA}, {"GetEnvironmentStringsA", bridge_GetEnvironmentStringsA},
    {"GetEnvironmentStringsW", bridge_GetEnvironmentStringsW}, {"FreeEnvironmentStringsA", bridge_FreeEnvironmentStrings},
    {"FreeEnvironmentStringsW", bridge_FreeEnvironmentStrings}, OWN(GetVersion), OWN(GetVersionExA), OWN(IsProcessorFeaturePresent),
    OWN(ExitProcess), OWN(TerminateProcess), OWN(InitializeSListHead), OWN(InterlockedExchange), OWN(InterlockedPushEntrySList), OWN(InterlockedFlushSList), {"EncodePointer", same_pointer},
    {"DecodePointer", same_pointer}, {"SetHandleCount", same_pointer} /* no handle limit to change */, {"IsDebuggerPresent", nothing<0, 0>} /* no debugger can attach */,
    {"IsThreadAFiber", nothing<0, 0>} /* fibers are not implemented, so threads are not fibers */,
    OWN(SetErrorMode), OWN(GetConsoleMode), OWN(HeapQueryInformation),
    {"SetConsoleCtrlHandler", nothing<2>} /* registration succeeds; no console events can arrive */,
    OWN(InterlockedIncrement), OWN(InterlockedDecrement), OWN(InterlockedExchangeAdd), OWN(InterlockedCompareExchange),
    OWN(MapViewOfFile), OWN(UnmapViewOfFile), OWN(GetTimeZoneInformation), OWN(IsValidLocale), OWN(HeapSetInformation),
    OWN(GetConsoleCP), OWN(CreateProcessA), OWN(CreateProcessW), OWN(WriteConsoleW), OWN(SetThreadExecutionState),
    OWN(SetThreadIdealProcessor), OWN(OpenProcess), OWN(CreatePipe), OWN(FatalAppExitA),
    OWN(EnumSystemLocalesA), OWN(GetGeoInfoA), OWN(GetUserGeoID), OWN(EnumProcesses), OWN(GetModuleBaseNameW),
    OWN(SymInitialize), OWN(SymCleanup), OWN(StackWalk64), OWN(SymFunctionTableAccess64), OWN(SymGetModuleBase64),
    {nullptr, nullptr},
};
