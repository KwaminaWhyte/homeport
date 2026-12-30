// Calls of a 64-bit program that need a thread of the bridge (sound that tells when it is done, work for other threads, timers in
// a queue), and more wide forms and small things that the kit does not have.
#include "threads64.h"
#include "format64.h"

#include <mutex>
#include <type_traits>

#include <wincrypt.h>
#include <winver.h>
#include <mach/mach.h>
#include <sys/statvfs.h>

extern "C" char *getlogin(void);
extern "C" BOOL kit_post_thread_message(DWORD thread, UINT message, WPARAM wparam, LPARAM lparam);
typedef void KitWaveNotify64(void *user, UINT message, WAVEHDR *header, DWORD flags);
extern "C" bool kit_sound_by_clock(void);
extern "C" MMRESULT kit_waveOutOpenNotify(LPHWAVEOUT out, UINT device, LPCWAVEFORMATEX format, DWORD_PTR callback, DWORD_PTR instance, DWORD flags, KitWaveNotify64 *notify, void *user);
extern "C" MMRESULT kit_waveInOpenNotify(LPHWAVEIN out, UINT device, LPCWAVEFORMATEX format, DWORD_PTR callback, DWORD_PTR instance, DWORD flags, KitWaveNotify64 *notify, void *user);

static BOOL fails(DWORD error) { return SetLastError(error), FALSE; }

// -- Sound ------------------------------------------------------------------------------------------------------------
// The kit tells from a thread of its own that a part was played. The program hears it from a thread that waits for its turn.

struct Wave { uint64_t handle; DWORD type; uint64_t callback, instance; bool device; };
struct WaveNews { Wave *wave; UINT message; WAVEHDR *header; };
static std::mutex &news_lock = *new std::mutex; // never destroyed: the kit's thread may outlive the program's end
static std::deque<WaveNews> &news = *new std::deque<WaveNews>;
static int waves_open; // those a device moves on, not the clock; used in the program's turn only
static uint64_t news_heard, news_told; // how many, the first under the lock
static DWORD teller; // the thread that calls back

static void wave_news(void *user, UINT message, WAVEHDR *header, DWORD)
{
    std::lock_guard<std::mutex> hold(news_lock);
    news.push_back({static_cast<Wave *>(user), message, header});
    ++news_heard;
}
static bool next_news(WaveNews *out)
{
    std::lock_guard<std::mutex> hold(news_lock);
    if (news.empty()) return false;
    *out = news.front(), news.pop_front();
    return true;
}
static bool any_news()
{
    std::lock_guard<std::mutex> hold(news_lock);
    return !news.empty();
}
static void tell(const WaveNews &what)
{
    const Wave wave = *what.wave;
    const auto header = reinterpret_cast<uint64_t>(what.header);
    if (what.message == WOM_CLOSE || what.message == WIM_CLOSE) waves_open -= wave.device, delete what.wave;
    if (wave.type == CALLBACK_FUNCTION) {
        const uint64_t arguments[] = {wave.handle, what.message, wave.instance, header, 0};
        guest_callback64(wave.callback, arguments, 5);
    } else if (wave.type == CALLBACK_EVENT) SetEvent(reinterpret_cast<HANDLE>(wave.callback));
    else if (wave.type == CALLBACK_WINDOW) PostMessageA(reinterpret_cast<HWND>(wave.callback), what.message, wave.handle, static_cast<LPARAM>(header));
    else if (wave.type == CALLBACK_THREAD) kit_post_thread_message(static_cast<DWORD>(wave.callback), what.message, wave.handle, static_cast<LPARAM>(header));
}
static void start_teller()
{
    static bool started;
    if (std::exchange(started, true)) return;
    guest_helper([]() -> uint32_t {
        teller = GetCurrentThreadId();
        for (;;) {
            guest_wait([] {
                const bool some = any_news();
                guest_waits_outside(waves_open > 0);
                return some;
            }, INFINITE, {"news of a sound"});
            for (WaveNews one; next_news(&one); ++news_told) tell(one);
        }
    });
}
template <class H, class Plain, class Notify>
static MMRESULT open_wave(H *out, UINT device, const WAVEFORMATEX *format, uint64_t callback, uint64_t instance, DWORD flags, Plain plain, Notify notify)
{
    const DWORD type = flags & CALLBACK_TYPEMASK, others = flags & ~static_cast<DWORD>(CALLBACK_TYPEMASK);
    if (!out || !format || type == CALLBACK_NULL || flags & WAVE_FORMAT_QUERY) return plain(out, device, format, 0, 0, others);
    if (!callback) return MMSYSERR_INVALPARAM;
    auto wave = new Wave{0, type, callback, instance, std::is_same_v<H, HWAVEIN> || !kit_sound_by_clock()};
    if (MMRESULT error = notify(out, device, format, 0, 0, others, wave_news, wave)) return delete wave, error;
    wave->handle = reinterpret_cast<uint64_t>(*out), waves_open += wave->device;
    start_teller();
    return MMSYSERR_NOERROR;
}
static MMRESULT own_waveOutOpen(HWAVEOUT *out, UINT device, const WAVEFORMATEX *format, uint64_t callback, uint64_t instance, DWORD flags)
    { return open_wave(out, device, format, callback, instance, flags, waveOutOpen, kit_waveOutOpenNotify); }
static MMRESULT own_waveInOpen(HWAVEIN *out, UINT device, const WAVEFORMATEX *format, uint64_t callback, uint64_t instance, DWORD flags)
    { return open_wave(out, device, format, callback, instance, flags, waveInOpen, kit_waveInOpenNotify); }

// A device that is closed calls back no more: a program frees what its callback uses right after closing. The kit has told all of its
// news when it returns; here the program hears it. Not for ever, in case the program holds a lock that its callback wants.
template <class H> static MMRESULT close_wave(H handle, MMRESULT (*close)(H))
{
    const MMRESULT error = close(handle);
    if (error || GetCurrentThreadId() == teller) return error;
    uint64_t last;
    { std::lock_guard<std::mutex> hold(news_lock); last = news_heard; }
    if (news_told < last) guest_wait([last] { return news_told >= last; }, 1000, {"the last news of a sound"});
    return error;
}
static MMRESULT own_waveOutClose(HWAVEOUT out) { return close_wave(out, waveOutClose); }
static MMRESULT own_waveInClose(HWAVEIN in) { return close_wave(in, waveInClose); }

// -- Work for other threads ----------------------------------------------------------------------------------------------

static BOOL own_QueueUserWorkItem(uint64_t function, uint64_t parameter, DWORD)
{
    guest_helper([=] { return static_cast<uint32_t>(guest_callback64(function, &parameter, 1).whole); });
    return TRUE;
}
struct Work { uint64_t function, context; int waiting, running; bool closed; };
static Work *own_CreateThreadpoolWork(uint64_t function, uint64_t context, void *) { return new Work{function, context, 0, 0, false}; }
static void work_ended(Work *work) { if (work->closed && !work->waiting && !work->running) delete work; }
static void own_SubmitThreadpoolWork(Work *work)
{
    ++work->waiting;
    guest_helper([work] {
        if (work->waiting) { // not cancelled
            --work->waiting, ++work->running;
            const uint64_t arguments[] = {0, work->context, reinterpret_cast<uint64_t>(work)};
            guest_callback64(work->function, arguments, 3);
            --work->running;
        }
        work_ended(work);
        return 0u;
    });
}
static void own_WaitForThreadpoolWorkCallbacks(Work *work, BOOL cancel)
{
    if (cancel) work->waiting = 0;
    guest_wait([work] { return !work->waiting && !work->running; }, INFINITE, {"work of the thread pool"});
}
static void own_CloseThreadpoolWork(Work *work) { work->closed = true, work_ended(work); }
static BOOL own_TrySubmitThreadpoolCallback(uint64_t function, uint64_t context, void *)
{
    guest_helper([=] {
        const uint64_t arguments[] = {0, context};
        return guest_callback64(function, arguments, 2), 0u;
    });
    return TRUE;
}

struct QueueTimer { uint64_t function, parameter; uint64_t due; DWORD period; bool stopped, running, ended; };
static void *own_CreateTimerQueue() { return new int(0); }
static BOOL own_CreateTimerQueueTimer(QueueTimer **out, void *, uint64_t function, uint64_t parameter, DWORD due, DWORD period, ULONG)
{
    auto timer = *out = new QueueTimer{function, parameter, GetTickCount64() + due, period, false, false, false};
    guest_helper([timer] {
        while (!timer->stopped) {
            const uint64_t now = GetTickCount64();
            if (timer->due > now && guest_wait([timer] { return timer->stopped; }, static_cast<uint32_t>(timer->due - now), {"a timer of a queue"})) break;
            const uint64_t arguments[] = {timer->parameter, 1};
            timer->running = true;
            guest_callback64(timer->function, arguments, 2);
            timer->running = false;
            if (!timer->period) guest_wait([timer] { return timer->stopped; }, INFINITE, {"the end of a timer"});
            timer->due = std::max<uint64_t>(timer->due + timer->period, GetTickCount64());
        }
        return timer->ended = true, 0u;
    });
    return TRUE;
}
static BOOL own_DeleteTimerQueueTimer(void *, QueueTimer *timer, HANDLE done) // the record stays: its thread may still look at it
{
    if (!timer) return fails(ERROR_INVALID_HANDLE);
    timer->stopped = true;
    if (done == INVALID_HANDLE_VALUE) return guest_wait([timer] { return timer->ended; }, INFINITE, {"the end of a timer"}), TRUE;
    if (done) SetEvent(done);
    return timer->running ? fails(997 /* ERROR_IO_PENDING */) : TRUE;
}
static BOOL own_DeleteTimerQueue(void *) { return TRUE; }

struct ObjectWait { uint64_t function, parameter; HANDLE object, done; DWORD limit; bool once, stopped, running, ended; };
static BOOL own_RegisterWaitForSingleObject(ObjectWait **out, HANDLE object, uint64_t function, uint64_t parameter, DWORD limit, ULONG flags)
{
    HANDLE kept = nullptr; // the program may close its own
    if (!out || !DuplicateHandle(GetCurrentProcess(), object, GetCurrentProcess(), &kept, 0, FALSE, DUPLICATE_SAME_ACCESS)) return fails(ERROR_INVALID_HANDLE);
    auto wait = *out = new ObjectWait{function, parameter, kept, nullptr, limit, (flags & 8 /* WT_EXECUTEONLYONCE */) != 0, false, false, false};
    guest_helper([wait] {
        while (!wait->stopped) {
            const bool ready = guest_wait([wait] { return wait->stopped || WaitForSingleObject(wait->object, 0) != WAIT_TIMEOUT; }, wait->limit, {"an object, for the thread pool"});
            if (wait->stopped) break;
            const uint64_t arguments[] = {wait->parameter, !ready};
            wait->running = true;
            guest_callback64(wait->function, arguments, 2);
            wait->running = false;
            if (wait->once) guest_wait([wait] { return wait->stopped; }, INFINITE, {"the end of a wait"});
        }
        CloseHandle(wait->object);
        if (wait->done) SetEvent(wait->done);
        return wait->ended = true, 0u;
    });
    return TRUE;
}
static BOOL own_UnregisterWaitEx(ObjectWait *wait, HANDLE done) // the record stays, as a timer's
{
    if (!wait) return fails(ERROR_INVALID_HANDLE);
    if (done && done != INVALID_HANDLE_VALUE) wait->done = done;
    wait->stopped = true;
    if (done == INVALID_HANDLE_VALUE) return guest_wait([wait] { return wait->ended; }, INFINITE, {"the end of a wait"}), TRUE;
    return wait->running ? fails(997 /* ERROR_IO_PENDING */) : TRUE;
}
static BOOL own_UnregisterWait(ObjectWait *wait) { return own_UnregisterWaitEx(wait, nullptr); }

// -- Wide forms -----------------------------------------------------------------------------------------------------------

static const char *or_null(const std::string &text, const WCHAR *was) { return was ? text.c_str() : nullptr; }
#define NARROW(name) or_null(name ? narrow64(name) : std::string(), name)
static bool give_wide(const char *from, WCHAR *out, size_t room)
{
    const std::u16string text = to_wide64(from, std::strlen(from));
    if (!out || text.size() >= room) return false;
    return std::memcpy(out, text.c_str(), (text.size() + 1) * 2), true;
}
static HANDLE own_CreateFileMappingW(HANDLE file, SECURITY_ATTRIBUTES *security, DWORD protect, DWORD high, DWORD low, const WCHAR *name)
    { return CreateFileMappingA(file, security, protect, high, low, NARROW(name)); }
static HANDLE own_OpenFileMappingW(DWORD access, BOOL inherit, const WCHAR *name) { return OpenFileMappingA(access, inherit, NARROW(name)); }
static void *own_MapViewOfFileEx(HANDLE mapping, DWORD access, DWORD high, DWORD low, size_t bytes, void *wanted) // at the place it wants only if that is where it would go
{
    void *got = MapViewOfFile(mapping, access, high, low, bytes);
    if (!wanted || !got || got == wanted) return got;
    UnmapViewOfFile(got);
    return SetLastError(ERROR_INVALID_ADDRESS), nullptr;
}
static HANDLE own_CreateMutexW(SECURITY_ATTRIBUTES *security, BOOL owned, const WCHAR *name) { return CreateMutexA(security, owned, NARROW(name)); }
static HANDLE own_OpenMutexW(DWORD access, BOOL inherit, const WCHAR *name) { return OpenMutexA(access, inherit, NARROW(name)); }
static BOOL own_GetVolumeInformationW(const WCHAR *root, WCHAR *name, DWORD name_room, DWORD *serial, DWORD *longest, DWORD *flags, WCHAR *system, DWORD system_room)
{
    char a[MAX_PATH] = {}, b[MAX_PATH] = {};
    if (!GetVolumeInformationA(NARROW(root), a, sizeof a, serial, longest, flags, b, sizeof b)) return FALSE;
    if ((name && !give_wide(a, name, name_room)) || (system && !give_wide(b, system, system_room))) return fails(ERROR_MORE_DATA);
    return TRUE;
}
static BOOL own_GetDiskFreeSpaceW(const WCHAR *root, DWORD *sectors, DWORD *bytes, DWORD *unused, DWORD *total) { return GetDiskFreeSpaceA(NARROW(root), sectors, bytes, unused, total); }
static BOOL own_GetDiskFreeSpaceExA(const char *, uint64_t *mine, uint64_t *total, uint64_t *all_free) // every folder is on the Mac's disk
{
    struct statvfs disk;
    if (statvfs(".", &disk)) return fails(ERROR_PATH_NOT_FOUND);
    if (mine) *mine = static_cast<uint64_t>(disk.f_bavail) * disk.f_frsize;
    if (total) *total = static_cast<uint64_t>(disk.f_blocks) * disk.f_frsize;
    if (all_free) *all_free = static_cast<uint64_t>(disk.f_bfree) * disk.f_frsize;
    return TRUE;
}
static BOOL own_GetDiskFreeSpaceExW(const WCHAR *, uint64_t *mine, uint64_t *total, uint64_t *all_free) { return own_GetDiskFreeSpaceExA(nullptr, mine, total, all_free); }
static DWORD own_GetLogicalDriveStringsW(DWORD room, WCHAR *out)
{
    char text[128];
    const DWORD size = GetLogicalDriveStringsA(sizeof text, text);
    if (size >= sizeof text || size + 1 > room) return size + 1;
    for (DWORD i = 0; i <= size; ++i) out[i] = static_cast<WCHAR>(text[i]);
    return size;
}
static int wide_time(int (*narrow)(LCID, DWORD, const SYSTEMTIME *, LPCSTR, LPSTR, int), LCID locale, DWORD flags, const SYSTEMTIME *time, const WCHAR *format, WCHAR *out, int room)
{
    char text[256];
    const int size = narrow(locale, flags, time, NARROW(format), text, sizeof text);
    if (!size || !room) return size;
    return give_wide(text, out, static_cast<size_t>(room)) ? size : fails(ERROR_INSUFFICIENT_BUFFER);
}
static int own_GetDateFormatEx(const WCHAR *, DWORD flags, const SYSTEMTIME *time, const WCHAR *format, WCHAR *out, int room, const WCHAR *) { return wide_time(GetDateFormatA, 0x409, flags, time, format, out, room); }
static int own_GetTimeFormatEx(const WCHAR *, DWORD flags, const SYSTEMTIME *time, const WCHAR *format, WCHAR *out, int room) { return wide_time(GetTimeFormatA, 0x409, flags, time, format, out, room); }
static WCHAR *own_lstrcpynW(WCHAR *out, const WCHAR *from, int room)
{
    if (!out || !from || room <= 0) return out;
    int i = 0;
    for (; i < room - 1 && from[i]; ++i) out[i] = from[i];
    return out[i] = 0, out;
}
// A text to change, or one letter where a pointer goes.
static WCHAR *change_letters(WCHAR *text, DWORD how)
{
    if (reinterpret_cast<uint64_t>(text) >> 16) {
        for (WCHAR *at = text; *at; ++at) LCMapStringW(0x409, how, at, 1, at, 1);
        return text;
    }
    WCHAR letter = static_cast<WCHAR>(reinterpret_cast<uint64_t>(text));
    LCMapStringW(0x409, how, &letter, 1, &letter, 1);
    return reinterpret_cast<WCHAR *>(static_cast<uint64_t>(letter));
}
static WCHAR *own_CharUpperW(WCHAR *text) { return change_letters(text, LCMAP_UPPERCASE); }
static WCHAR *own_CharLowerW(WCHAR *text) { return change_letters(text, LCMAP_LOWERCASE); }
static DWORD own_CharUpperBuffW(WCHAR *text, DWORD count) { return LCMapStringW(0x409, LCMAP_UPPERCASE, text, static_cast<int>(count), text, static_cast<int>(count)), count; }
static DWORD own_CharLowerBuffW(WCHAR *text, DWORD count) { return LCMapStringW(0x409, LCMAP_LOWERCASE, text, static_cast<int>(count), text, static_cast<int>(count)), count; }
static WCHAR *own_CharNextW(const WCHAR *text) { return const_cast<WCHAR *>(text + (*text != 0)); }
static WCHAR *own_CharPrevW(const WCHAR *start, const WCHAR *text) { return const_cast<WCHAR *>(text > start ? text - 1 : start); }

static BOOL own_CryptAcquireContextW(HCRYPTPROV *out, const WCHAR *container, const WCHAR *name, DWORD type, DWORD flags) { return CryptAcquireContextA(out, NARROW(container), NARROW(name), type, flags); }
static int own_LCIDToLocaleName(LCID, WCHAR *out, int room, DWORD) { return !room || give_wide("en-US", out, static_cast<size_t>(room)) ? 6 : fails(ERROR_INSUFFICIENT_BUFFER); }
static BOOL own_GetConsoleScreenBufferInfo(HANDLE, void *) { return fails(ERROR_INVALID_HANDLE); } // no console
static BOOL own_SetConsoleTextAttribute(HANDLE, WORD) { return fails(ERROR_INVALID_HANDLE); }

static DWORD own_GetFileVersionInfoSizeW(const WCHAR *file, DWORD *handle) { return GetFileVersionInfoSizeA(NARROW(file), handle); }
static BOOL own_GetFileVersionInfoW(const WCHAR *file, DWORD handle, DWORD size, void *data) { return GetFileVersionInfoA(NARROW(file), handle, size, data); }
static BOOL own_VerQueryValueW(const void *data, const WCHAR *path, void **value, UINT *size)
{
    if (!VerQueryValueA(data, NARROW(path), value, size)) return FALSE;
    // The kit puts a text for narrow programs at the same place of the second half. The one in the first is wide.
    const auto base = static_cast<const char *>(data);
    const WORD first = *static_cast<const WORD *>(data);
    if (static_cast<const char *>(*value) >= base + first) *value = static_cast<char *>(*value) - first;
    return TRUE;
}

// -- The computer and who uses it --------------------------------------------------------------------------------------------

static BOOL own_GetUserNameA(char *out, DWORD *room)
{
    const char *name = getlogin();
    if (!name) name = "Player";
    const DWORD size = static_cast<DWORD>(std::strlen(name) + 1);
    if (!out || *room < size) return *room = size, fails(ERROR_INSUFFICIENT_BUFFER);
    return std::memcpy(out, name, size), *room = size, TRUE;
}
static BOOL widened(BOOL (*narrow)(char *, DWORD *), WCHAR *out, DWORD *room, bool with_end)
{
    char text[256];
    DWORD size = sizeof text;
    if (!narrow(text, &size)) return FALSE;
    size = static_cast<DWORD>(std::strlen(text));
    if (!give_wide(text, out, *room)) return *room = size + 1, fails(ERROR_INSUFFICIENT_BUFFER);
    return *room = size + with_end, TRUE;
}
static BOOL own_GetUserNameW(WCHAR *out, DWORD *room) { return widened(own_GetUserNameA, out, room, true); }
static BOOL own_GetComputerNameW(WCHAR *out, DWORD *room) { return widened(GetComputerNameA, out, room, false); }
static BOOL own_GetComputerNameExW(int, WCHAR *out, DWORD *room) { return widened(GetComputerNameA, out, room, false); }

// One entry for each core, as GetSystemInfo counts them.
struct Processor { uint64_t mask; DWORD relation, more; uint64_t details[2]; };
static BOOL own_GetLogicalProcessorInformation(Processor *out, DWORD *size)
{
    SYSTEM_INFO system;
    GetSystemInfo(&system);
    const DWORD count = std::min<DWORD>(system.dwNumberOfProcessors, 64), needed = count * static_cast<DWORD>(sizeof *out);
    if (std::exchange(*size, needed) < needed || !out) return fails(ERROR_INSUFFICIENT_BUFFER);
    for (DWORD i = 0; i < count; ++i) out[i] = {1ull << i, 0, 0, {}}; // RelationProcessorCore
    return TRUE;
}
struct Core { DWORD relation, size; BYTE flags, kind, none[20]; WORD groups; uint64_t mask; WORD group, more[3]; };
static_assert(sizeof(Core) == 48, "SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX of a core with one group");
static BOOL own_GetLogicalProcessorInformationEx(DWORD relation, Core *out, DWORD *size)
{
    if (relation != 0 && relation != 0xffff) return fails(ERROR_NOT_SUPPORTED);
    SYSTEM_INFO system;
    GetSystemInfo(&system);
    const DWORD count = std::min<DWORD>(system.dwNumberOfProcessors, 64), needed = count * static_cast<DWORD>(sizeof *out);
    if (std::exchange(*size, needed) < needed || !out) return fails(ERROR_INSUFFICIENT_BUFFER);
    for (DWORD i = 0; i < count; ++i) out[i] = {0, sizeof *out, 0, 0, {}, 1, 1ull << i, 0, {}};
    return TRUE;
}
static DWORD own_GetActiveProcessorCount(WORD)
{
    SYSTEM_INFO system;
    GetSystemInfo(&system);
    return system.dwNumberOfProcessors;
}
static WORD own_GetActiveProcessorGroupCount() { return 1; }

struct MemoryCounters { DWORD size, faults; uint64_t most, now, quotas[4], paged, most_paged, own; };
static BOOL own_K32GetProcessMemoryInfo(HANDLE, MemoryCounters *out, DWORD size)
{
    task_vm_info_data_t info = {};
    mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
    if (size < 72 || task_info(mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>(&info), &count)) return fails(ERROR_INSUFFICIENT_BUFFER);
    MemoryCounters all = {std::min<DWORD>(size, sizeof all), 0, info.resident_size_peak, info.resident_size, {}, info.phys_footprint, info.phys_footprint, info.phys_footprint};
    return std::memcpy(out, &all, all.size), TRUE;
}

static BOOL own_SetDllDirectoryA(const char *) { return TRUE; } // DLLs are part of the program already
static BOOL own_SetDllDirectoryW(const WCHAR *) { return TRUE; }
static BOOL own_SetDefaultDllDirectories(DWORD) { return TRUE; }
static BOOL own_SetSearchPathMode(DWORD) { return TRUE; }
static UINT own_SetHandleCount(UINT count) { return count; }
static BOOL own_SetHandleInformation(HANDLE, DWORD, DWORD) { return TRUE; }
static BOOL own_SetThreadStackGuarantee(ULONG *size) { return *size = 0, TRUE; }
static BOOL own_SetThreadPriorityBoost(HANDLE, BOOL) { return TRUE; }
static BOOL own_SetProcessPriorityBoost(HANDLE, BOOL) { return TRUE; }
static BOOL own_GetThreadPriorityBoost(HANDLE, BOOL *off) { return off ? *off = FALSE, TRUE : FALSE; }
static BOOL own_GetProcessPriorityBoost(HANDLE, BOOL *off) { return *off = FALSE, TRUE; }
static BOOL own_FlushViewOfFile(const void *, size_t) { return TRUE; } // the file and its view are one memory
static void own_FlushProcessWriteBuffers() { std::atomic_thread_fence(std::memory_order_seq_cst); }
static BOOL own_Wow64DisableWow64FsRedirection(void **) { return fails(1 /* ERROR_INVALID_FUNCTION */); } // not a 32-bit program
static BOOL own_Wow64RevertWow64FsRedirection(void *) { return fails(1); }

// -- The registry's sizes ------------------------------------------------------------------------------------------------------

static LONG own_RegQueryInfoKeyW(HKEY key, WCHAR *, DWORD *, DWORD *, DWORD *keys, DWORD *longest_key, DWORD *longest_class, DWORD *values, DWORD *longest_name, DWORD *longest_value,
                                 DWORD *security, FILETIME *written)
{
    static WCHAR name[16384]; // used in the program's turn only
    DWORD counts[2] = {}, longest[2] = {}, most = 0;
    for (DWORD size = 256;; size = 256) {
        const LONG error = RegEnumKeyExW(key, counts[0], name, &size, nullptr, nullptr, nullptr, nullptr);
        if (error == ERROR_NO_MORE_ITEMS) break;
        if (error) return error;
        ++counts[0], longest[0] = std::max(longest[0], size);
    }
    for (DWORD size = 16384, bytes = 0;; size = 16384, bytes = 0) {
        if (RegEnumValueW(key, counts[1], name, &size, nullptr, nullptr, nullptr, &bytes)) break;
        ++counts[1], longest[1] = std::max(longest[1], size), most = std::max(most, bytes);
    }
    const std::pair<DWORD *, DWORD> all[] = {{keys, counts[0]}, {longest_key, longest[0]}, {longest_class, 0}, {values, counts[1]}, {longest_name, longest[1]}, {longest_value, most}, {security, 0}};
    for (auto [out, value] : all) if (out) *out = value;
    if (written) GetSystemTimeAsFileTime(written);
    return ERROR_SUCCESS;
}

// -- Random numbers and events for Windows' own log, which nobody reads ------------------------------------------------------------

static BYTE own_SystemFunction036(void *out, ULONG size) { return arc4random_buf(out, size), 1; } // RtlGenRandom
static BOOL own_ProcessPrng(void *out, size_t size) { return arc4random_buf(out, size), TRUE; }
static LONG own_BCryptGenRandom(void *, BYTE *out, ULONG size, ULONG) { return arc4random_buf(out, size), 0; }
static ULONG own_EventRegister(const GUID *, void *, void *, uint64_t *handle) { return *handle = 0, 0; }
static ULONG own_EventUnregister(uint64_t) { return 0; }
static ULONG own_EventSetInformation(uint64_t, int, void *, ULONG) { return 0; }
static ULONG own_EventWrite(uint64_t, const void *, ULONG, void *) { return 0; }
static ULONG own_EventWriteTransfer(uint64_t, const void *, const GUID *, const GUID *, ULONG, void *) { return 0; }
static BYTE own_EventEnabled(uint64_t, const void *) { return 0; }
static BYTE own_EventProviderEnabled(uint64_t, BYTE, uint64_t) { return 0; }

#define SAME64(name, other) {name, automatic64<&other>, reinterpret_cast<const void *>(&other)}
BRIDGE_TABLE64(guest_more64) {
    OWN64(waveOutOpen), OWN64(waveOutClose), OWN64(waveInClose), OWN64(waveInOpen), OWN64(QueueUserWorkItem), OWN64(CreateThreadpoolWork), OWN64(SubmitThreadpoolWork), OWN64(WaitForThreadpoolWorkCallbacks),
    OWN64(CloseThreadpoolWork), OWN64(TrySubmitThreadpoolCallback), OWN64(RegisterWaitForSingleObject), OWN64(UnregisterWait), OWN64(UnregisterWaitEx), OWN64(CreateTimerQueue), OWN64(CreateTimerQueueTimer), OWN64(DeleteTimerQueueTimer),
    OWN64(DeleteTimerQueue), OWN64(CreateFileMappingW), CALL64(OpenFileMappingA), OWN64(OpenFileMappingW), OWN64(MapViewOfFileEx), OWN64(CreateMutexW), OWN64(OpenMutexW), OWN64(GetVolumeInformationW), OWN64(GetDiskFreeSpaceW),
    OWN64(GetDiskFreeSpaceExA), OWN64(GetDiskFreeSpaceExW), OWN64(GetLogicalDriveStringsW), OWN64(GetDateFormatEx),
    OWN64(GetTimeFormatEx), OWN64(lstrcpynW), OWN64(CharUpperW), OWN64(CharLowerW), OWN64(CharUpperBuffW), OWN64(CharLowerBuffW), OWN64(CharNextW), OWN64(CharPrevW),
    OWN64(CryptAcquireContextW), OWN64(LCIDToLocaleName), OWN64(GetConsoleScreenBufferInfo), OWN64(SetConsoleTextAttribute),
    OWN64(GetFileVersionInfoSizeW), OWN64(GetFileVersionInfoW), OWN64(VerQueryValueW), OWN64(GetUserNameA), OWN64(GetUserNameW), OWN64(GetComputerNameW),
    OWN64(GetComputerNameExW), OWN64(GetLogicalProcessorInformation), OWN64(GetLogicalProcessorInformationEx),
    OWN64(GetActiveProcessorCount), OWN64(GetActiveProcessorGroupCount), OWN64(K32GetProcessMemoryInfo), SAME64("GetProcessMemoryInfo", own_K32GetProcessMemoryInfo),
    OWN64(SetDllDirectoryA), OWN64(SetDllDirectoryW), OWN64(SetDefaultDllDirectories), OWN64(SetSearchPathMode), OWN64(SetHandleCount), OWN64(SetHandleInformation), OWN64(SetThreadStackGuarantee),
    OWN64(SetThreadPriorityBoost), OWN64(GetThreadPriorityBoost), OWN64(SetProcessPriorityBoost), OWN64(GetProcessPriorityBoost), OWN64(FlushViewOfFile), OWN64(FlushProcessWriteBuffers), OWN64(Wow64DisableWow64FsRedirection), OWN64(Wow64RevertWow64FsRedirection),
    OWN64(RegQueryInfoKeyW), OWN64(SystemFunction036), OWN64(ProcessPrng), OWN64(BCryptGenRandom),
    OWN64(EventRegister), OWN64(EventUnregister), OWN64(EventSetInformation), OWN64(EventWrite), OWN64(EventWriteTransfer), OWN64(EventEnabled),
    OWN64(EventProviderEnabled), {nullptr, nullptr, nullptr},
};
