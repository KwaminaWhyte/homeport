// The PC, its times and drives, files with the names that 16-bit Windows gave its calls, and the program's own memory and state.
#include "bridge_absent.h"
#include "bridge_windows.h"
#include "threads.h"

#include <mach/mach.h>
#include <sys/mman.h>
#include <unistd.h>

#include <algorithm>

SAME_LAYOUT(SYSTEM_POWER_STATUS, 12);

namespace {

template <uint32_t Result, size_t Arguments> void answer(Cpu *c) { finish(c, Result, Arguments); }

// Another call of the bridge that does the work, with other arguments.
uint32_t windows(const char *name, std::initializer_list<uint32_t> arguments) { return guest_callback(bridge_address(name), arguments.begin(), static_cast<int>(arguments.size())); }
uint32_t text_block(uint32_t wide) { return wide ? guest_copy(ansi_text(wide).c_str(), ansi_text(wide).size() + 1) : 0; } // the caller frees it

// The PC

void bridge_GetVersionExW(Cpu *c)
{
    enum : uint32_t { OLD = 276, NEW = 284, OLD_A = 148, NEW_A = 156 };
    uint32_t out = argument(c, 0), size = M32(out);
    if (size != OLD && size != NEW) return SetLastError(ERROR_INSUFFICIENT_BUFFER), finish(c, 0, 1);
    uint32_t plain = guest_alloc(NEW_A);
    M32(plain) = size == NEW ? NEW_A : OLD_A;
    windows("GetVersionExA", {plain});
    std::memset(&M8(out + 4), 0, size - 4);
    std::memcpy(&M8(out + 4), &M8(plain + 4), 16);
    put_wide(pointer<char>(plain + 20), out + 20, 128);
    if (size == NEW) std::memcpy(&M8(out + OLD), &M8(plain + OLD_A), 8);
    guest_free(plain);
    finish(c, 1, 1);
}
void bridge_GetComputerNameW(Cpu *c)
{
    char name[256];
    DWORD size = sizeof name;
    uint32_t out = argument(c, 0), room = M32(argument(c, 1));
    if (!GetComputerNameA(name, &size)) return finish(c, 0, 2);
    M32(argument(c, 1)) = size < room ? size : size + 1;
    if (size >= room) SetLastError(ERROR_INSUFFICIENT_BUFFER);
    else put_wide(name, out, room);
    finish(c, size < room, 2);
}
uint32_t processors() { return static_cast<uint32_t>(std::clamp(sysconf(_SC_NPROCESSORS_ONLN), 1L, 32L)); }
uint32_t processor_mask() { return static_cast<uint32_t>((1ull << processors()) - 1); }
void bridge_GetProcessAffinityMask(Cpu *c)
{
    M32(argument(c, 1)) = M32(argument(c, 2)) = processor_mask();
    finish(c, 1, 3);
}
// How much memory the program keeps at hand: only a wish, on Windows too. The numbers are those that every program starts with.
uint32_t working_set[2] = {50 * 4096, 345 * 4096};
void bridge_GetProcessWorkingSetSize(Cpu *c)
{
    M32(argument(c, 1)) = working_set[0], M32(argument(c, 2)) = working_set[1];
    finish(c, 1, 3);
}
void bridge_SetProcessWorkingSetSize(Cpu *c)
{
    uint32_t least = argument(c, 1), most = argument(c, 2);
    bool give_back = least == ~0u && most == ~0u, good = give_back || (least && least < most);
    if (good && !give_back) working_set[0] = least, working_set[1] = most;
    if (!good) SetLastError(ERROR_INVALID_PARAMETER);
    finish(c, good, 3);
}
void bridge_GetLogicalProcessorInformation(Cpu *c) // one core for each processor, all on one chip
{
    enum : uint32_t { ENTRY = 24, CORE = 0, PACKAGE = 3 };
    uint32_t out = argument(c, 0), size = argument(c, 1), need = (processors() + 1) * ENTRY, have = M32(size);
    M32(size) = need;
    if (!out || have < need) return SetLastError(ERROR_INSUFFICIENT_BUFFER), finish(c, 0, 2);
    std::memset(&M8(out), 0, need);
    for (uint32_t i = 0; i < processors(); ++i) M32(out + i * ENTRY) = 1u << i, M32(out + i * ENTRY + 4) = CORE;
    M32(out + processors() * ENTRY) = processor_mask(), M32(out + processors() * ENTRY + 4) = PACKAGE;
    finish(c, 1, 2);
}
void bridge_GetNumaHighestNodeNumber(Cpu *c) { M32(argument(c, 0)) = 0; finish(c, 1, 1); }
void bridge_GetProcessVersion(Cpu *c) // the Windows that the program was made for, from its header
{
    uint32_t header = guest_base + M32(guest_base + 0x3c), optional = header + 24, id = argument(c, 0);
    if (id && id != GetCurrentProcessId()) return SetLastError(ERROR_INVALID_PARAMETER), finish(c, 0, 1);
    finish(c, static_cast<uint32_t>(M16(optional + 48)) << 16 | M16(optional + 50), 1);
}
void bridge_FileTimeToDosDateTime(Cpu *c) { finish(c, static_cast<uint32_t>(FileTimeToDosDateTime(pointer<FILETIME>(argument(c, 0)), pointer<WORD>(argument(c, 1)), pointer<WORD>(argument(c, 2)))), 3); }

// The Gregorian calendar, in English
void bridge_EnumCalendarInfoA(Cpu *c)
{
    enum { NUMBER_ = 1, NAME = 2, ERA = 4, SHORT_DATE = 5, LONG_DATE = 6, DAY = 7, ANY_CALENDAR = -1 };
    static const char *const days[] = {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};
    static const char *const months[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
    enum { SHORT_DAY = 14, MONTH = 21, SHORT_MONTH = 34, MONTHS = 12 };
    auto calendar = static_cast<int32_t>(argument(c, 2));
    int kind = static_cast<int>(argument(c, 3) & 0xffff);
    std::string text;
    if (kind == NUMBER_) text = "1";
    else if (kind == NAME) text = "Gregorian Calendar";
    else if (kind == ERA) text = "A.D.";
    else if (kind == SHORT_DATE) text = "M/d/yyyy";
    else if (kind == LONG_DATE) text = "dddd, MMMM d, yyyy";
    else if (kind >= DAY && kind < SHORT_DAY) text = days[kind - DAY];
    else if (kind >= SHORT_DAY && kind < MONTH) text = std::string(days[kind - SHORT_DAY]).substr(0, 3);
    else if (kind >= MONTH && kind < MONTH + MONTHS) text = months[kind - MONTH];
    else if (kind >= SHORT_MONTH && kind < SHORT_MONTH + MONTHS) text = std::string(months[kind - SHORT_MONTH]).substr(0, 3);
    if (text.empty() || (calendar != ANY_CALENDAR && calendar != 1)) return SetLastError(text.empty() ? 1004 /* ERROR_INVALID_FLAGS */ : ERROR_INVALID_PARAMETER), finish(c, 0, 4);
    uint32_t block = guest_copy(text.c_str(), text.size() + 1);
    guest_callback(argument(c, 0), &block, 1);
    guest_free(block);
    finish(c, 1, 4);
}

// Drives and files

void bridge_GetLogicalDriveStringsW(Cpu *c)
{
    char plain[256];
    uint32_t room = argument(c, 0), out = argument(c, 1), size = GetLogicalDriveStringsA(sizeof plain, plain);
    if (size + 1 > room) return finish(c, size + 1, 2);
    for (uint32_t i = 0; i <= size; ++i) M16(out + i * 2) = static_cast<unsigned char>(plain[i]);
    finish(c, size, 2);
}
void bridge_CopyFileExW(Cpu *c) // the program is not told of the progress: it is there at once
{
    finish(c, static_cast<uint32_t>(CopyFileW(pointer<WCHAR>(argument(c, 0)), pointer<WCHAR>(argument(c, 1)), argument(c, 5) & 1)), 6);
}
template <bool Wide> void find_first_file_ex(Cpu *c) // the level of detail and the kind of search do not change what is found
{
    if (Wide) return finish(c, number_of(FindFirstFileW(pointer<WCHAR>(argument(c, 0)), pointer<WIN32_FIND_DATAW>(argument(c, 2)))), 6);
    finish(c, number_of(FindFirstFileA(pointer<char>(argument(c, 0)), pointer<WIN32_FIND_DATAA>(argument(c, 2)))), 6);
}

HANDLE open_file(uint32_t name, uint32_t style, bool create)
{
    static const DWORD access[] = {GENERIC_READ, GENERIC_WRITE, GENERIC_READ | GENERIC_WRITE, GENERIC_READ};
    return CreateFileA(pointer<char>(name), create ? GENERIC_READ | GENERIC_WRITE : access[style & 3], FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, create ? CREATE_ALWAYS : OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
}
void bridge__lopen(Cpu *c) { finish(c, number_of(open_file(argument(c, 0), argument(c, 1), false)), 2); }
void bridge__lcreat(Cpu *c) { finish(c, number_of(open_file(argument(c, 0), 0, true)), 2); }
void bridge__lclose(Cpu *c) { finish(c, CloseHandle(object_or_number(argument(c, 0))) ? 0 : UINT32_MAX, 1); }
void bridge__llseek(Cpu *c) { finish(c, SetFilePointer(object_or_number(argument(c, 0)), static_cast<LONG>(argument(c, 1)), nullptr, argument(c, 2)), 3); }
void bridge__lread(Cpu *c)
{
    DWORD done = 0;
    finish(c, ReadFile(object_or_number(argument(c, 0)), pointer(argument(c, 1)), argument(c, 2), &done, nullptr) ? done : UINT32_MAX, 3);
}
void bridge__lwrite(Cpu *c) // nothing to write cuts the file off here
{
    DWORD done = 0;
    HANDLE file = object_or_number(argument(c, 0));
    BOOL good = argument(c, 2) ? WriteFile(file, pointer(argument(c, 1)), argument(c, 2), &done, nullptr) : SetEndOfFile(file);
    finish(c, good ? done : UINT32_MAX, 3);
}
void bridge_OpenFile(Cpu *c) // the kit finds the whole name, and the program gets a handle that works with every call
{
    uint32_t info = argument(c, 1), style = argument(c, 2);
    if (!info || style & (OF_PARSE | OF_DELETE | OF_EXIST)) return finish(c, static_cast<uint32_t>(OpenFile(argument(c, 0) ? pointer<char>(argument(c, 0)) : nullptr, info ? pointer<OFSTRUCT>(info) : nullptr, style)), 3);
    OpenFile(pointer<char>(argument(c, 0)), pointer<OFSTRUCT>(info), OF_PARSE);
    HANDLE file = open_file(argument(c, 0), style, (style & OF_CREATE) != 0);
    if (file == INVALID_HANDLE_VALUE) pointer<OFSTRUCT>(info)->nErrCode = static_cast<WORD>(GetLastError());
    finish(c, number_of(file), 3);
}
static void open_mapping(Cpu *c, bool wide)
{
    TextOrNumber name(argument(c, 2), wide);
    finish(c, number_of(OpenFileMappingA(argument(c, 0), argument(c, 1), name)), 3);
}
void bridge_OpenFileMappingA(Cpu *c) { open_mapping(c, false); }
void bridge_OpenFileMappingW(Cpu *c) { open_mapping(c, true); }
void bridge_CreateFileMappingW(Cpu *c)
{
    TextOrNumber name(argument(c, 5), true);
    finish(c, number_of(CreateFileMappingA(take<HANDLE>(argument(c, 0)), nullptr, argument(c, 2), argument(c, 3), argument(c, 4), name)), 6);
}
void bridge_CreateMutexW(Cpu *c)
{
    uint32_t name = text_block(argument(c, 2)), result = windows("CreateMutexA", {argument(c, 0), argument(c, 1), name});
    guest_free(name);
    finish(c, result, 3);
}
void bridge_CallNtPowerInformation(Cpu *c)
{
    const uint32_t out = argument(c, 3);
    finish(c, static_cast<uint32_t>(CallNtPowerInformation(static_cast<int>(argument(c, 0)), nullptr, 0, out ? pointer<BYTE>(out) : nullptr, argument(c, 4))), 5);
}
void bridge_VariantTimeToDosDateTime(Cpu *c)
{
    double time;
    std::memcpy(&time, &M32(c->esp + 4), sizeof time); // in two places
    auto half = [&](int i) { return argument(c, i) ? pointer<USHORT>(argument(c, i)) : nullptr; };
    finish(c, static_cast<uint32_t>(VariantTimeToDosDateTime(time, half(2), half(3))), 4);
}
void bridge_GetDiskFreeSpaceEx(Cpu *c) // whatever folder is asked about: the kit has one disk
{
    auto number = [&](int i) { return argument(c, i) ? pointer<ULARGE_INTEGER>(argument(c, i)) : nullptr; };
    finish(c, static_cast<uint32_t>(GetDiskFreeSpaceExA(nullptr, number(1), number(2), number(3))), 4);
}
void bridge_OpenMutexW(Cpu *c)
{
    uint32_t name = text_block(argument(c, 2)), result = windows("OpenMutexA", {argument(c, 0), argument(c, 1), name});
    guest_free(name);
    finish(c, result, 3);
}
void bridge_GetModuleHandleExA(Cpu *c)
{
    enum { FROM_ADDRESS = 4 };
    uint32_t name = argument(c, 1), wide = argument(c, 0) & FROM_ADDRESS || !name ? 0 : guest_wide(pointer<char>(name));
    uint32_t result = windows("GetModuleHandleExW", {argument(c, 0), wide ? wide : name, argument(c, 2)});
    if (wide) guest_free(wide);
    finish(c, result, 3);
}

// Locks on a part of a file. Who waits for one lets the program's other threads run.
template <bool Lock> void file_lock(Cpu *c)
{
    const uint32_t first = argument(c, 0), low = argument(c, Lock ? 3 : 2), high = argument(c, Lock ? 4 : 3), at = argument(c, Lock ? 5 : 4);
    const uint32_t flags = Lock ? argument(c, 1) : 0, reserved = argument(c, Lock ? 2 : 1);
    constexpr int count = Lock ? 6 : 5;
    if (!at) return SetLastError(ERROR_INVALID_PARAMETER), finish(c, 0, count);
    HANDLE file = first ? object_of(first) : nullptr;
    OVERLAPPED overlap = {};
    overlap.Offset = M32(at + 8), overlap.OffsetHigh = M32(at + 12);
    overlap.hEvent = M32(at + 16) ? object_of(M32(at + 16)) : nullptr;
    BOOL good = FALSE;
    DWORD error = 0;
    auto done = [&] {
        good = Lock ? LockFileEx(file, flags | LOCKFILE_FAIL_IMMEDIATELY, reserved, low, high, &overlap) : UnlockFileEx(file, reserved, low, high, &overlap);
        error = good ? 0 : GetLastError();
        return good || !Lock || flags & LOCKFILE_FAIL_IMMEDIATELY || error != ERROR_LOCK_VIOLATION;
    };
    if (!done()) {
        guest_waits_outside(true); // another program may hold it
        guest_wait(done, INFINITE, {"a part of a file that is locked"});
        guest_waits_outside(false);
    }
    if (good) M32(at) = M32(at + 4) = 0;
    else SetLastError(error);
    finish(c, static_cast<uint32_t>(good), count);
}

// The program's memory. The Mac says whether it can be read.
bool is_self(uint32_t process) { return process == UINT32_MAX; }
template <bool Write> void process_memory(Cpu *c)
{
    uint32_t address = argument(c, 1), block = argument(c, 2), size = argument(c, 3), out = argument(c, 4);
    if (!is_self(argument(c, 0))) return SetLastError(ERROR_INVALID_HANDLE), finish(c, 0, 5);
    uint32_t from = Write ? block : address, to = Write ? address : block;
    vm_size_t done = 0;
    bool good = from + size >= from && vm_read_overwrite(mach_task_self(), reinterpret_cast<vm_address_t>(&M8(from)), size, reinterpret_cast<vm_address_t>(&M8(to)), &done) == KERN_SUCCESS;
    if (out) M32(out) = good ? size : 0;
    if (!good) SetLastError(299 /* ERROR_PARTIAL_COPY */);
    finish(c, good, 5);
}
void bridge_VirtualQueryEx(Cpu *c)
{
    if (!is_self(argument(c, 0))) return SetLastError(ERROR_INVALID_HANDLE), finish(c, 0, 4);
    finish(c, windows("VirtualQuery", {argument(c, 1), argument(c, 2), argument(c, 3)}), 4);
}
void bridge_IsBadStringPtrA(Cpu *c)
{
    uint32_t at = argument(c, 0), most = argument(c, 1);
    for (uint32_t i = 0; i < most; ++i) {
        char letter = 1;
        vm_size_t done = 0;
        if (!at || vm_read_overwrite(mach_task_self(), reinterpret_cast<vm_address_t>(&M8(at + i)), 1, reinterpret_cast<vm_address_t>(&letter), &done) != KERN_SUCCESS) return finish(c, 1, 2);
        if (!letter) break;
    }
    finish(c, 0, 2);
}
template <auto F> void lock_memory(Cpu *c)
{
    bool good = !F(&M8(argument(c, 0)), argument(c, 1));
    if (!good) SetLastError(ERROR_NOT_ENOUGH_MEMORY);
    finish(c, good, 2);
}
void bridge_InterlockedPopEntrySList(Cpu *c)
{
    uint32_t head = argument(c, 0), first = M32(head);
    if (first) M32(head) = M32(first);
    finish(c, first, 1);
}
void bridge_QueryDepthSList(Cpu *c)
{
    uint32_t count = 0;
    for (uint32_t at = M32(argument(c, 0)); at; at = M32(at)) ++count;
    finish(c, count & 0xffff, 1);
}

// The registers, for programs that write a report when they stop.
void bridge_RtlCaptureContext(Cpu *c)
{
    enum : uint32_t { SIZE_ = 716, FULL = 0x10007 };
    uint32_t out = argument(c, 0);
    std::memset(&M8(out), 0, SIZE_);
    M32(out) = FULL, M32(out + 0x9c) = c->edi, M32(out + 0xa0) = c->esi, M32(out + 0xa4) = c->ebx, M32(out + 0xa8) = c->edx, M32(out + 0xac) = c->ecx, M32(out + 0xb0) = c->eax;
    M32(out + 0xb4) = c->ebp, M32(out + 0xb8) = M32(c->esp), M32(out + 0xbc) = 0x23, M32(out + 0xc0) = 0x202, M32(out + 0xc4) = c->esp + 8, M32(out + 0xc8) = 0x2b;
    finish(c, 0, 1);
}

void bridge_SystemFunction036(Cpu *c) // RtlGenRandom
{
    arc4random_buf(&M8(argument(c, 0)), argument(c, 1));
    finish(c, 1, 2);
}

} // namespace

BRIDGE_TABLE(guest_bridge_kernel_more) {
    CALL(GlobalAddAtomA), CALL(GlobalFindAtomA), CALL(GlobalDeleteAtom), CALL(GlobalGetAtomNameA), CALL(AddAtomA), CALL(FindAtomA), CALL(DeleteAtom), CALL(GetAtomNameA),
    OWN(GetVersionExW), OWN(GetComputerNameW), OWN(GetProcessAffinityMask), ABSENT(SetProcessAffinityMask, 2, 0, ERROR_NOT_SUPPORTED, "the Mac chooses the processor"), OWN(GetLogicalProcessorInformation),
    OWN(GetNumaHighestNodeNumber), {"GetCurrentProcessorNumber", answer<0, 0>}, OWN(GetProcessVersion), CALL(GetSystemPowerStatus), {"GetNativeSystemInfo", [](Cpu *c) { finish(c, windows("GetSystemInfo", {argument(c, 0)}), 1); }},
    CALL(GlobalAddAtomW), CALL(GlobalFindAtomW), CALL(GlobalGetAtomNameW), CALL(AddAtomW), CALL(FindAtomW), CALL(GetAtomNameW), OWN(GetProcessWorkingSetSize), OWN(SetProcessWorkingSetSize),
    CALL(FileTimeToDosDateTime), CALL(DosDateTimeToFileTime), CALL(GetThreadTimes), OWN(EnumCalendarInfoA), CALL(SetThreadLocale), CALL(GetSystemDefaultLangID), CALL(IsDBCSLeadByte),
    CALL(GetLogicalDriveStringsA), OWN(GetLogicalDriveStringsW), OWN(CopyFileExW), {"FindFirstFileExA", find_first_file_ex<false>}, {"FindFirstFileExW", find_first_file_ex<true>},
    ABSENT(DeviceIoControl, 8, 0, ERROR_NOT_SUPPORTED, "devices are not reached"), {"AreFileApisANSI", answer<1, 0>}, {"SetFileApisToANSI", answer<0, 0>},
    ABSENT(SetFileApisToOEM, 0, 0, NO_ERROR, "file names stay in Windows' code page"),
    OWN(_lopen), OWN(_lcreat), OWN(_lclose), OWN(_llseek), OWN(_lread), OWN(_lwrite), {"_hread", bridge__lread}, {"_hwrite", bridge__lwrite}, OWN(OpenFile),
    OWN(OpenFileMappingA), OWN(OpenFileMappingW), OWN(CreateFileMappingW), OWN(CreateMutexW), OWN(OpenMutexW), CALL(OpenEventA), CALL(OpenEventW), CALL(OpenSemaphoreA), CALL(OpenSemaphoreW),
    CALL(GetDiskFreeSpaceW), {"GetDiskFreeSpaceExA", bridge_GetDiskFreeSpaceEx}, {"GetDiskFreeSpaceExW", bridge_GetDiskFreeSpaceEx}, OWN(CallNtPowerInformation), {"ReportFault", answer<3 /* frrvErr */, 2>}, CALL(SHDeleteKeyA), CALL(SHDeleteKeyW), CALL(DosDateTimeToVariantTime), OWN(VariantTimeToDosDateTime),
    CALL(GetProfileIntW), CALL(GetProfileStringW), CALL(WriteProfileStringW),
    OWN(GetModuleHandleExA),
    {"LockFileEx", file_lock<true>}, {"UnlockFileEx", file_lock<false>},
    {"ReadProcessMemory", process_memory<false>}, {"WriteProcessMemory", process_memory<true>}, OWN(VirtualQueryEx), OWN(IsBadStringPtrA), {"VirtualLock", lock_memory<mlock>}, {"VirtualUnlock", lock_memory<munlock>},
    OWN(InterlockedPopEntrySList), OWN(QueryDepthSList), OWN(RtlCaptureContext),
    ABSENT(SetThreadContext, 2, 0, ERROR_INVALID_HANDLE, "a thread cannot be sent elsewhere"), ABSENT(GetThreadSelectorEntry, 3, 0, ERROR_NOT_SUPPORTED, "there are no segments"), {"FlushInstructionCache", answer<1, 3>},
    CALL(RegQueryInfoKeyA), CALL(RegQueryInfoKeyW), OWN(SystemFunction036),
    {nullptr, nullptr},
};
