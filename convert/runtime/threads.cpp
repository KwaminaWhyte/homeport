// The program's threads. Each has its own stack and registers, and they take turns on the Mac's main thread: one runs until
// it waits, or its loops have gone round long enough. So the program sees one processor, which is what most of these
// programs were written for, window calls are always on the thread macOS wants, and a run can be repeated exactly.
#include "threads.h"

#include <cstdio>
#include <cstdlib>

using Machine = Cpu;
using Word = uint32_t;
#include "turns.h"

static uint32_t caller_of(const Cpu &cpu) { return cpu.eip; }
static uint32_t new_stack(uint32_t size)
{
    uint32_t stack = guest_reserve(size + STACK_SPARE);
    if (!stack) return 0;
    guest_commit(stack + STACK_SPARE, size);
    return stack + STACK_SPARE;
}

extern "C" BOOL kit_post_thread_message(DWORD thread, UINT message, WPARAM wparam, LPARAM lparam);

// The program asks what time it is, or gives its turn away. When the same place does so again and again with nothing
// between, and the registers a call keeps do not change, it waits for the time to come.
static void asked(const Cpu *c, unsigned times, unsigned nanoseconds_each)
{
    static struct { uint32_t from, esp, ebp, ebx, esi, edi; } last;
    static unsigned count, enough;
    static uint64_t since;
    if (kit_clock_is_virtual()) return;
    decltype(last) here = {M32(c->esp), c->esp, c->ebp, c->ebx, c->esi, c->edi};
    if (std::memcmp(&here, &last, sizeof here)) last = here, count = 0, enough = times, since = kit_ticks_ns();
    if (++count < enough) return;
    if (kit_ticks_ns() - since < static_cast<uint64_t>(enough) * nanoseconds_each) {
        if (!let_others_run()) rest();
        enough = times / 8;
    } else enough = times;
    count = 0, since = kit_ticks_ns();
}
template <class R, R (WINAPI *Read)()> static void read_clock(Cpu *c)
{
    asked(c, 256, 200);
    finish(c, Read(), 0);
}
static void bridge_QueryPerformanceCounter(Cpu *c)
{
    asked(c, 256, 200);
    finish(c, static_cast<uint32_t>(QueryPerformanceCounter(pointer<LARGE_INTEGER>(argument(c, 0)))), 1);
}

GUEST_NORETURN static void end_thread(uint32_t code)
{
    current->code = code;
    for (const uint32_t *f = guest_tls_callbacks; *f; ++f) {
        const uint32_t arguments[] = {guest_base, 3, 0}; // DLL_THREAD_DETACH
        guest_callback(*f, arguments, 3);
    }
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
    guest_stop("a finished thread ran again");
}

static void thread_begins()
{
    SWITCH_END(nullptr);
    SetLastError(0);
    end_thread(current->run());
}

static Thread *make_thread(uint32_t stack_size, std::function<uint32_t()> run, bool helper = false)
{
    if (!main_thread.id) main_thread.id = 0x104;
    auto t = new Thread;
    static uint32_t next_id = 0x200;
    t->id = next_id += 4;
    t->helper = helper;
    t->place = wait_place_for(t->id, helper);
    t->run = std::move(run);
    t->fiber = make_fiber(stack_size, thread_begins);
    guest_start_cpu(&t->fiber->cpu, t->fiber->stack, t->fiber->stack_size);
    threads.push_back(t);
    kit_other_threads = others_run;
    return t;
}

void guest_helper(std::function<uint32_t()> run) { make_thread(0, std::move(run), true); }

static Thread *thread_of(uint32_t number)
{
    if (number == 0xfffffffeu) return current; // GetCurrentThread
    auto found = by_handle.find(object_of(number));
    return found == by_handle.end() ? nullptr : found->second;
}

static void show_suspended(Thread *t) { if (t && t->place) t->place->suspended = t->suspended > 0; }

template <bool C> static void create_thread(Cpu *c) // C: _beginthreadex has the same arguments, and leaves them on the stack
{
    uint32_t start = argument(c, 2), parameter = argument(c, 3);
    Thread *t = make_thread(argument(c, 1), [start, parameter] {
        for (const uint32_t *f = guest_tls_callbacks; *f; ++f) {
            const uint32_t attach[] = {guest_base, 2, 0}; // DLL_THREAD_ATTACH
            guest_callback(*f, attach, 3);
        }
        const uint32_t arguments[] = {parameter};
        return guest_callback(start, arguments, 1);
    });
    t->suspended = argument(c, 4) & CREATE_SUSPENDED ? 1 : 0;
    show_suspended(t);
    HANDLE theirs = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    DuplicateHandle(GetCurrentProcess(), theirs, GetCurrentProcess(), &t->handle, 0, FALSE, DUPLICATE_SAME_ACCESS); // ours outlives CloseHandle
    by_handle[theirs] = t;
    if (argument(c, 5)) M32(argument(c, 5)) = t->id;
    if (!t->suspended) soon(c);
    finish(c, number_of(theirs), C ? 0 : 6);
}
static void bridge__beginthread(Cpu *c)
{
    uint32_t start = argument(c, 0), stack_size = argument(c, 1), parameter = argument(c, 2);
    Thread *t = make_thread(stack_size, [start, parameter] {
        for (const uint32_t *f = guest_tls_callbacks; *f; ++f) {
            const uint32_t attach[] = {guest_base, 2, 0}; // DLL_THREAD_ATTACH
            guest_callback(*f, attach, 3);
        }
        const uint32_t arguments[] = {parameter};
        guest_callback(start, arguments, 1);
        return 0u;
    });
    HANDLE theirs = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    DuplicateHandle(GetCurrentProcess(), theirs, GetCurrentProcess(), &t->handle, 0, FALSE, DUPLICATE_SAME_ACCESS);
    by_handle[theirs] = t;
    soon(c);
    c->eax = number_of(theirs);
    c->esp += 4;
}
static void bridge_ExitThread(Cpu *c) { end_thread(argument(c, 0)); }
static void bridge__endthread(Cpu *) { end_thread(0); }
static void bridge_FreeLibraryAndExitThread(Cpu *c) { end_thread(argument(c, 1)); }
static void bridge_TerminateThread(Cpu *c)
{
    Thread *t = thread_of(argument(c, 0));
    if (t == current) end_thread(argument(c, 1));
    if (t && !t->finished) {
        t->finished = true, t->code = argument(c, 1);
        thread_windows_end(t->id);
        SetEvent(t->handle);
    }
    finish(c, t != nullptr, 2);
}
static void bridge_GetExitCodeThread(Cpu *c)
{
    Thread *t = thread_of(argument(c, 0));
    if (t) M32(argument(c, 1)) = t->code;
    finish(c, t != nullptr, 2);
}
static void bridge_ResumeThread(Cpu *c)
{
    Thread *t = thread_of(argument(c, 0));
    finish(c, t ? static_cast<uint32_t>(t->suspended) : 0xffffffffu, 1);
    if (t && t->suspended && !--t->suspended) soon(c);
    show_suspended(t);
}
static void bridge_SuspendThread(Cpu *c)
{
    Thread *t = thread_of(argument(c, 0));
    finish(c, t ? static_cast<uint32_t>(t->suspended++) : 0xffffffffu, 1);
    show_suspended(t);
    if (t == current) schedule();
}
// The registers of a thread that waits for its turn: as they were at its last call or return. Only the parts asked for are written.
static void bridge_GetThreadContext(Cpu *c)
{
    enum : uint32_t { CONTROL = 1, INTEGER = 2, SEGMENTS = 4, DEBUGGING = 0x10 };
    const Thread *t = thread_of(argument(c, 0));
    uint32_t out = argument(c, 1), parts = out ? M32(out) : 0;
    if (!t || t->finished || !out) return SetLastError(t && !t->finished ? ERROR_NOACCESS : ERROR_INVALID_HANDLE), finish(c, 0, 2);
    const Cpu &at = t == current ? *c : t->fiber->cpu;
    if (parts & DEBUGGING) std::memset(&M8(out + 4), 0, 24); // no breakpoints
    if (parts & SEGMENTS) M32(out + 0x8c) = 0x2b, M32(out + 0x90) = 0x53, M32(out + 0x94) = 0x2b, M32(out + 0x98) = 0x2b; // gs, fs, es, ds
    if (parts & INTEGER) M32(out + 0x9c) = at.edi, M32(out + 0xa0) = at.esi, M32(out + 0xa4) = at.ebx, M32(out + 0xa8) = at.edx, M32(out + 0xac) = at.ecx, M32(out + 0xb0) = at.eax;
    if (parts & CONTROL) M32(out + 0xb4) = at.ebp, M32(out + 0xb8) = at.eip, M32(out + 0xbc) = 0x23, M32(out + 0xc0) = 0x202, M32(out + 0xc4) = at.esp, M32(out + 0xc8) = 0x2b;
    finish(c, 1, 2);
}
static void bridge_SetThreadPriority(Cpu *c) // remembered only: every thread gets its turn
{
    Thread *t = thread_of(argument(c, 0));
    if (t) t->priority = static_cast<int>(argument(c, 1));
    finish(c, t != nullptr, 2);
}
static void bridge_GetThreadPriority(Cpu *c)
{
    Thread *t = thread_of(argument(c, 0));
    finish(c, t ? static_cast<uint32_t>(t->priority) : 0x7fffffffu, 1);
}
static void bridge_DuplicateHandle(Cpu *c)
{
    Thread *t = argument(c, 1) == 0xfffffffeu ? current : nullptr;
    HANDLE from = nullptr, to = nullptr;
    if (t && !t->handle) t->handle = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    if (t) by_handle[t->handle] = t;
    from = t ? t->handle : object_of(argument(c, 1));
    BOOL result = DuplicateHandle(GetCurrentProcess(), from, GetCurrentProcess(), &to, argument(c, 4), FALSE, argument(c, 6));
    if (argument(c, 3)) M32(argument(c, 3)) = number_of(to);
    finish(c, static_cast<uint32_t>(result), 7);
}

// Waiting.
static void bridge_SetWaitableTimer(Cpu *c)
{
    finish(c, static_cast<uint32_t>(SetWaitableTimer(object_of(argument(c, 0)), pointer<const LARGE_INTEGER>(argument(c, 1)), static_cast<LONG>(argument(c, 2)),
                                                     argument(c, 3) ? reinterpret_cast<PTIMERAPCROUTINE>(1) : nullptr, nullptr, FALSE)), 6);
}
bool thread_calls_run()
{
    if (current->calls.empty()) return false;
    for (const Thread::Call &call : std::exchange(current->calls, {}))
        if (call.function) guest_callback(call.function, call.arguments.data(), static_cast<int>(call.arguments.size()));
    return true;
}
// Arguments: the last one of the longer forms says that a call for the thread may interrupt it. The one with four sets something first.
template <int Arguments> static void wait_for_one(Cpu *c)
{
    const int first = Arguments == 4;
    const bool alertable = Arguments >= 3 && argument(c, first + 2);
    if (first) {
        HANDLE set = argument(c, 0) ? object_of(argument(c, 0)) : nullptr;
        if (!set || (!SetEvent(set) && !ReleaseSemaphore(set, 1, nullptr) && !ReleaseMutex(set))) return finish(c, WAIT_FAILED, Arguments);
    }
    if (alertable && thread_calls_run()) return finish(c, WAIT_IO_COMPLETION, Arguments);
    HANDLE object = argument(c, first) ? object_of(argument(c, first)) : nullptr;
    HANDLE kept = nullptr;
    if (object) DuplicateHandle(GetCurrentProcess(), object, GetCurrentProcess(), &kept, 0, FALSE, DUPLICATE_SAME_ACCESS);
    HANDLE waiting = kept ? kept : object;
    DWORD result = waiting ? WAIT_TIMEOUT : WAIT_FAILED;
    if (waiting)
        guest_wait([&, called = thread_is_called()] {
            if (alertable && called()) return result = WAIT_IO_COMPLETION, true;
            return (result = WaitForSingleObject(waiting, 0)) != WAIT_TIMEOUT;
        }, argument(c, first + 1), {nullptr, argument(c, first), 0, object});
    if (kept) CloseHandle(kept);
    if (result == WAIT_IO_COMPLETION) thread_calls_run();
    finish(c, result, Arguments);
}
static std::vector<HANDLE> handles_at(uint32_t count, uint32_t list)
{
    std::vector<HANDLE> out;
    for (uint32_t i = 0; i < count; ++i) out.push_back(object_of(M32(list + i * 4)));
    return out;
}
template <int Arguments> static void wait_for_many(Cpu *c)
{
    const bool alertable = Arguments == 5 && argument(c, 4);
    if (alertable && thread_calls_run()) return finish(c, WAIT_IO_COMPLETION, Arguments);
    std::vector<HANDLE> objects = handles_at(argument(c, 0), argument(c, 1)), kept;
    for (HANDLE &object : objects) {
        HANDLE copy = nullptr;
        if (object && DuplicateHandle(GetCurrentProcess(), object, GetCurrentProcess(), &copy, 0, FALSE, DUPLICATE_SAME_ACCESS)) {
            kept.push_back(copy);
            object = copy;
        }
    }
    BOOL all = argument(c, 2) != 0;
    DWORD result = WAIT_TIMEOUT;
    guest_wait([&, called = thread_is_called()] {
        if (alertable && called()) return result = WAIT_IO_COMPLETION, true;
        return (result = WaitForMultipleObjects(static_cast<DWORD>(objects.size()), objects.data(), all, 0)) != WAIT_TIMEOUT;
    }, argument(c, 3),
               {all ? "all of %u objects, the first of them 0x%x" : "one of %u objects, the first of them 0x%x", argument(c, 0), argument(c, 0) ? M32(argument(c, 1)) : 0});
    for (HANDLE copy : kept) CloseHandle(copy);
    if (result == WAIT_IO_COMPLETION) thread_calls_run();
    finish(c, result, Arguments);
}
static void bridge_MsgWaitForMultipleObjects(Cpu *c)
{
    std::vector<HANDLE> objects = handles_at(argument(c, 0), argument(c, 1));
    uint32_t limit = argument(c, 3);
    uint64_t end = limit == INFINITE ? NEVER : kit_ticks() + limit;
    auto count = static_cast<DWORD>(objects.size());
    DWORD result = WAIT_TIMEOUT;
    MSG message;
    for (;;) {
        if (count) result = WaitForMultipleObjects(count, objects.data(), argument(c, 2) != 0, 0);
        if (result != WAIT_TIMEOUT) break;
        if (PeekMessageA(&message, nullptr, 0, 0, PM_NOREMOVE)) {
            result = WAIT_OBJECT_0 + count;
            break;
        }
        if (kit_ticks() >= end) break;
        guest_wait([] { return false; }, 1, {"a message, or one of %u objects", count});
    }
    finish(c, result, 5);
}
template <int Arguments> static void sleep_for(Cpu *c)
{
    uint32_t milliseconds = argument(c, 0);
    if (milliseconds) guest_wait([] { return false; }, milliseconds, {"its sleep to end"});
    else if (!let_others_run()) {
        asked(c, 32, 1000);
        if (threads.size() < 2) Sleep(0);
    }
    finish(c, 0, Arguments);
}
static void bridge_SleepEx(Cpu *c)
{
    uint32_t milliseconds = argument(c, 0), alertable = argument(c, 1);
    bool completed = false;
    if (alertable) {
        if (!current->calls.empty()) completed = thread_calls_run();
        else if (milliseconds) {
            if (guest_wait(thread_is_called(), milliseconds, {"its sleep to end, or a call from another thread"})) completed = thread_calls_run();
        } else if (threads.size() > 1) schedule();
    } else sleep_for<2>(c);
    if (alertable) finish(c, completed ? WAIT_IO_COMPLETION : 0, 2);
}
static void bridge_QueueUserAPC(Cpu *c)
{
    Thread *t = thread_of(argument(c, 1));
    if (!t || t->finished) {
        SetLastError(ERROR_INVALID_HANDLE);
        finish(c, 0, 3);
        return;
    }
    t->calls.push_back({argument(c, 0), {argument(c, 2)}});
    finish(c, 1, 3);
}
static void bridge_SwitchToThread(Cpu *c)
{
    if (!let_others_run()) asked(c, 32, 1000);
    finish(c, 1, 0);
}

// Critical sections live in the program's memory: lock count at +4, depth at +8, owner at +12.
static void lock_start(uint32_t s)
{
    std::memset(&M8(s), 0, 24);
    M32(s + 4) = 0xffffffffu;
}
template <int Arguments> static void bridge_InitializeCriticalSection(Cpu *c) { lock_start(argument(c, 0)); finish(c, 1, Arguments); }
static void lock_take(uint32_t s)
{
    uint32_t me = GetCurrentThreadId();
    if (M32(s + 8) && M32(s + 12) != me) guest_wait([s] { return !M32(s + 8); }, INFINITE, {"the lock at 0x%x, which thread 0x%x holds", s, M32(s + 12)});
    M32(s + 12) = me, ++M32(s + 8), ++M32(s + 4);
}
static void lock_leave(uint32_t s)
{
    if (!M32(s + 8)) return;
    --M32(s + 4);
    if (!--M32(s + 8)) M32(s + 12) = 0;
}
static void bridge_EnterCriticalSection(Cpu *c) { lock_take(argument(c, 0)); finish(c, 0, 1); }
static void bridge_LeaveCriticalSection(Cpu *c) { lock_leave(argument(c, 0)); finish(c, 0, 1); }
static void bridge_TryEnterCriticalSection(Cpu *c)
{
    uint32_t s = argument(c, 0);
    bool mine = !M32(s + 8) || M32(s + 12) == GetCurrentThreadId();
    if (mine) lock_take(s);
    finish(c, mine, 1);
}

// The newer small locks: 1 is held alone, others count readers in steps of 16.
static void share_take(uint32_t s, bool alone)
{
    guest_wait([=] { return alone ? !M32(s) : M32(s) != 1; }, INFINITE, {"the lock at 0x%x", s});
    M32(s) = alone ? 1 : M32(s) + 16;
}
static void share_leave(uint32_t s, bool alone) { M32(s) = alone ? 0 : M32(s) - 16; }
template <bool Alone> static void bridge_share_take(Cpu *c) { share_take(argument(c, 0), Alone); finish(c, 0, 1); }
template <bool Alone> static void bridge_share_leave(Cpu *c) { share_leave(argument(c, 0), Alone); finish(c, 0, 1); }
static void bridge_TryAcquireSRWLockExclusive(Cpu *c)
{
    uint32_t s = argument(c, 0), free = !M32(s);
    if (free) M32(s) = 1;
    finish(c, free, 1);
}
static void bridge_wake(Cpu *c) { ++M32(argument(c, 0)); finish(c, 0, 1); } // wakes all: Windows allows a wake too many
static bool condition(uint32_t variable, uint32_t milliseconds)
{
    uint32_t seen = M32(variable);
    bool woken = guest_wait([=] { return M32(variable) != seen; }, milliseconds, {"the condition at 0x%x", variable});
    if (!woken) SetLastError(ERROR_TIMEOUT);
    return woken;
}
static void bridge_SleepConditionVariableCS(Cpu *c)
{
    uint32_t s = argument(c, 1);
    lock_leave(s);
    bool woken = condition(argument(c, 0), argument(c, 2));
    lock_take(s);
    finish(c, woken, 3);
}
static void bridge_SleepConditionVariableSRW(Cpu *c)
{
    uint32_t s = argument(c, 1);
    bool alone = !(argument(c, 3) & 1);
    share_leave(s, alone);
    bool woken = condition(argument(c, 0), argument(c, 2));
    share_take(s, alone);
    finish(c, woken, 4);
}

// Storage per thread: 64 places in the thread's block, where compiled code may look for itself, then more elsewhere.
static uint32_t slot(const Cpu *c, uint32_t i) { return i < 64 ? TEB + 0xe10 + i * 4 : i < 1088 ? M32(TEB + 0xf94) + (i - 64) * 4 : 0; }
static std::vector<bool> slots_used(1088);
static void bridge_TlsAlloc(Cpu *c)
{
    uint32_t i = 1;
    while (i < slots_used.size() && slots_used[i]) ++i;
    if (i == slots_used.size()) i = 0xffffffffu;
    else {
        slots_used[i] = true;
        for (Thread *t : threads) M32(slot(&t->fiber->cpu, i)) = 0;
    }
    finish(c, i, 0);
}
static void bridge_TlsFree(Cpu *c)
{
    uint32_t i = argument(c, 0);
    if (i < slots_used.size()) slots_used[i] = false;
    finish(c, i < slots_used.size(), 1);
}
static void bridge_TlsGetValue(Cpu *c)
{
    uint32_t at = slot(c, argument(c, 0));
    SetLastError(at ? 0 : ERROR_INVALID_PARAMETER);
    finish(c, at ? M32(at) : 0, 1);
}
static void bridge_TlsSetValue(Cpu *c)
{
    uint32_t at = slot(c, argument(c, 0));
    if (at) M32(at) = argument(c, 1);
    finish(c, at != 0, 2);
}

// Storage per fiber. A thread that made none has one all the same.
static std::vector<bool> own_used(128);
static bool own_place(uint32_t i)
{
    std::vector<uint32_t> &own = current->fiber->own;
    if (own.empty()) own.resize(own_used.size());
    bool there = i < own_used.size() && own_used[i];
    SetLastError(there ? 0 : ERROR_INVALID_PARAMETER);
    return there;
}
static void bridge_FlsAlloc(Cpu *c)
{
    uint32_t i = 1;
    while (i < own_used.size() && own_used[i]) ++i;
    if (i == own_used.size()) return finish(c, 0xffffffffu, 1);
    own_used[i] = true;
    for (Thread *t : threads) if (!t->fiber->own.empty()) t->fiber->own[i] = 0;
    for (auto &[block, f] : fibers) if (!f->own.empty()) f->own[i] = 0;
    finish(c, i, 1);
}
static void bridge_FlsFree(Cpu *c)
{
    uint32_t i = argument(c, 0);
    bool there = own_place(i);
    if (there) own_used[i] = false;
    finish(c, there, 1);
}
static void bridge_FlsGetValue(Cpu *c)
{
    uint32_t i = argument(c, 0);
    finish(c, own_place(i) ? current->fiber->own[i] : 0, 1);
}
static void bridge_FlsSetValue(Cpu *c)
{
    uint32_t i = argument(c, 0);
    bool there = own_place(i);
    if (there) current->fiber->own[i] = argument(c, 1);
    finish(c, there, 2);
}

// Fibers. The thread's block is one for all of a thread's fibers. Its handler list and stack limits change with them.
enum { FIBER_BLOCK = 0x100, ALREADY_FIBER = 1280, ALREADY_THREAD = 1281 };
static uint32_t fiber_block(Fiber *f, uint32_t parameter)
{
    f->block = guest_alloc(FIBER_BLOCK);
    std::memset(&M8(f->block), 0, FIBER_BLOCK);
    M32(f->block) = parameter; // GetFiberData looks here itself
    fibers[f->block] = f;
    return f->block;
}
static void fiber_begins()
{
    Fiber *f = current->fiber;
    SWITCH_END(nullptr);
    const uint32_t arguments[] = {M32(f->block)};
    end_thread(guest_callback(f->start, arguments, 1)); // a fiber that returns ends its thread
}
template <int Arguments> static void bridge_ConvertThreadToFiber(Cpu *c)
{
    if (current->fiber->block) {
        SetLastError(ALREADY_FIBER);
        return finish(c, 0, Arguments);
    }
    uint32_t block = fiber_block(current->fiber, argument(c, 0));
    M32(TEB + 0x10) = block; // GetCurrentFiber looks here itself
    finish(c, block, Arguments);
}
static void bridge_ConvertFiberToThread(Cpu *c)
{
    Fiber *f = current->fiber;
    if (!f->block) {
        SetLastError(ALREADY_THREAD);
        return finish(c, 0, 0);
    }
    fibers.erase(f->block);
    guest_free(f->block);
    f->block = M32(TEB + 0x10) = 0;
    finish(c, 1, 0);
}
template <int Size, int Start, int Arguments> static void bridge_CreateFiber(Cpu *c)
{
    Fiber *f = make_fiber(argument(c, Size), fiber_begins);
    f->start = argument(c, Start);
    f->cpu = {.fcw = c->fcw, .mxcsr = c->mxcsr, .esp = f->stack + f->stack_size - 0x100};
    uint32_t block = fiber_block(f, argument(c, Start + 1));
    M32(block + 4) = 0xffffffffu, M32(block + 8) = f->stack + f->stack_size, M32(block + 12) = f->stack;
    finish(c, block, Arguments);
}
static void bridge_SwitchToFiber(Cpu *c)
{
    auto found = fibers.find(argument(c, 0));
    if (found == fibers.end()) guest_stop("SwitchToFiber: not a fiber");
    Fiber *before = current->fiber, *next = found->second;
    finish(c, 0, 1);
    if (next == before) return;
    if (before->block) std::memcpy(&M32(before->block + 4), &M32(TEB), 12);
    std::memcpy(&M32(TEB), &M32(next->block + 4), 12);
    M32(TEB + 0x10) = next->block;
    next->cpu.teb = c->teb;
    current->fiber = next;
    change_stack(before, next, false);
}
static void bridge_DeleteFiber(Cpu *c)
{
    auto found = fibers.find(argument(c, 0));
    if (found == fibers.end()) return finish(c, 0, 1);
    Fiber *f = found->second;
    if (f == current->fiber) end_thread(1);
    fibers.erase(found);
    guest_free(f->block);
    give_stacks_back(f);
    if (f != &main_fiber) delete f;
    finish(c, 0, 1);
}
static void bridge_IsThreadAFiber(Cpu *c) { finish(c, current->fiber->block != 0, 0); }

// Timers that call the program from a thread of their own.
static std::map<uint32_t, Thread *> timers;
static void bridge_timeSetEvent(Cpu *c)
{
    static uint32_t next = 1;
    uint32_t delay = std::max<uint32_t>(argument(c, 0), 1), callback = argument(c, 2), user = argument(c, 3), flags = argument(c, 4), id = next++;
    timers[id] = make_thread(0, [=] {
        uint64_t due = kit_ticks();
        do {
            due += delay;
            uint64_t now = kit_ticks();
            if (due > now) guest_wait([id] { return !timers.count(id); }, static_cast<uint32_t>(due - now), {"the next turn of timer 0x%x", id});
            else due = now; // it is late: skip what it missed
            if (!timers.count(id)) break;
            if (flags & TIME_CALLBACK_EVENT_SET) SetEvent(object_of(callback));
            else if (flags & TIME_CALLBACK_EVENT_PULSE) PulseEvent(object_of(callback));
            else {
                const uint32_t arguments[] = {id, 0, user, 0, 0};
                guest_callback(callback, arguments, 5);
            }
        } while (flags & TIME_PERIODIC && timers.count(id));
        timers.erase(id);
        return 0u;
    });
    finish(c, id, 5);
}
static void bridge_timeKillEvent(Cpu *c) { finish(c, timers.erase(argument(c, 0)) ? 0 : 97, 1); }

static void bridge_PostThreadMessageA(Cpu *c)
{
    uint32_t id = argument(c, 0);
    bool found = id && id == (main_thread.id ? main_thread.id : 0x104);
    for (Thread *t : threads) {
        if (t->id == id && !t->finished) found = true;
    }
    if (!found) SetLastError(ERROR_INVALID_THREAD_ID);
    BOOL result = found && kit_post_thread_message(id, argument(c, 1), argument(c, 2), static_cast<int32_t>(argument(c, 3)));
    finish(c, static_cast<uint32_t>(result), 4);
}

BRIDGE_TABLE(guest_bridge_threads) {
    {"GetTickCount", read_clock<DWORD, GetTickCount>}, {"GetTickCount64", read_clock<ULONGLONG, GetTickCount64>},
    {"timeGetTime", read_clock<DWORD, timeGetTime>}, OWN(QueryPerformanceCounter),
    {"CreateThread", create_thread<false>}, {"_beginthreadex", create_thread<true>}, OWN(_beginthread), {"_endthreadex", bridge_ExitThread}, {"_endthread", bridge__endthread}, OWN(ExitThread), OWN(FreeLibraryAndExitThread), OWN(TerminateThread), OWN(GetExitCodeThread), OWN(ResumeThread),
    OWN(SuspendThread), OWN(GetThreadContext), OWN(SetThreadPriority), OWN(GetThreadPriority), OWN(DuplicateHandle), {"WaitForSingleObject", wait_for_one<2>},
    {"WaitForSingleObjectEx", wait_for_one<3>}, {"SignalObjectAndWait", wait_for_one<4>}, {"WaitForMultipleObjects", wait_for_many<4>}, {"WaitForMultipleObjectsEx", wait_for_many<5>},
    OWN(MsgWaitForMultipleObjects), {"Sleep", sleep_for<1>}, {"SleepEx", bridge_SleepEx}, OWN(QueueUserAPC), OWN(SwitchToThread),
    {"InitializeCriticalSection", bridge_InitializeCriticalSection<1>}, {"InitializeCriticalSectionAndSpinCount", bridge_InitializeCriticalSection<2>},
    {"InitializeCriticalSectionEx", bridge_InitializeCriticalSection<3>}, {"DeleteCriticalSection", bridge_InitializeCriticalSection<1>},
    {"__vcrt_InitializeCriticalSectionEx", bridge_InitializeCriticalSection<0>}, // of vcruntime140, where the caller takes the arguments off the stack
    OWN(EnterCriticalSection), OWN(LeaveCriticalSection), OWN(TryEnterCriticalSection), {"AcquireSRWLockExclusive", bridge_share_take<true>},
    {"AcquireSRWLockShared", bridge_share_take<false>}, {"ReleaseSRWLockExclusive", bridge_share_leave<true>},
    {"ReleaseSRWLockShared", bridge_share_leave<false>}, OWN(TryAcquireSRWLockExclusive), {"WakeConditionVariable", bridge_wake},
    {"WakeAllConditionVariable", bridge_wake}, OWN(SleepConditionVariableCS), OWN(SleepConditionVariableSRW), OWN(TlsAlloc),
    OWN(FlsAlloc), OWN(TlsFree), OWN(FlsFree), OWN(TlsGetValue), OWN(FlsGetValue), OWN(TlsSetValue), OWN(FlsSetValue),
    {"ConvertThreadToFiber", bridge_ConvertThreadToFiber<1>}, {"ConvertThreadToFiberEx", bridge_ConvertThreadToFiber<2>}, OWN(ConvertFiberToThread),
    {"CreateFiber", bridge_CreateFiber<0, 1, 3>}, {"CreateFiberEx", bridge_CreateFiber<1, 3, 5>}, OWN(SwitchToFiber), OWN(DeleteFiber), OWN(IsThreadAFiber), OWN(timeSetEvent), OWN(timeKillEvent), OWN(PostThreadMessageA),
    CALL(GetProcessTimes), CALL(CreateEventA), CALL(PulseEvent), CALL(CreateMutexA), CALL(OpenMutexA), CALL(ReleaseMutex), CALL(CreateSemaphoreA), CALL(ReleaseSemaphore),
    CALL(CreateWaitableTimerA), CALL(CreateWaitableTimerW), CALL(CreateWaitableTimerExA), CALL(CreateWaitableTimerExW), CALL(CancelWaitableTimer), OWN(SetWaitableTimer), {nullptr, nullptr},
};
