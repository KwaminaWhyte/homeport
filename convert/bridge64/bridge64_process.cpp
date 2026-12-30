// What a 64-bit program does with itself and beside others: its own memory, where its modules lie, locks on files that other
// programs may have open, one value of the registry, an address of the web in order, and Windows' way to secure connections.
#include "bridge64.h"
#include "format64.h"
#include "threads64.h"

#include <mach/mach.h>
#include <unistd.h>

#include <cstring>

static BOOL fails(DWORD error) { return SetLastError(error), FALSE; }
template <class F> static F *other(const char *name) { return reinterpret_cast<F *>(bridge_address64(name)); } // of the bridge

// -- The program's own memory. The Mac says whether it can be read ---------------------------------------------------------

template <bool Write> static BOOL move_memory(HANDLE process, uint64_t address, uint64_t block, size_t size, size_t *moved)
{
    if (moved) *moved = 0;
    if (process != GetCurrentProcess()) return fails(ERROR_INVALID_HANDLE);
    vm_size_t done = 0;
    if (vm_read_overwrite(mach_task_self(), Write ? block : address, size, Write ? address : block, &done) != KERN_SUCCESS) return fails(299 /* ERROR_PARTIAL_COPY */);
    if (moved) *moved = done;
    return TRUE;
}

// -- Its modules and the machine it runs on --------------------------------------------------------------------------------

static BOOL own_K32EnumProcessModulesEx(HANDLE process, uint64_t *out, DWORD size, DWORD *needs, DWORD) // all of them have 64 bits
    { return other<BOOL(HANDLE, uint64_t *, DWORD, DWORD *)>("K32EnumProcessModules")(process, out, size, needs); }
static DWORD own_K32GetModuleFileNameExA(HANDLE, uint64_t module, char *out, DWORD size) { return other<DWORD(uint64_t, char *, DWORD)>("GetModuleFileNameA")(module, out, size); }
static DWORD own_K32GetModuleFileNameExW(HANDLE, uint64_t module, WCHAR *out, DWORD size) { return other<DWORD(uint64_t, WCHAR *, DWORD)>("GetModuleFileNameW")(module, out, size); }

struct Performance { DWORD size; uint64_t promised, limit, most_promised, memory, free, cache, kernel, kernel_paged, kernel_fixed, page; DWORD handles, processes, threads; }; // in pages
static BOOL own_K32GetPerformanceInfo(Performance *out, DWORD size)
{
    if (!out || size < sizeof *out) return fails(24 /* ERROR_BAD_LENGTH */);
    MEMORYSTATUSEX status = {};
    status.dwLength = sizeof status;
    GlobalMemoryStatusEx(&status);
    DWORD handles = 0;
    GetProcessHandleCount(GetCurrentProcess(), &handles);
    const auto page = static_cast<uint64_t>(getpagesize());
    const uint64_t used = (status.ullTotalPageFile - status.ullAvailPageFile) / page; // of other programs the Mac tells nothing
    *out = {sizeof *out, used, status.ullTotalPageFile / page, used, status.ullTotalPhys / page, status.ullAvailPhys / page, 0, 0, 0, 0, page, handles, 1, 1};
    return TRUE;
}

// -- Locks. Who waits for one lets the program's other threads run ---------------------------------------------------------

static BOOL own_LockFileEx(HANDLE file, DWORD flags, DWORD reserved, DWORD low, DWORD high, OVERLAPPED *at)
{
    BOOL locked = FALSE;
    DWORD error = 0;
    auto done = [&] {
        locked = LockFileEx(file, flags | LOCKFILE_FAIL_IMMEDIATELY, reserved, low, high, at);
        error = locked ? 0 : GetLastError();
        return locked || flags & LOCKFILE_FAIL_IMMEDIATELY || error != ERROR_LOCK_VIOLATION;
    };
    if (!done()) {
        guest_waits_outside(true); // another program may hold it
        guest_wait(done, INFINITE, {"a part of a file that is locked"});
        guest_waits_outside(false);
    }
    return locked ? TRUE : fails(error);
}

// -- One value of the registry, in a key that need not be there ------------------------------------------------------------

template <class T, LONG(WINAPI *Create)(HKEY, const T *, HKEY *), LONG(WINAPI *Set)(HKEY, const T *, DWORD, DWORD, const BYTE *, DWORD)>
static LONG set_key_value(HKEY key, const T *path, const T *name, DWORD type, const BYTE *data, DWORD size)
{
    HKEY inner = key;
    if (path && *path) if (const LONG error = Create(key, path, &inner)) return error;
    const LONG error = Set(inner, name, 0, type, data, size);
    if (inner != key) RegCloseKey(inner);
    return error;
}

// -- An address of the web --------------------------------------------------------------------------------------------------

enum : DWORD { ESCAPE_PERCENT = 0x1000, AS_UTF8 = 0x40000, KEEP_EXTRA = 0x2000000, ONLY_SPACES = 0x4000000, KEEP_DOTS = 0x8000000, UNESCAPE = 0x10000000, ESCAPE_UNSAFE = 0x20000000 };
// Not std::u16string::find: with the kit's 16-bit wchar_t it calls the Mac's wmemchr, which looks at 32-bit letters.
static size_t place_of(const char *letters, const std::u16string &text, size_t from)
{
    while (from < text.size() && !(text[from] < 0x80 && text[from] && std::strchr(letters, text[from]))) ++from;
    return std::min(from, text.size());
}
static std::u16string without_dots(const std::u16string &path) // "/a/b/../c" is "/a/c"
{
    if (!path.compare(0, 3, u"/./") || !path.compare(0, 4, u"/../")) return path; // as Windows has it
    std::u16string out;
    for (size_t at = 0; at < path.size();) {
        const size_t next = place_of("/", path, at + 1);
        const std::u16string part = path.substr(at, next - at);
        const bool last = next == path.size();
        if (part == u"/..") out.resize(out.empty() ? 0 : out.rfind(u'/'));
        else if (part != u"/.") out += part;
        if (last && (part == u"/.." || part == u"/.")) out += u'/';
        at = next;
    }
    return out;
}
static int digit(WCHAR c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }
static std::u16string url_in_order(std::u16string url, DWORD flags)
{
    const size_t scheme = place_of(":", url, 0), host = url.compare(scheme, 3, u"://") ? 0 : scheme + 3;
    const size_t extra = place_of("?#", url, host), path = std::min(place_of("/", url, host), extra);
    if (!(flags & KEEP_DOTS)) url = url.substr(0, path) + without_dots(url.substr(path, extra - path)) + url.substr(extra);
    std::u16string out;
    bool in_extra = false, in_fragment = false;
    for (size_t i = 0; i < url.size(); ++i) {
        WCHAR c = static_cast<WCHAR>(url[i]);
        bool was_escaped = false;
        if (flags & UNESCAPE && c == '%' && i + 2 < url.size() && digit(url[i + 1]) >= 0 && digit(url[i + 2]) >= 0) {
            const auto code = static_cast<WCHAR>(digit(url[i + 1]) * 16 + digit(url[i + 2]));
            if (code != '?' && code != '#') c = code, i += 2, was_escaped = true;
        }
        const bool begins_fragment = c == '#' && !was_escaped && !in_fragment;
        in_extra |= !was_escaped && (c == '?' || c == '#'), in_fragment |= begins_fragment;
        bool escape = c == '%' && flags & ESCAPE_PERCENT;
        if (flags & ONLY_SPACES) escape |= c == ' ';
        else if (flags & ESCAPE_UNSAFE) escape |= !begins_fragment && (c <= ' ' || c == 0x7f || (c < 0x80 && std::strchr("<>\"#{}|\\^[]'`", c)));
        escape |= c >= 0x80 && flags & (AS_UTF8 | ESCAPE_UNSAFE);
        if (!escape || (in_extra && flags & KEEP_EXTRA)) {
            out += static_cast<char16_t>(c);
            continue;
        }
        char bytes[8];
        const WCHAR letters[2] = {c, i + 1 < url.size() ? static_cast<WCHAR>(url[i + 1]) : WCHAR(0)};
        const int pair = (c & 0xfc00) == 0xd800 && (letters[1] & 0xfc00) == 0xdc00 ? 2 : 1;
        const int count = WideCharToMultiByte(flags & AS_UTF8 ? CP_UTF8 : CP_ACP, 0, letters, pair, bytes, sizeof bytes, nullptr, nullptr);
        i += static_cast<size_t>(pair - 1);
        for (int b = 0; b < count; ++b) out += u'%', out += u"0123456789ABCDEF"[static_cast<uint8_t>(bytes[b]) >> 4], out += u"0123456789ABCDEF"[bytes[b] & 15];
    }
    return out;
}
static HRESULT own_UrlCanonicalizeW(const WCHAR *url, WCHAR *out, DWORD *size, DWORD flags)
{
    if (!url || !out || !size || !*size) return E_INVALIDARG;
    const std::u16string text = url_in_order(reinterpret_cast<const char16_t *>(url), flags);
    const bool fits = text.size() < *size;
    *size = static_cast<DWORD>(text.size() + !fits); // with the zero at its end when there was no room for it
    if (fits) std::memcpy(out, text.c_str(), text.size() * 2 + 2);
    return fits ? S_OK : E_POINTER;
}

// -- Secure connections: the interface is there and has no package, so that a program which only may want one goes on ------

using U = uint64_t;
enum : uint32_t { NO_PACKAGE = 0x80090305, NO_SUCH_HANDLE = 0x80090301 }; // SEC_E_SECPKG_NOT_FOUND, SEC_E_INVALID_HANDLE
static uint32_t own_EnumerateSecurityPackagesW(uint32_t *count, void **packages) { return *count = 0, *packages = nullptr, 0; }
static uint32_t own_QuerySecurityPackageInfoW(const WCHAR *, void **package) { return *package = nullptr, NO_PACKAGE; }
static uint32_t own_AcquireCredentialsHandleW(U, U, U, U, U, U, U, U, U) { return NO_PACKAGE; }
static uint32_t own_InitializeSecurityContextW(U, U, U, U, U, U, U, U, U, U, U, U) { return NO_SUCH_HANDLE; }
static uint32_t own_AcceptSecurityContext(U, U, U, U, U, U, U, U, U) { return NO_SUCH_HANDLE; }
static uint32_t own_FreeContextBuffer(void *) { return 0; }
static uint32_t no_context(U, U, U, U) { return NO_SUCH_HANDLE; }
static const void *own_InitSecurityInterfaceW()
{
    static const char *const names[] = {"EnumerateSecurityPackagesW", "QueryCredentialsAttributesW", "AcquireCredentialsHandleW", "FreeCredentialsHandle", nullptr, "InitializeSecurityContextW",
        "AcceptSecurityContext", "CompleteAuthToken", "DeleteSecurityContext", "ApplyControlToken", "QueryContextAttributesW", "ImpersonateSecurityContext", "RevertSecurityContext", "MakeSignature",
        "VerifySignature", "FreeContextBuffer", "QuerySecurityPackageInfoW", nullptr, nullptr, "ExportSecurityContext", "ImportSecurityContextW", "AddCredentialsW", nullptr, "QuerySecurityContextToken",
        "EncryptMessage", "DecryptMessage"};
    static struct { DWORD version; uint64_t calls[32]; } table; // SecurityFunctionTableW. Version 1 ends with DecryptMessage
    table.version = 1;
    for (size_t i = 0; i < std::size(names); ++i) table.calls[i] = names[i] ? bridge_address64(names[i]) : 0;
    return &table;
}

#define FORM64(name, ...) {name, automatic64<&__VA_ARGS__>, reinterpret_cast<const void *>(&__VA_ARGS__)}
BRIDGE_TABLE64(guest_process64) {
    FORM64("ReadProcessMemory", move_memory<false>), FORM64("WriteProcessMemory", move_memory<true>), OWN64(LockFileEx), CALL64(UnlockFileEx),
    OWN64(K32EnumProcessModulesEx), FORM64("EnumProcessModulesEx", own_K32EnumProcessModulesEx), OWN64(K32GetModuleFileNameExA), FORM64("GetModuleFileNameExA", own_K32GetModuleFileNameExA),
    OWN64(K32GetModuleFileNameExW), FORM64("GetModuleFileNameExW", own_K32GetModuleFileNameExW), OWN64(K32GetPerformanceInfo), FORM64("GetPerformanceInfo", own_K32GetPerformanceInfo),
    FORM64("RegSetKeyValueA", set_key_value<char, RegCreateKeyA, RegSetValueExA>), FORM64("RegSetKeyValueW", set_key_value<WCHAR, RegCreateKeyW, RegSetValueExW>), OWN64(UrlCanonicalizeW),

    OWN64(InitSecurityInterfaceW), OWN64(EnumerateSecurityPackagesW), OWN64(QuerySecurityPackageInfoW), OWN64(AcquireCredentialsHandleW), OWN64(InitializeSecurityContextW),
    OWN64(AcceptSecurityContext), OWN64(FreeContextBuffer), FORM64("QueryCredentialsAttributesW", no_context), FORM64("FreeCredentialsHandle", no_context), FORM64("CompleteAuthToken", no_context),
    FORM64("DeleteSecurityContext", no_context), FORM64("ApplyControlToken", no_context), FORM64("QueryContextAttributesW", no_context), FORM64("ImpersonateSecurityContext", no_context),
    FORM64("RevertSecurityContext", no_context), FORM64("MakeSignature", no_context), FORM64("VerifySignature", no_context), FORM64("ExportSecurityContext", no_context),
    FORM64("ImportSecurityContextW", no_context), FORM64("AddCredentialsW", no_context), FORM64("QuerySecurityContextToken", no_context), FORM64("EncryptMessage", no_context), FORM64("DecryptMessage", no_context),
    {nullptr, nullptr, nullptr},
};
