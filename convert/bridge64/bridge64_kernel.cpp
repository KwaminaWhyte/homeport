// What the C library linked into a 64-bit program asks for when it starts and ends, and the calls of kernel32 that the kit does not have.
#include "bridge64.h"
#include "threads64.h"
#include "pipe_waits.h"
#include "../../kit/src/platform/posix/console.h"
#include "../../kit/src/platform/posix/processes.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <map>
#include <string_view>

extern "C" char **environ;

static BOOL fails(DWORD error) { return SetLastError(error), FALSE; }

// The standard handles. A program with a window starts without them. One made for the command line has the Mac's, and any has those that
// the program before gave it, by numbers that no handle of the kit has. They are files or pipes to it, not a console.
static HANDLE standard[3];
static int standard_number(HANDLE handle)
{
    const auto value = reinterpret_cast<uint64_t>(handle);
    if (value == 11 && kit_process_standard(2) >= 0) return kit_process_standard(2);
    return value == 3 || value == 7 || value == 11 ? static_cast<int>(value / 4) : -1;
}
static int pipe_number(HANDLE handle)
{
    const int number = standard_number(handle);
    return number < 0 ? rr95_pipe_descriptor(handle) : rr95_descriptor_is_pipe(number) ? number : -1;
}
// The low bit of an event is no part of it: it says that no completion port shall hear of the call.
struct PlainEvent {
    OVERLAPPED *o;
    HANDLE was;
    explicit PlainEvent(OVERLAPPED *o) : o(o), was(o ? o->hEvent : nullptr) { if (o) o->hEvent = reinterpret_cast<HANDLE>(reinterpret_cast<uint64_t>(was) & ~1ull); }
    ~PlainEvent() { if (o) o->hEvent = was; }
};
static BOOL pipe_moved(BOOL good, HANDLE file, DWORD done, DWORD *moved, OVERLAPPED *overlapped)
{
    if (moved) *moved = done;
    if (!overlapped) return good;
    overlapped->Internal = 0, overlapped->InternalHigh = done;
    if (const PlainEvent plain(overlapped); good && overlapped->hEvent) SetEvent(overlapped->hEvent);
    if (good) port_tell64(reinterpret_cast<uint64_t>(file), 0, done, overlapped);
    return good;
}
static void wait_typed(HANDLE console) { if (const int typed = kit_console_typed(console); typed >= 0) pipes::wait(typed, false); }
static BOOL own_ReadFile(HANDLE file, void *to, DWORD size, DWORD *moved, OVERLAPPED *overlapped)
{
    if (const int pipe = pipe_number(file); pipe >= 0) {
        DWORD done = 0;
        const bool good = pipes::read(pipe, to, size, &done);
        return pipe_moved(good, file, done, moved, overlapped);
    }
    if (const int number = standard_number(file); number >= 0) {
        const ssize_t done = read(number, to, size);
        if (moved) *moved = done > 0 ? static_cast<DWORD>(done) : 0;
        return done >= 0 ? TRUE : fails(ERROR_INVALID_HANDLE);
    }
    wait_typed(file);
    DWORD done = 0;
    const BOOL good = (PlainEvent(overlapped), ReadFile(file, to, size, &done, overlapped));
    if (moved) *moved = done;
    if (good && overlapped) port_tell64(reinterpret_cast<uint64_t>(file), 0, done, overlapped);
    return good;
}
static BOOL own_WriteFile(HANDLE file, const void *from, DWORD size, DWORD *moved, OVERLAPPED *overlapped)
{
    if (const int pipe = pipe_number(file); pipe >= 0) {
        DWORD done = 0;
        const bool good = pipes::write(pipe, from, size, &done);
        return pipe_moved(good, file, done, moved, overlapped);
    }
    if (const int number = standard_number(file); number >= 0) {
        const ssize_t done = write(number, from, size);
        if (moved) *moved = done > 0 ? static_cast<DWORD>(done) : 0;
        return done >= 0 ? TRUE : fails(ERROR_INVALID_HANDLE);
    }
    if (!file) last_words_lost(from, size); // it has no such output
    DWORD done = 0;
    const BOOL good = (PlainEvent(overlapped), WriteFile(file, from, size, &done, overlapped));
    if (moved) *moved = done;
    if (good && overlapped) port_tell64(reinterpret_cast<uint64_t>(file), 0, done, overlapped);
    return good;
}
static DWORD own_GetFileType(HANDLE file)
{
    const int number = standard_number(file);
    if (number < 0) return GetFileType(file);
    struct stat info = {};
    fstat(number, &info);
    return S_ISREG(info.st_mode) ? 1 : S_ISCHR(info.st_mode) ? 2 : 3; // FILE_TYPE_DISK, FILE_TYPE_CHAR, FILE_TYPE_PIPE
}

// What the libraries of Rust call for files. A place in the file is either given or the one where it stands.
struct IoStatus { uint64_t status, moved; };
template <bool Write> static int nt_move(HANDLE file, IoStatus *out, void *data, ULONG size, const uint64_t *place)
{
    OVERLAPPED at = {};
    if (place) at.Offset = static_cast<DWORD>(*place), at.OffsetHigh = static_cast<DWORD>(*place >> 32);
    const bool here = !place || static_cast<int64_t>(*place) < 0;
    DWORD moved = 0;
    const BOOL good = Write ? own_WriteFile(file, data, size, &moved, here ? nullptr : &at) : own_ReadFile(file, data, size, &moved, here ? nullptr : &at);
    const uint32_t status = !good && GetLastError() != ERROR_HANDLE_EOF ? 0xc0000008u : !Write && size && !moved ? 0xc0000011u : 0; // STATUS_INVALID_HANDLE, STATUS_END_OF_FILE
    *out = {status, moved};
    return static_cast<int>(status);
}
static int own_NtReadFile(HANDLE file, HANDLE, void *, void *, IoStatus *out, void *data, ULONG size, const uint64_t *place, ULONG *) { return nt_move<false>(file, out, data, size, place); }
static int own_NtWriteFile(HANDLE file, HANDLE, void *, void *, IoStatus *out, void *data, ULONG size, const uint64_t *place, ULONG *) { return nt_move<true>(file, out, data, size, place); }

// -- Start-up --------------------------------------------------------------------------

static std::vector<WCHAR> widened(const char *text)
{
    for (DWORD strict : {MB_ERR_INVALID_CHARS, 0}) {
        const UINT page = strict ? rr95_program_page() : CP_ACP;
        const int size = MultiByteToWideChar(page, strict, text, -1, nullptr, 0);
        if (size <= 0) continue;
        std::vector<WCHAR> out(static_cast<size_t>(size));
        MultiByteToWideChar(page, strict, text, -1, out.data(), size);
        return out;
    }
    return {0};
}
static const WCHAR *own_GetCommandLineW()
{
    static const std::vector<WCHAR> line = widened(GetCommandLineA());
    return line.data();
}
static void own_GetStartupInfoW(STARTUPINFOA *out)
{
    std::memset(out, 0, sizeof *out);
    out->cb = sizeof *out;
}
static char *own_GetEnvironmentStringsA() // NAME=VALUE, one after the other, and an empty one at the end
{
    std::string all;
    for (char **entry = environ; *entry; ++entry) all.append(*entry).push_back(0);
    auto out = static_cast<char *>(std::malloc(all.size() + 1));
    std::memcpy(out, all.c_str(), all.size() + 1);
    return out;
}
static WCHAR *own_GetEnvironmentStringsW()
{
    std::vector<WCHAR> all;
    for (char **entry = environ; *entry; ++entry) {
        const std::vector<WCHAR> one = widened(*entry);
        all.insert(all.end(), one.begin(), one.end());
    }
    all.push_back(0);
    auto out = static_cast<WCHAR *>(std::malloc(all.size() * sizeof(WCHAR)));
    std::memcpy(out, all.data(), all.size() * sizeof(WCHAR));
    return out;
}
static BOOL own_FreeEnvironmentStringsA(void *block) { return std::free(block), TRUE; }
static BOOL own_FreeEnvironmentStringsW(void *block) { return std::free(block), TRUE; }
void standard_start64()
{
    const uint64_t image = guest_base64(0);
    const bool console = M16(image + M32(image + 0x3c) + 0x5c) == 3; // IMAGE_SUBSYSTEM_WINDOWS_CUI
    for (uint64_t i = 0; i < 3; ++i) if (console || kit_process_standard(static_cast<int>(i)) >= 0) standard[i] = reinterpret_cast<HANDLE>(i * 4 + 3);
}
static BOOL own_SetStdHandle(DWORD which, HANDLE handle)
{
    const DWORD i = -10 - which;
    return i < 3 ? standard[i] = handle, TRUE : fails(ERROR_INVALID_PARAMETER);
}
static HANDLE own_GetStdHandle(DWORD which)
{
    const DWORD i = -10 - which;
    return i < 3 ? standard[i] : (fails(ERROR_INVALID_PARAMETER), INVALID_HANDLE_VALUE);
}
// What a console is told is kept for the report too: nobody may read it where it goes.
static BOOL own_WriteConsoleW(HANDLE console, const void *text, DWORD count, DWORD *done, void *none) { return last_words_lost_wide(text, count), WriteConsoleW(console, text, count, done, none); }
static BOOL own_WriteConsoleA(HANDLE console, const void *text, DWORD count, DWORD *done, void *none) { return last_words_lost(text, count), WriteConsoleA(console, text, count, done, none); }
static BOOL own_ReadConsoleW(HANDLE console, void *text, DWORD room, DWORD *got, void *control) { return wait_typed(console), ReadConsoleW(console, text, room, got, control); }
static BOOL own_ReadConsoleA(HANDLE console, void *text, DWORD room, DWORD *got, void *control) { return wait_typed(console), ReadConsoleA(console, text, room, got, control); }
static BOOL own_AllocConsole()
{
    if (!AllocConsole()) return FALSE;
    for (int i = 0; i < 3; ++i) standard[i] = kit_console_handle(i ? 2 : 1); // see kit/src/platform/posix/console.h
    return TRUE;
}
static BOOL own_SetConsoleCtrlHandler(uint64_t, BOOL) { return TRUE; } // nobody presses Ctrl+C in it

static uint64_t own_EncodePointer(uint64_t pointer) { return pointer; }
static uint64_t own_DecodePointer(uint64_t pointer) { return pointer; }
// SSE to SSE4.2, cmpxchg16b, the instruction that ends a program at once: what guest_cpuid64 says too.
// The numbers of winnt.h, as processor64.c's cpuid tells: MMX, SSE to SSE4.2, AVX, AVX2, XSAVE, RDRAND, RDTSCP, CMPXCHG16B, no running of data.
static BOOL own_IsProcessorFeaturePresent(DWORD what) { return what < 64 && PROCESSOR_FEATURES64 >> what & 1; }
static uint64_t own_GetEnabledXStateFeatures() { return 7; } // x87, SSE and AVX, as xgetbv
static void own_GetSystemInfo(SYSTEM_INFO *out)
{
    const auto count = static_cast<DWORD>(std::clamp<long>(sysconf(_SC_NPROCESSORS_ONLN), 1, 64));
    std::memset(static_cast<void *>(out), 0, sizeof *out);
    M16(out) = 9; // PROCESSOR_ARCHITECTURE_AMD64
    out->dwPageSize = 0x1000, out->dwAllocationGranularity = 0x10000;
    out->lpMinimumApplicationAddress = reinterpret_cast<void *>(0x10000ull), out->lpMaximumApplicationAddress = reinterpret_cast<void *>(0x7ffffffeffffull);
    out->dwActiveProcessorMask = count == 64 ? ~0ull : (1ull << count) - 1;
    out->dwNumberOfProcessors = count, out->dwProcessorType = 8664, out->wProcessorLevel = 6;
}
static void own_GetNativeSystemInfo(SYSTEM_INFO *out) { own_GetSystemInfo(out); }
static BOOL own_IsWow64Process(HANDLE, BOOL *is) { return *is = FALSE, TRUE; }
static BOOL own_GetProcessAffinityMask(HANDLE, uint64_t *process, uint64_t *system)
{
    SYSTEM_INFO info;
    own_GetSystemInfo(&info);
    return *process = *system = info.dwActiveProcessorMask, TRUE;
}
static BOOL own_SetProcessAffinityMask(HANDLE, uint64_t) { return TRUE; }
static DWORD own_SetThreadIdealProcessor(HANDLE, DWORD) { return 0; }
static DWORD own_SetThreadExecutionState(DWORD state)
{
    static DWORD now = 0x80000000u; // ES_CONTINUOUS
    return std::exchange(now, state);
}
static DWORD own_GetCurrentProcessorNumber() { return 0; }
struct ProcessorNumber { uint16_t group; uint8_t number, reserved; };
static void own_GetCurrentProcessorNumberEx(ProcessorNumber *out) { *out = {}; }
static BOOL own_GetNumaHighestNodeNumber(DWORD *out) { return *out = 0, TRUE; }
// All processors are in one group. The Mac chooses where a thread runs, so what a program sets is only told back.
struct GroupAffinity { uint64_t mask; uint16_t group, reserved[3]; };
static std::map<HANDLE, uint64_t> affinities; // of the threads that asked for one
static uint64_t affinity_of(HANDLE thread)
{
    SYSTEM_INFO info;
    own_GetSystemInfo(&info);
    const auto found = affinities.find(thread);
    return found == affinities.end() ? info.dwActiveProcessorMask : found->second;
}
static BOOL own_GetThreadGroupAffinity(HANDLE thread, GroupAffinity *out)
{
    if (!out) return fails(ERROR_INVALID_PARAMETER);
    return *out = {affinity_of(thread), 0, {}}, TRUE;
}
static BOOL own_SetThreadGroupAffinity(HANDLE thread, const GroupAffinity *wanted, GroupAffinity *before)
{
    SYSTEM_INFO info;
    own_GetSystemInfo(&info);
    if (!wanted || wanted->group || wanted->reserved[0] || wanted->reserved[1] || wanted->reserved[2] || !wanted->mask || wanted->mask & ~info.dwActiveProcessorMask)
        return fails(ERROR_INVALID_PARAMETER);
    if (before) *before = {affinity_of(thread), 0, {}};
    return affinities[thread] = wanted->mask, TRUE;
}
static BOOL own_GetProcessGroupAffinity(HANDLE, uint16_t *count, uint16_t *groups)
{
    if (!count) return fails(ERROR_INVALID_PARAMETER);
    const bool room = *count && groups;
    *count = 1;
    return room ? *groups = 0, TRUE : fails(ERROR_INSUFFICIENT_BUFFER);
}
static void own_ExitProcess(DWORD code)
{
    std::fflush(nullptr);
    last_words(static_cast<int>(code));
    ExitProcess(code);
}

// -- Heaps and lists ----------------------------------------------------------------------

static BOOL own_HeapSetInformation(HANDLE, DWORD, void *, size_t) { return TRUE; } // no setting changes this heap
static BOOL own_HeapQueryInformation(HANDLE, DWORD what, DWORD *out, size_t size, size_t *needed)
{
    if (what || !out || size < sizeof(DWORD)) return fails(ERROR_INVALID_PARAMETER);
    *out = 0;
    if (needed) *needed = sizeof(DWORD);
    return TRUE;
}
static BOOL own_HeapValidate(HANDLE, DWORD, const void *) { return TRUE; }
static size_t own_HeapCompact(HANDLE, DWORD) { return 1 << 20; }
// A lock-free list. The program's threads take turns, so plain reads and writes will do; the count is where Windows keeps it.
struct ListHead { uint64_t count, first; };
static void own_InitializeSListHead(ListHead *head) { *head = {}; }
static uint64_t own_InterlockedPushEntrySList(ListHead *head, uint64_t *entry)
{
    *entry = head->first, ++head->count;
    return std::exchange(head->first, reinterpret_cast<uint64_t>(entry));
}
static uint64_t own_InterlockedPopEntrySList(ListHead *head)
{
    const uint64_t entry = head->first;
    if (entry) head->first = M64(entry), --head->count;
    return entry;
}
static uint64_t own_InterlockedFlushSList(ListHead *head) { return head->count = 0, std::exchange(head->first, 0); }
static WORD own_QueryDepthSList(const ListHead *head) { return static_cast<WORD>(head->count); }

// -- Text and languages: US English ----------------------------------------------------------

static BOOL own_IsValidCodePage(UINT page) { return page == 1252 || page == 20127 || page == CP_UTF8 || kit_page(page); }
static int compare(DWORD flags, const WCHAR *a, int na, const WCHAR *b, int nb)
{
    auto fold = [&](WCHAR x) { return flags & 1 && x >= 'A' && x <= 'Z' ? x + 32 : static_cast<int>(x); }; // NORM_IGNORECASE
    for (int i = 0;; ++i) {
        const int x = na < 0 ? fold(a[i]) : i < na ? fold(a[i]) : 0, y = nb < 0 ? fold(b[i]) : i < nb ? fold(b[i]) : 0;
        if (x != y) return x < y ? 1 : 3;
        if (!x) return 2;
    }
}
static int own_CompareStringW(DWORD, DWORD flags, const WCHAR *a, int na, const WCHAR *b, int nb) { return compare(flags, a, na, b, nb); }
static int own_CompareStringEx(const WCHAR *, DWORD flags, const WCHAR *a, int na, const WCHAR *b, int nb, void *, void *, LPARAM) { return compare(flags, a, na, b, nb); }
static int own_CompareStringOrdinal(const WCHAR *a, int na, const WCHAR *b, int nb, BOOL fold) { return compare(fold != 0, a, na, b, nb); }
static int own_LCMapStringEx(const WCHAR *, DWORD flags, const WCHAR *from, int size, WCHAR *to, int room, void *, void *, LPARAM)
    { return LCMapStringW(0x409, flags, from, size, to, room); }
static int own_GetLocaleInfoEx(const WCHAR *, DWORD type, WCHAR *out, int room) { return GetLocaleInfoW(0x409, type, out, room); }
static int own_GetUserDefaultLocaleName(WCHAR *out, int room)
{
    static const char name[] = "en-US";
    if (room < 6) return fails(122 /* ERROR_INSUFFICIENT_BUFFER */);
    for (int i = 0; i < 6; ++i) out[i] = static_cast<WCHAR>(name[i]);
    return 6;
}
// One language: English, as names or as numbers. The list ends with an empty text.
static BOOL own_GetUserPreferredUILanguages(DWORD flags, ULONG *count, WCHAR *out, ULONG *letters)
{
    const std::string_view list = flags & 4 /* MUI_LANGUAGE_ID */ ? std::string_view("0409\0", 6) : std::string_view("en-US\0", 7);
    if (!count || !letters || (!out && *letters)) return fails(ERROR_INVALID_PARAMETER);
    const ULONG room = *letters;
    *letters = static_cast<ULONG>(list.size()), *count = 1;
    if (!out) return TRUE;
    if (room < list.size()) return fails(122 /* ERROR_INSUFFICIENT_BUFFER */);
    for (size_t i = 0; i < list.size(); ++i) out[i] = static_cast<WCHAR>(list[i]);
    return TRUE;
}
static BOOL own_IsValidLocaleName(const WCHAR *) { return TRUE; }
static DWORD own_LocaleNameToLCID(const WCHAR *, DWORD) { return 0x409; }
static BOOL own_EnumSystemLocalesW(BOOL(CALLBACK *each)(WCHAR *), DWORD)
{
    WCHAR name[] = {'0', '0', '0', '0', '0', '4', '0', '9', 0};
    return each(name), TRUE;
}

// -- Versions ------------------------------------------------------------------------------------

// Windows 10, as the kit's GetVersionEx says.
struct Version { DWORD size, major, minor, build, platform; };
template <class T> static BOOL version_info(Version *out, size_t text)
{
    const DWORD size = out->size;
    if (size < sizeof *out + text * sizeof(T)) return fails(122 /* ERROR_INSUFFICIENT_BUFFER */);
    std::memset(static_cast<void *>(out), 0, size);
    *out = {size, 10, 0, 19045, 2};
    if (size >= sizeof *out + text * sizeof(T) + 8) reinterpret_cast<BYTE *>(out + 1)[text * sizeof(T) + 6] = 1; // VER_NT_WORKSTATION
    return TRUE;
}
static BOOL own_GetVersionExA(Version *out) { return version_info<char>(out, 128); }
static BOOL own_GetVersionExW(Version *out) { return version_info<WCHAR>(out, 128); }
static LONG own_RtlGetVersion(Version *out) { return version_info<WCHAR>(out, 128) ? 0 : static_cast<LONG>(0xc000000du); }
static uint64_t own_VerSetConditionMask(uint64_t mask, DWORD types, BYTE condition)
{
    for (unsigned i = 0; i < 8; ++i) if (types >> i & 1) mask = (mask & ~(7ull << 3 * i)) | (condition & 7ull) << 3 * i;
    return mask;
}
static BOOL version_is(const Version *want, WORD pack, DWORD types, uint64_t mask)
{
    // The parts of a version count together: a larger first part settles it. minor, major, build, platform, two of the service pack.
    const DWORD have[] = {0, 10, 19045, 2, 0, 0}, wanted[] = {want->minor, want->major, want->build, want->platform, 0, pack};
    int order = 0;
    unsigned how = 0;
    for (unsigned i : {1u, 0u, 2u, 5u}) {
        if (!(types >> i & 1)) continue;
        if (!how) how = mask >> 3 * i & 7;
        if (!order) order = have[i] < wanted[i] ? -1 : have[i] > wanted[i];
    }
    const bool good = !how || (how == 1 ? !order : how == 2 ? order > 0 : how == 3 ? order >= 0 : how == 4 ? order < 0 : order <= 0);
    if (good && (!(types & 8) || wanted[3] == have[3])) return TRUE;
    return fails(1150 /* ERROR_OLD_WIN_VERSION */);
}
static LONG own_RtlVerifyVersionInfo(const Version *want, DWORD types, uint64_t mask) // STATUS_REVISION_MISMATCH
    { return version_is(want, M16(reinterpret_cast<uint64_t>(want + 1) + 256), types, mask) ? 0 : static_cast<LONG>(0xc0000059u); }
static void own_RtlGetNtVersionNumbers(DWORD *major, DWORD *minor, DWORD *build) // the build's highest bits say that it is not a test build
{
    for (auto [out, value] : {std::pair<DWORD *, DWORD>{major, 10}, {minor, 0}, {build, 0xf0000000u | 19045}}) if (out) *out = value;
}
static BOOL own_VerifyVersionInfoA(const Version *want, DWORD types, uint64_t mask) { return version_is(want, M16(reinterpret_cast<uint64_t>(want + 1) + 128), types, mask); }
static BOOL own_VerifyVersionInfoW(const Version *want, DWORD types, uint64_t mask) { return version_is(want, M16(reinterpret_cast<uint64_t>(want + 1) + 256), types, mask); }

// -- Files ------------------------------------------------------------------------------------------

static HANDLE own_CreateFile2(const WCHAR *name, DWORD access, DWORD share, DWORD how, const DWORD *more)
    { return CreateFileW(name, access, share, nullptr, how, more ? more[1] | more[2] : 0u, nullptr); }
static HANDLE own_FindFirstFileExW(const WCHAR *name, DWORD, WIN32_FIND_DATAW *out, DWORD, void *, DWORD) { return FindFirstFileW(name, out); }
static HANDLE own_FindFirstFileExA(const char *name, DWORD, WIN32_FIND_DATAA *out, DWORD, void *, DWORD) { return FindFirstFileA(name, out); }
static BOOL own_PeekNamedPipe(HANDLE handle, void *out, DWORD size, DWORD *copied, DWORD *there, DWORD *left)
{
    const int number = standard_number(handle);
    return number < 0 ? PeekNamedPipe(handle, out, size, copied, there, left) : rr95_pipe_peek(number, out, size, copied, there, left);
}
// The three as handles of the kit, for a program that is started. What is made for it is in `made`, to be closed.
const HANDLE *handles_to_give64(const void *startup, HANDLE out[3], std::vector<HANDLE> &made)
{
    if (!kit_start_handles(static_cast<const STARTUPINFOA *>(startup), out)) return nullptr;
    for (int i = 0; i < 3; ++i) {
        const int number = standard_number(out[i]);
        if (number < 0) continue;
        out[i] = rr95_descriptor_handle(number);
        if (out[i] == INVALID_HANDLE_VALUE) out[i] = nullptr;
        else made.push_back(out[i]);
    }
    return out;
}
static HANDLE own_CreateSemaphoreW(SECURITY_ATTRIBUTES *security, LONG first, LONG most, const WCHAR *name) { return CreateSemaphoreA(security, first, most, name ? narrow64(name).c_str() : nullptr); }
static HANDLE own_CreateSemaphoreExW(SECURITY_ATTRIBUTES *security, LONG first, LONG most, const WCHAR *name, DWORD, DWORD) { return own_CreateSemaphoreW(security, first, most, name); }
static HANDLE own_CreateMutexExW(SECURITY_ATTRIBUTES *security, const WCHAR *name, DWORD flags, DWORD) { return CreateMutexA(security, flags & 1, name ? narrow64(name).c_str() : nullptr); }
static HANDLE own_CreateEventExW(SECURITY_ATTRIBUTES *security, const WCHAR *name, DWORD flags, DWORD) { return CreateEventW(security, flags & 1, flags >> 1 & 1, name); }
static void own_GetSystemTimePreciseAsFileTime(FILETIME *out) { GetSystemTimeAsFileTime(out); }
static BOOL own_GetPhysicallyInstalledSystemMemory(uint64_t *kilobytes)
{
    MEMORYSTATUSEX status = {};
    status.dwLength = sizeof status;
    GlobalMemoryStatusEx(&status);
    return *kilobytes = status.ullTotalPhys / 1024, TRUE;
}

BRIDGE_TABLE64(guest_kernel64) {
    OWN64(ReadFile), OWN64(WriteFile), OWN64(GetFileType), OWN64(NtReadFile), OWN64(NtWriteFile), OWN64(GetCommandLineW), OWN64(GetStartupInfoW), OWN64(GetEnvironmentStringsA), OWN64(GetEnvironmentStringsW),
    {"GetEnvironmentStrings", automatic64<&own_GetEnvironmentStringsA>, reinterpret_cast<const void *>(&own_GetEnvironmentStringsA)},
    OWN64(FreeEnvironmentStringsA), OWN64(FreeEnvironmentStringsW), OWN64(SetStdHandle), OWN64(GetStdHandle),
    OWN64(WriteConsoleW), OWN64(WriteConsoleA),
    OWN64(AllocConsole), OWN64(ReadConsoleA), OWN64(ReadConsoleW), OWN64(SetConsoleCtrlHandler), OWN64(EncodePointer), OWN64(DecodePointer), OWN64(IsProcessorFeaturePresent), OWN64(GetEnabledXStateFeatures),
    OWN64(GetSystemInfo), OWN64(GetNativeSystemInfo), OWN64(IsWow64Process), OWN64(GetProcessAffinityMask), OWN64(SetProcessAffinityMask), OWN64(SetThreadIdealProcessor),
    OWN64(SetThreadExecutionState), OWN64(GetCurrentProcessorNumber), OWN64(GetCurrentProcessorNumberEx), OWN64(GetNumaHighestNodeNumber), OWN64(GetThreadGroupAffinity), OWN64(SetThreadGroupAffinity),
    OWN64(GetProcessGroupAffinity), OWN64(ExitProcess), OWN64(HeapSetInformation), OWN64(HeapQueryInformation),
    OWN64(HeapValidate), OWN64(HeapCompact), OWN64(InitializeSListHead), OWN64(InterlockedPushEntrySList), OWN64(InterlockedPopEntrySList), OWN64(InterlockedFlushSList),
    {"RtlInitializeSListHead", automatic64<&own_InitializeSListHead>, reinterpret_cast<const void *>(&own_InitializeSListHead)}, OWN64(QueryDepthSList),
    OWN64(IsValidCodePage), OWN64(CompareStringW), OWN64(CompareStringEx), OWN64(CompareStringOrdinal), OWN64(LCMapStringEx), OWN64(GetLocaleInfoEx),
    OWN64(GetUserDefaultLocaleName), OWN64(GetUserPreferredUILanguages), {"GetSystemPreferredUILanguages", automatic64<&own_GetUserPreferredUILanguages>, reinterpret_cast<const void *>(&own_GetUserPreferredUILanguages)}, OWN64(IsValidLocaleName), OWN64(LocaleNameToLCID), OWN64(EnumSystemLocalesW), OWN64(GetVersionExA), OWN64(GetVersionExW),
    OWN64(RtlGetVersion), OWN64(RtlVerifyVersionInfo), OWN64(RtlGetNtVersionNumbers), OWN64(VerSetConditionMask), OWN64(VerifyVersionInfoA), OWN64(VerifyVersionInfoW), OWN64(CreateFile2), OWN64(FindFirstFileExW),
    OWN64(FindFirstFileExA), OWN64(PeekNamedPipe), OWN64(CreateSemaphoreW), OWN64(CreateSemaphoreExW),
    OWN64(CreateMutexExW), OWN64(CreateEventExW), OWN64(GetSystemTimePreciseAsFileTime), OWN64(GetPhysicallyInstalledSystemMemory), {nullptr, nullptr, nullptr},
};
