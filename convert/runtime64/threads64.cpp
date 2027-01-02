// The threads of a 64-bit program, one at a time as in threads.cpp, with the calls that start them and make them wait.
#include "threads64.h"
#include "turns64.h"
#include "flow64.h"

#include <process.h>

#include <cstdio>
#include <cstdlib>

#define guest_cpu guest_cpu64
#define guest_stop guest_stop64
#define guest_slice guest_slice64
#define guest_look guest_look64
#define guest_pause guest_pause64
#define guest_each_thread guest_each_thread64
using Machine = Cpu64;
using Word = uint64_t;
#include "turns.h"

static uint32_t caller_of(const Cpu64 &cpu)
{
    uint64_t from = cpu.rsp ? M64(cpu.rsp) : 0;
    int module = guest_module_at64(from);
    return static_cast<uint32_t>(module < 0 ? 0 : from - guest_base64(static_cast<size_t>(module)));
}
static uint64_t new_stack(uint64_t size)
{
    auto stack = static_cast<char *>(guest_reserve64(size + STACK_SPARE64));
    if (!stack) return 0;
    mprotect(stack, STACK_SPARE64, PROT_NONE);
    return reinterpret_cast<uint64_t>(stack + STACK_SPARE64);
}

static void machine_ends(Cpu64 *cpu)
{
    stack_forgotten(cpu);
    if (cpu->teb) guest_end_cpu64(cpu);
}

// See threads.cpp: the same place asking again and again, with nothing between, waits for the time to come.
void guest_asked64(unsigned times, unsigned nanoseconds_each)
{
    static struct { uint64_t from, rsp, rbp, rbx, rsi, rdi, more[4]; } last;
    static unsigned count, enough;
    static uint64_t since;
    if (kit_clock_is_virtual()) return;
    const Cpu64 *c = guest_cpu64();
    decltype(last) here = {M64(c->rsp), c->rsp, c->rbp, c->rbx, c->rsi, c->rdi, {c->r12, c->r13, c->r14, c->r15}};
    if (std::memcmp(&here, &last, sizeof here)) last = here, count = 0, enough = times, since = kit_ticks_ns();
    if (++count < enough) return;
    if (kit_ticks_ns() - since < static_cast<uint64_t>(enough) * nanoseconds_each) {
        if (!let_others_run()) rest();
        enough = times / 8;
    } else enough = times;
    count = 0, since = kit_ticks_ns();
}
template <class R, R (WINAPI *Read)()> static R read_clock()
{
    guest_asked64(256, 200);
    return Read();
}
extern "C" uint64_t guest_ticks64() { return processor_ticks(__builtin_return_address(0)); }
static BOOL own_QueryPerformanceCounter(LARGE_INTEGER *out)
{
    guest_asked64(256, 200);
    return QueryPerformanceCounter(out);
}

// Everywhere the program can keep a reference, for a garbage collector in this process: the registers and the stack of each thread.
void guest_each_stack64(void (*found)(void *from, void *to))
{
    for (const StackPlace &place : stack_places) {
        Cpu64 *c = place.cpu;
        if (reinterpret_cast<uint64_t>(c) < 2) continue;
        found(c, c + 1);
        const uint64_t at = c->rsp & ~15ull;
        if (at > place.bottom && at < place.top) found(reinterpret_cast<void *>(at), reinterpret_cast<void *>(place.top));
    }
}
static void stack_known(Fiber *f) { stack_known(&f->cpu, M64(f->cpu.teb + 0x10), M64(f->cpu.teb + 8)); }

// -- Threads --------------------------------------------------------------------

static void end_own_values(Fiber *f);
GUEST_NORETURN static void end_thread(uint32_t code)
{
    current->code = code;
    end_own_values(current->fiber);
    guest_thread_notifications64(false);
    for (const Thread *t : threads) {
        if (t == current || t->finished || t->helper) continue;
        thread_windows_end(current->id);
        break;
    }
    current->finished = true;
    if (current->handle) SetEvent(current->handle);
    bool any = false;
    for (Thread *t : threads) any |= !t->finished && !t->helper;
    if (!any) {
        std::fflush(nullptr);
        last_words(static_cast<int>(code));
        ExitProcess(static_cast<UINT>(code));
    }
    schedule();
    guest_stop64("a finished thread ran again");
}
static void thread_begins()
{
    if (!own_threads) SWITCH_END(nullptr); // a thread of the Mac's own begins here without a switch
    SetLastError(0);
    end_thread(current->run());
}

static Thread *make_thread(uint64_t stack_size, std::function<uint32_t()> run, bool helper = false)
{
    if (!main_thread.id) main_thread.id = 0x104;
    auto t = new Thread;
    t->id = next_thread_id += 4;
    t->helper = helper;
    t->place = wait_place_for(t->id, helper);
    t->run = std::move(run);
    t->fiber = make_fiber(stack_size, own_threads ? nullptr : thread_begins);
    guest_start_cpu64(&t->fiber->cpu, t->fiber->stack, t->fiber->stack_size, t->id);
    if (own_threads) stack_known(t->fiber), start_mac_thread(t, thread_begins);
    threads.push_back(t);
    kit_other_threads = others_run;
    return t;
}

bool guest_turns64;
void guest_use_own_threads64()
{
    use_own_threads();
    guest_turns64 = true;
    stack_known(&main_fiber);
}
// A call into the program, from wherever it comes. False: this thread is there already.
bool guest_come_in64()
{
    if (Thread *t = mine.t) return t->where != Thread::HERE && (take_turn(t), true);
    Thread *t = foreign_thread();
    take_turn(t);
    settle_foreign();
    const auto made = std::unique_ptr<Fiber>(make_fiber(guest_stack_size64, nullptr));
    t->fiber->stack = made->stack, t->fiber->stack_size = made->stack_size;
    guest_start_cpu64(&t->fiber->cpu, t->fiber->stack, t->fiber->stack_size, t->id);
    stack_known(t->fiber);
    kit_other_threads = others_run;
    guest_thread_notifications64(true);
    return true;
}
void guest_go_out64() { if (guest_turns64) go_away(); }
void guest_hold_turns64(bool held, const std::function<void()> &change) { hold_turns(held, change); }
void guest_come_back64() { if (guest_turns64) take_turn(mine.t); }
static void free_foreign(Thread *t)
{
    thread_windows_end(t->id);
    t->finished = t->gone = true; // the next change of threads takes it away
}
void guest_helper(std::function<uint32_t()> run) { make_thread(0, std::move(run), true); }
void guest_thread_begins() { guest_thread_notifications64(true); }

static Thread *thread_of(HANDLE handle)
{
    if (handle == GetCurrentThread() || handle == reinterpret_cast<HANDLE>(-2ll)) return current;
    auto found = by_handle.find(handle);
    return found == by_handle.end() ? nullptr : found->second;
}
static void show_suspended(Thread *t) { if (t && t->place) t->place->suspended = t->suspended > 0; }

static HANDLE start_thread(uint64_t stack_size, uint64_t start, uint64_t parameter, bool suspended, DWORD *id)
{
    if (!stack_size) stack_size = guest_stack_size64;
    Thread *t = make_thread(std::min<uint64_t>(stack_size, 64 << 20), [start, parameter] {
        guest_thread_notifications64(true);
        return static_cast<uint32_t>(guest_callback64(start, &parameter, 1).whole);
    });
    t->suspended = suspended;
    show_suspended(t);
    HANDLE theirs = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    DuplicateHandle(GetCurrentProcess(), theirs, GetCurrentProcess(), &t->handle, 0, FALSE, DUPLICATE_SAME_ACCESS); // ours outlives CloseHandle
    by_handle[theirs] = t;
    if (id) *id = t->id;
    if (!suspended) soon(guest_cpu64());
    return theirs;
}
static HANDLE own_CreateThread(void *, uint64_t stack_size, uint64_t start, uint64_t parameter, DWORD flags, DWORD *id)
    { return start_thread(stack_size, start, parameter, flags & CREATE_SUSPENDED, id); }
static HANDLE own__beginthreadex(void *, unsigned stack_size, uint64_t start, uint64_t parameter, unsigned flags, DWORD *id)
    { return start_thread(stack_size, start, parameter, flags & CREATE_SUSPENDED, id); }
static HANDLE own__beginthread(uint64_t start, unsigned stack_size, uint64_t parameter) { return start_thread(stack_size, start, parameter, false, nullptr); }
static void own_ExitThread(DWORD code) { end_thread(code); }
static void own__endthread() { end_thread(0); }
static void own_FreeLibraryAndExitThread(uint64_t module, DWORD code)
{
    if (const int number = guest_module_at64(module); number > 0) guest_unload_module64(static_cast<size_t>(number));
    end_thread(code);
}
static BOOL own_TerminateThread(HANDLE handle, DWORD code)
{
    Thread *t = thread_of(handle);
    if (t == current) end_thread(code);
    if (t && !t->finished) {
        t->finished = true, t->code = code;
        thread_windows_end(t->id);
        if (t->handle) SetEvent(t->handle);
    }
    return t != nullptr;
}
static BOOL own_GetExitCodeThread(HANDLE handle, DWORD *code)
{
    Thread *t = thread_of(handle);
    if (t) *code = t->code;
    else SetLastError(ERROR_INVALID_HANDLE);
    return t != nullptr;
}
static DWORD own_ResumeThread(HANDLE handle)
{
    Thread *t = thread_of(handle);
    if (!t) return ResumeThread(handle); // of another program, or none
    auto before = static_cast<DWORD>(t->suspended);
    if (t->suspended && !--t->suspended) soon(guest_cpu64());
    show_suspended(t);
    return before;
}
static DWORD own_SuspendThread(HANDLE handle)
{
    Thread *t = thread_of(handle);
    if (!t) return ~0u;
    auto before = static_cast<DWORD>(t->suspended++);
    show_suspended(t);
    if (t == current) schedule();
    return before;
}
static BOOL own_SetThreadPriority(HANDLE handle, int priority) // remembered only: every thread gets its turn
{
    Thread *t = thread_of(handle);
    if (t) t->priority = priority;
    return t != nullptr;
}
static int own_GetThreadPriority(HANDLE handle)
{
    Thread *t = thread_of(handle);
    return t ? t->priority : 0x7fffffff;
}
static DWORD own_GetThreadId(HANDLE handle)
{
    Thread *t = thread_of(handle);
    return t ? (t->id ? t->id : GetCurrentThreadId()) : 0;
}
static uint64_t own_SetThreadAffinityMask(HANDLE handle, uint64_t) { return thread_of(handle) != nullptr; } // it sees one processor
extern "C" char *kit_narrow(const WCHAR *text, int count);
extern "C" void kit_narrow_free(char *text);
static HRESULT own_SetThreadDescription(HANDLE handle, const WCHAR *name)
{
    if (Thread *t = thread_of(handle); t && name) {
        char *plain = kit_narrow(name, -1);
        wait_place_named(t->place, plain), kit_narrow_free(plain);
        t->name.assign(reinterpret_cast<const char16_t *>(name));
    }
    return S_OK;
}
static HRESULT own_GetThreadDescription(HANDLE handle, WCHAR **out) // LocalFree gives the text back
{
    const Thread *t = thread_of(handle);
    if (!t || !out) return E_INVALIDARG;
    *out = static_cast<WCHAR *>(LocalAlloc(0, (t->name.size() + 1) * 2));
    return std::memcpy(*out, t->name.c_str(), (t->name.size() + 1) * 2), S_OK;
}
static HANDLE own_OpenThread(DWORD, BOOL, DWORD id) { return open_thread(id); }
static BOOL own_DuplicateHandle(HANDLE process, HANDLE from, HANDLE to_process, HANDLE *to, DWORD access, BOOL inherit, DWORD options)
{
    Thread *t = thread_of(from);
    const bool itself = t && by_handle.find(from) == by_handle.end(); // GetCurrentThread
    if (itself && !t->handle) t->handle = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    BOOL done = DuplicateHandle(process, itself ? t->handle : from, to_process, to, access, inherit, options);
    if (t && done && to) by_handle[*to] = t;
    return done;
}

// -- Waiting ----------------------------------------------------------------------

// The program may close a handle while another of its threads waits for it.
struct KeptHandles {
    std::vector<HANDLE> all, copies;
    explicit KeptHandles(DWORD count, const HANDLE *from) : all(from, from + count)
    {
        for (HANDLE &object : all) {
            HANDLE copy = nullptr;
            if (Thread *t = object == GetCurrentThread() ? current : nullptr; t && t->handle) object = t->handle;
            if (!object || !DuplicateHandle(GetCurrentProcess(), object, GetCurrentProcess(), &copy, 0, FALSE, DUPLICATE_SAME_ACCESS)) continue;
            copies.push_back(copy);
            object = copy;
        }
    }
    ~KeptHandles() { for (HANDLE copy : copies) CloseHandle(copy); }
};
bool thread_calls_run()
{
    if (!is_called(current)) return false;
    for (const Thread::Call &call : std::exchange(current->calls, {}))
        if (call.function && (!call.still || call.still(true))) guest_callback64(call.function, call.arguments.data(), call.arguments.size());
    return true;
}
static uint64_t number(const void *place) { return reinterpret_cast<uint64_t>(place); } // for the report of a freeze
static DWORD wait_for(DWORD count, const HANDLE *handles, BOOL all, DWORD milliseconds, BOOL alertable)
{
    if (!count) return WAIT_FAILED;
    Thread *self = current;
    if (alertable && thread_calls_run()) return WAIT_IO_COMPLETION;
    KeptHandles kept(count, handles);
    DWORD result = WAIT_TIMEOUT;
    const uint64_t first = number(handles[0]);
    Wait words = count == 1 ? Wait{nullptr, first, 0, handles[0]}
                            : Wait{all ? "all of %u objects, the first of them 0x%x" : "one of %u objects, the first of them 0x%x", count, first};
    guest_wait([&] {
        if (alertable && is_called(self)) return result = WAIT_IO_COMPLETION, true;
        return (result = count == 1 ? WaitForSingleObject(kept.all[0], 0) : WaitForMultipleObjects(count, kept.all.data(), all, 0)) != WAIT_TIMEOUT;
    }, milliseconds, words);
    if (result == WAIT_IO_COMPLETION) thread_calls_run();
    return result;
}
static DWORD own_WaitForSingleObject(HANDLE handle, DWORD milliseconds) { return wait_for(1, &handle, FALSE, milliseconds, FALSE); }
static DWORD own_WaitForSingleObjectEx(HANDLE handle, DWORD milliseconds, BOOL alertable) { return wait_for(1, &handle, FALSE, milliseconds, alertable); }
static DWORD own_WaitForMultipleObjects(DWORD count, const HANDLE *handles, BOOL all, DWORD milliseconds) { return wait_for(count, handles, all, milliseconds, FALSE); }
static DWORD own_WaitForMultipleObjectsEx(DWORD count, const HANDLE *handles, BOOL all, DWORD milliseconds, BOOL alertable) { return wait_for(count, handles, all, milliseconds, alertable); }
static DWORD wait_or_message(DWORD count, const HANDLE *handles, bool all, DWORD milliseconds, bool alertable)
{
    if (alertable && thread_calls_run()) return WAIT_IO_COMPLETION;
    KeptHandles kept(count, handles);
    uint64_t end = milliseconds == INFINITE ? NEVER : kit_ticks() + milliseconds;
    MSG message;
    for (;;) {
        DWORD result = count ? WaitForMultipleObjects(count, kept.all.data(), all, 0) : WAIT_TIMEOUT;
        if (result != WAIT_TIMEOUT) return result;
        if (PeekMessageA(&message, nullptr, 0, 0, PM_NOREMOVE)) return WAIT_OBJECT_0 + count;
        if (kit_ticks() >= end) return WAIT_TIMEOUT;
        guest_wait([] { return false; }, 1, {"a message, or one of %u objects", count});
        if (alertable && thread_calls_run()) return WAIT_IO_COMPLETION;
    }
}
static DWORD own_MsgWaitForMultipleObjects(DWORD count, const HANDLE *handles, BOOL all, DWORD milliseconds, DWORD) { return wait_or_message(count, handles, all, milliseconds, false); }
static DWORD own_MsgWaitForMultipleObjectsEx(DWORD count, const HANDLE *handles, DWORD milliseconds, DWORD, DWORD flags) // flags: 1 for all of them, 2 for calls to this thread too
    { return wait_or_message(count, handles, flags & 1, milliseconds, flags & 2); }
static BOOL own_WaitMessage() { return wait_or_message(0, nullptr, false, INFINITE, false) != WAIT_FAILED; }
static void own_Sleep(DWORD milliseconds)
{
    if (milliseconds) guest_wait([] { return false; }, milliseconds, {"its sleep to end"});
    else if (!let_others_run()) {
        guest_asked64(32, 1000);
        if (threads.size() < 2) Sleep(0);
    }
}
static DWORD own_SleepEx(DWORD milliseconds, BOOL alertable)
{
    if (!alertable) return own_Sleep(milliseconds), 0;
    if (!is_called(current)) {
        if (milliseconds) guest_wait(thread_is_called(), milliseconds, {"its sleep to end, or a call from another thread"});
        else let_others_run();
    }
    return thread_calls_run() ? WAIT_IO_COMPLETION : 0;
}
static DWORD own_QueueUserAPC(uint64_t function, HANDLE thread, uint64_t data)
{
    Thread *t = thread_of(thread);
    if (!t || t->finished) return SetLastError(ERROR_INVALID_HANDLE), 0;
    t->calls.push_back({function, {data}});
    return 1;
}
static BOOL own_SwitchToThread()
{
    if (let_others_run()) return TRUE;
    guest_asked64(32, 1000);
    return FALSE;
}
static DWORD own_SignalObjectAndWait(HANDLE signal, HANDLE wait, DWORD milliseconds, BOOL alertable)
{
    if (!SetEvent(signal) && !ReleaseSemaphore(signal, 1, nullptr) && !ReleaseMutex(signal)) return WAIT_FAILED;
    return wait_for(1, &wait, FALSE, milliseconds, alertable);
}

// -- Locks, in the program's own memory ---------------------------------------------

static void lock_start(CRITICAL_SECTION *s, DWORD spins = 0)
{
    std::memset(static_cast<void *>(s), 0, sizeof *s);
    s->LockCount = -1, s->SpinCount = spins;
}
static void own_InitializeCriticalSection(CRITICAL_SECTION *s) { lock_start(s); }
static BOOL own_InitializeCriticalSectionAndSpinCount(CRITICAL_SECTION *s, DWORD spins) { return lock_start(s, spins), TRUE; }
static BOOL own_InitializeCriticalSectionEx(CRITICAL_SECTION *s, DWORD spins, DWORD) { return lock_start(s, spins), TRUE; }
static DWORD own_SetCriticalSectionSpinCount(CRITICAL_SECTION *s, DWORD spins)
{
    auto before = static_cast<DWORD>(s->SpinCount);
    s->SpinCount = spins;
    return before;
}
static void own_DeleteCriticalSection(CRITICAL_SECTION *s) { lock_start(s); }
static HANDLE own_thread_number() { return reinterpret_cast<HANDLE>(static_cast<uint64_t>(GetCurrentThreadId())); }
static std::map<uint64_t, int> lock_waiting;
static void own_EnterCriticalSection(CRITICAL_SECTION *s)
{
    if (s->RecursionCount && s->OwningThread != own_thread_number()) {
        ++lock_waiting[number(s)];
        guest_wait([s] { return !s->RecursionCount; }, INFINITE,
                   {"the lock at 0x%x, which thread 0x%x holds", number(s), number(s->OwningThread)});
        if (--lock_waiting[number(s)] == 0) lock_waiting.erase(number(s));
    }
    s->OwningThread = own_thread_number();
    ++s->RecursionCount, ++s->LockCount;
}
static void own_LeaveCriticalSection(CRITICAL_SECTION *s)
{
    if (!s->RecursionCount) return;
    --s->LockCount;
    if (!--s->RecursionCount) {
        s->OwningThread = nullptr;
        if (lock_waiting.find(number(s)) != lock_waiting.end()) schedule(); /* let a waiter take it before this thread asks again */
    }
}
static BOOL own_TryEnterCriticalSection(CRITICAL_SECTION *s)
{
    if (s->RecursionCount && s->OwningThread != own_thread_number()) return FALSE;
    return own_EnterCriticalSection(s), TRUE;
}

// The small locks: 1 is held alone, others count readers in steps of 16.
static void share_take(uint64_t *lock, bool alone)
{
    guest_wait([=] { return alone ? !*lock : *lock != 1; }, INFINITE, {"the lock at 0x%x", number(lock)});
    *lock = alone ? 1 : *lock + 16;
}
static void share_leave(uint64_t *lock, bool alone) { *lock = alone ? 0 : *lock - 16; }
static void own_InitializeSRWLock(uint64_t *lock) { *lock = 0; }
static void own_AcquireSRWLockExclusive(uint64_t *lock) { share_take(lock, true); }
static void own_AcquireSRWLockShared(uint64_t *lock) { share_take(lock, false); }
static void own_ReleaseSRWLockExclusive(uint64_t *lock) { share_leave(lock, true); }
static void own_ReleaseSRWLockShared(uint64_t *lock) { share_leave(lock, false); }
static BOOLEAN own_TryAcquireSRWLockExclusive(uint64_t *lock) { return *lock ? FALSE : (*lock = 1, TRUE); }
static BOOLEAN own_TryAcquireSRWLockShared(uint64_t *lock) { return *lock == 1 ? FALSE : (*lock += 16, TRUE); }
static void own_InitializeConditionVariable(uint64_t *variable) { *variable = 0; }
static void own_WakeConditionVariable(uint64_t *variable) { ++*variable; } // wakes all: Windows allows a wake too many
static void own_WakeAllConditionVariable(uint64_t *variable) { ++*variable; }
static BOOL condition(uint64_t *variable, DWORD milliseconds)
{
    uint64_t seen = *variable;
    bool woken = guest_wait([=] { return *variable != seen; }, milliseconds, {"the condition at 0x%x", number(variable)});
    if (!woken) SetLastError(ERROR_TIMEOUT);
    return woken;
}
static BOOL own_SleepConditionVariableCS(uint64_t *variable, CRITICAL_SECTION *s, DWORD milliseconds)
{
    own_LeaveCriticalSection(s);
    BOOL woken = condition(variable, milliseconds);
    own_EnterCriticalSection(s);
    return woken;
}
static BOOL own_SleepConditionVariableSRW(uint64_t *variable, uint64_t *lock, DWORD milliseconds, ULONG flags)
{
    bool alone = !(flags & 1);
    share_leave(lock, alone);
    BOOL woken = condition(variable, milliseconds);
    share_take(lock, alone);
    return woken;
}

// One-time starts: 0 before, 1 while it runs, 2 with the context in the other bits after.
static BOOL own_InitOnceBeginInitialize(uint64_t *once, DWORD flags, BOOL *pending, void **context)
{
    if (!(flags & 1)) guest_wait([=] { return (*once & 3) != 1; }, INFINITE, {"the start at 0x%x, which another thread is at", number(once)});
    bool done = (*once & 3) == 2;
    if (flags & 1 && !done) return SetLastError(ERROR_GEN_FAILURE), FALSE; // INIT_ONCE_CHECK_ONLY
    if (!done) *once = 1;
    *pending = !done;
    if (done && context) *context = reinterpret_cast<void *>(*once & ~3ull);
    return TRUE;
}
static BOOL own_InitOnceComplete(uint64_t *once, DWORD flags, void *context)
{
    *once = flags & 4 ? 0 : reinterpret_cast<uint64_t>(context) | 2; // INIT_ONCE_INIT_FAILED
    return TRUE;
}
static BOOL own_InitOnceExecuteOnce(uint64_t *once, uint64_t function, uint64_t parameter, void **context)
{
    BOOL pending = FALSE;
    void *own = nullptr;
    own_InitOnceBeginInitialize(once, 0, &pending, context);
    if (!pending) return TRUE;
    const uint64_t arguments[] = {reinterpret_cast<uint64_t>(once), parameter, reinterpret_cast<uint64_t>(&own)};
    BOOL done = static_cast<BOOL>(guest_callback64(function, arguments, 3).whole);
    own_InitOnceComplete(once, done ? 0 : 4, own);
    if (done && context) *context = own;
    return done;
}
static uint64_t wakes; // WakeByAddress: every waiter looks again
static BOOL own_WaitOnAddress(const void *place, const void *compare, size_t size, DWORD milliseconds)
{
    uint64_t seen = wakes;
    if (std::memcmp(place, compare, size)) return TRUE;
    bool woken = guest_wait([=] { return wakes != seen; }, milliseconds, {"the memory at 0x%x to change", number(place)});
    if (!woken) SetLastError(ERROR_TIMEOUT);
    return woken;
}
static void own_WakeByAddressAll(const void *) { ++wakes; }
static void own_WakeByAddressSingle(const void *) { ++wakes; }

// -- Storage per thread and fiber ------------------------------------------------------

// 64 places in the thread's block, where compiled code may look for itself, then more elsewhere.
enum { NEAR_SLOTS = 64, ALL_SLOTS = 1088 };
static uint64_t *slot(const Cpu64 *c, uint32_t i)
{
    if (i < NEAR_SLOTS) return reinterpret_cast<uint64_t *>(c->teb + 0x1480 + i * 8);
    if (i >= ALL_SLOTS) return nullptr;
    uint64_t &more = *reinterpret_cast<uint64_t *>(c->teb + 0x1780);
    if (!more) more = reinterpret_cast<uint64_t>(std::calloc(ALL_SLOTS - NEAR_SLOTS, 8));
    return reinterpret_cast<uint64_t *>(more) + (i - NEAR_SLOTS);
}
static std::vector<bool> slots_used(ALL_SLOTS);
static DWORD own_TlsAlloc()
{
    uint32_t i = 1;
    while (i < ALL_SLOTS && slots_used[i]) ++i;
    if (i == ALL_SLOTS) return SetLastError(ERROR_NO_MORE_ITEMS), ~0u;
    slots_used[i] = true;
    for (Thread *t : threads) if (!t->finished) *slot(&t->fiber->cpu, i) = 0;
    return i;
}
static BOOL own_TlsFree(DWORD i)
{
    if (i >= ALL_SLOTS || !slots_used[i]) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    slots_used[i] = false;
    return TRUE;
}
static uint64_t own_TlsGetValue(DWORD i)
{
    uint64_t *at = slot(guest_cpu64(), i);
    SetLastError(at ? 0 : ERROR_INVALID_PARAMETER);
    return at ? *at : 0;
}
static BOOL own_TlsSetValue(DWORD i, uint64_t value)
{
    uint64_t *at = slot(guest_cpu64(), i);
    if (!at) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    *at = value;
    return TRUE;
}

static std::vector<bool> own_used(128);
static std::vector<uint64_t> own_ends(128); // the program's functions that get a value when its thread or fiber ends, or the place is given back
static void end_own_value(Fiber *f, uint32_t i)
{
    const uint64_t value = f->own.empty() ? 0 : f->own[i];
    if (!value) return;
    f->own[i] = 0;
    if (own_ends[i]) guest_callback64(own_ends[i], &value, 1);
}
static void end_own_values(Fiber *f)
{
    for (uint32_t i = 1; i < own_used.size(); ++i) if (own_used[i]) end_own_value(f, i);
}
static bool own_place(uint32_t i)
{
    std::vector<uint64_t> &own = current->fiber->own;
    if (own.empty()) own.resize(own_used.size());
    bool there = i < own_used.size() && own_used[i];
    SetLastError(there ? 0 : ERROR_INVALID_PARAMETER);
    return there;
}
static DWORD own_FlsAlloc(uint64_t at_the_end)
{
    uint32_t i = 1;
    while (i < own_used.size() && own_used[i]) ++i;
    if (i == own_used.size()) return SetLastError(ERROR_NO_MORE_ITEMS), ~0u;
    own_used[i] = true, own_ends[i] = at_the_end;
    for (Thread *t : threads) if (!t->fiber->own.empty()) t->fiber->own[i] = 0;
    for (auto &[block, f] : fibers) if (!f->own.empty()) f->own[i] = 0;
    return i;
}
static BOOL own_FlsFree(DWORD i)
{
    if (!own_place(i)) return FALSE;
    std::vector<Fiber *> all;
    for (Thread *t : threads) if (!t->finished) all.push_back(t->fiber);
    for (auto &[block, f] : fibers) if (std::find(all.begin(), all.end(), f) == all.end()) all.push_back(f);
    for (Fiber *f : all) end_own_value(f, i);
    own_used[i] = false;
    return TRUE;
}
static uint64_t own_FlsGetValue(DWORD i) { return own_place(i) ? current->fiber->own[i] : 0; }
static BOOL own_FlsSetValue(DWORD i, uint64_t value)
{
    if (!own_place(i)) return FALSE;
    current->fiber->own[i] = value;
    return TRUE;
}

enum { FIBER_BLOCK = 0x200, ALREADY_FIBER = 1280, ALREADY_THREAD = 1281, TEB_FIBER = 0x20 };
static void end_fiber_block(Fiber *f)
{
    fibers.erase(f->block);
    std::free(reinterpret_cast<void *>(std::exchange(f->block, 0)));
}
static uint64_t fiber_block(Fiber *f, uint64_t parameter)
{
    f->block = reinterpret_cast<uint64_t>(std::calloc(1, FIBER_BLOCK));
    M64(f->block) = parameter; // GetFiberData looks here itself
    fibers[f->block] = f;
    return f->block;
}
static void fiber_begins()
{
    Fiber *f = current->fiber;
    SWITCH_END(nullptr);
    const uint64_t parameter = M64(f->block);
    end_thread(static_cast<uint32_t>(guest_callback64(f->start, &parameter, 1).whole)); // a fiber that returns ends its thread
}
static uint64_t own_ConvertThreadToFiber(uint64_t parameter)
{
    if (current->fiber->block) return SetLastError(ALREADY_FIBER), 0;
    return M64(guest_cpu64()->teb + TEB_FIBER) = fiber_block(current->fiber, parameter); // GetCurrentFiber looks here itself
}
static uint64_t own_ConvertThreadToFiberEx(uint64_t parameter, DWORD) { return own_ConvertThreadToFiber(parameter); }
static BOOL own_ConvertFiberToThread()
{
    Fiber *f = current->fiber;
    if (!f->block) return SetLastError(ALREADY_THREAD), FALSE;
    end_fiber_block(f);
    M64(guest_cpu64()->teb + TEB_FIBER) = 0;
    return TRUE;
}
static uint64_t own_CreateFiberEx(uint64_t, uint64_t stack_size, DWORD, uint64_t start, uint64_t parameter)
{
    const Cpu64 *c = guest_cpu64();
    Fiber *f = make_fiber(stack_size, fiber_begins);
    f->start = start;
    f->cpu.fcw = c->fcw, f->cpu.mxcsr = c->mxcsr, f->cpu.rsp = f->stack + f->stack_size - 0x100;
    uint64_t block = fiber_block(f, parameter);
    M64(block + 8) = f->stack + f->stack_size, M64(block + 16) = f->stack;
    return block;
}
static uint64_t own_CreateFiber(uint64_t stack_size, uint64_t start, uint64_t parameter) { return own_CreateFiberEx(0, stack_size, 0, start, parameter); }
static void raw_SwitchToFiber(Cpu64 *c)
{
    auto found = fibers.find(c->rcx);
    if (found == fibers.end()) guest_stop64("SwitchToFiber: not a fiber");
    Fiber *before = current->fiber, *next = found->second;
    finish64(c, 0);
    if (next == before) return;
    if (before->block) std::memcpy(&M64(before->block + 8), &M64(c->teb + 8), 16);
    std::memcpy(&M64(c->teb + 8), &M64(next->block + 8), 16);
    M64(c->teb + TEB_FIBER) = next->block;
    next->cpu.teb = c->teb;
    current->fiber = next;
    change_stack(before, next, false);
}
static void own_DeleteFiber(uint64_t block)
{
    auto found = fibers.find(block);
    if (found == fibers.end()) return;
    Fiber *f = found->second;
    if (f == current->fiber) end_thread(1);
    end_own_values(f);
    end_fiber_block(f);
    give_stacks_back(f);
    if (f != &main_fiber) delete f;
}
static BOOL own_IsThreadAFiber() { return current->fiber->block != 0; }

// -- Timers with a thread of their own, and messages to threads ----------------------------

static std::map<uint32_t, Thread *> timers;
static UINT own_timeSetEvent(UINT delay, UINT, uint64_t callback, uint64_t user, UINT flags)
{
    static uint32_t next = 1;
    uint32_t id = next++;
    delay = std::max<uint32_t>(delay, 1);
    timers[id] = make_thread(0, [=] {
        guest_thread_begins();
        uint64_t due = kit_ticks();
        do {
            due += delay;
            uint64_t now = kit_ticks();
            if (due > now) guest_wait([id] { return !timers.count(id); }, static_cast<uint32_t>(due - now), {"the next turn of timer 0x%x", id});
            else due = now; // it is late: skip what it missed
            if (!timers.count(id)) break;
            if (flags & TIME_CALLBACK_EVENT_SET) SetEvent(reinterpret_cast<HANDLE>(callback));
            else if (flags & TIME_CALLBACK_EVENT_PULSE) PulseEvent(reinterpret_cast<HANDLE>(callback));
            else {
                const uint64_t arguments[] = {id, 0, user, 0, 0};
                guest_callback64(callback, arguments, 5);
            }
        } while (flags & TIME_PERIODIC && timers.count(id));
        timers.erase(id);
        return 0u;
    });
    return id;
}
static MMRESULT own_timeKillEvent(UINT id) { return timers.erase(id) ? 0 : 97; }

extern "C" BOOL kit_post_thread_message(DWORD thread, UINT message, WPARAM wparam, LPARAM lparam);
static BOOL own_PostThreadMessageA(DWORD id, UINT message, WPARAM wparam, LPARAM lparam)
{
    bool found = id && id == (main_thread.id ? main_thread.id : 0x104);
    for (Thread *t : threads) found |= t->id == id && !t->finished;
    if (!found) return SetLastError(ERROR_INVALID_THREAD_ID), FALSE;
    return kit_post_thread_message(id, message, wparam, lparam);
}
static BOOL own_PostThreadMessageW(DWORD id, UINT message, WPARAM wparam, LPARAM lparam) { return own_PostThreadMessageA(id, message, wparam, lparam); }

#define CLOCK64(type, name) {#name, automatic64<&read_clock<type, name>>, reinterpret_cast<const void *>(&read_clock<type, name>)}
BRIDGE_TABLE64(guest_threads64) {
    CLOCK64(DWORD, GetTickCount), CLOCK64(ULONGLONG, GetTickCount64), CLOCK64(DWORD, timeGetTime), OWN64(QueryPerformanceCounter),
    OWN64(CreateThread), OWN64(_beginthreadex), OWN64(_beginthread), OWN64(ExitThread), {"_endthreadex", automatic64<&own_ExitThread>, reinterpret_cast<const void *>(&own_ExitThread)},
    OWN64(_endthread), OWN64(FreeLibraryAndExitThread), OWN64(TerminateThread), OWN64(GetExitCodeThread), OWN64(ResumeThread), OWN64(SuspendThread),
    OWN64(SetThreadPriority), OWN64(GetThreadPriority), OWN64(GetThreadId), OWN64(SetThreadAffinityMask), OWN64(SetThreadDescription), OWN64(GetThreadDescription), OWN64(OpenThread), OWN64(DuplicateHandle),
    CALL64(GetCurrentThreadId), OWN64(WaitForSingleObject), OWN64(WaitForSingleObjectEx), OWN64(WaitForMultipleObjects), OWN64(WaitForMultipleObjectsEx),
    OWN64(MsgWaitForMultipleObjects), OWN64(MsgWaitForMultipleObjectsEx), OWN64(WaitMessage), OWN64(Sleep), OWN64(SleepEx), OWN64(QueueUserAPC), OWN64(SwitchToThread),
    OWN64(SignalObjectAndWait), OWN64(InitializeCriticalSection), OWN64(InitializeCriticalSectionAndSpinCount), OWN64(InitializeCriticalSectionEx),
    OWN64(SetCriticalSectionSpinCount), OWN64(DeleteCriticalSection), OWN64(EnterCriticalSection), OWN64(LeaveCriticalSection), OWN64(TryEnterCriticalSection),
    OWN64(InitializeSRWLock), OWN64(AcquireSRWLockExclusive), OWN64(AcquireSRWLockShared), OWN64(ReleaseSRWLockExclusive), OWN64(ReleaseSRWLockShared),
    OWN64(TryAcquireSRWLockExclusive), OWN64(TryAcquireSRWLockShared), OWN64(InitializeConditionVariable), OWN64(WakeConditionVariable),
    OWN64(WakeAllConditionVariable), OWN64(SleepConditionVariableCS), OWN64(SleepConditionVariableSRW), OWN64(InitOnceBeginInitialize), OWN64(InitOnceComplete),
    OWN64(InitOnceExecuteOnce), OWN64(WaitOnAddress), OWN64(WakeByAddressAll), OWN64(WakeByAddressSingle), OWN64(TlsAlloc), OWN64(TlsFree), OWN64(TlsGetValue),
    OWN64(TlsSetValue), OWN64(FlsAlloc), OWN64(FlsFree), OWN64(FlsGetValue), OWN64(FlsSetValue), OWN64(ConvertThreadToFiber), OWN64(ConvertThreadToFiberEx),
    OWN64(ConvertFiberToThread), OWN64(CreateFiber), OWN64(CreateFiberEx), RAW64(SwitchToFiber), OWN64(DeleteFiber), OWN64(IsThreadAFiber), OWN64(timeSetEvent),
    OWN64(timeKillEvent), OWN64(PostThreadMessageA), OWN64(PostThreadMessageW), {nullptr, nullptr, nullptr},
};
