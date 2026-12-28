// The program's threads. Each has its own stack and registers, and they take turns on the Mac's main thread: one runs until
// it waits, or its loops have gone round long enough. So the program sees one processor, which is what most of these
// programs were written for, window calls are always on the thread macOS wants, and a run can be repeated exactly.
#include "threads.h"

#include "../kit/src/window/clock.h"

#include <sanitizer/asan_interface.h>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <pthread.h>
#include <sys/mman.h>
#include <unistd.h>
#include <vector>

#if defined(__SANITIZE_ADDRESS__) || __has_feature(address_sanitizer)
#include <sanitizer/common_interface_defs.h>
#define SWITCH_BEGIN(keep, bottom, size) __sanitizer_start_switch_fiber(keep, bottom, size)
#define SWITCH_END(keep) __sanitizer_finish_switch_fiber(keep, nullptr, nullptr)
#else
#define SWITCH_BEGIN(keep, bottom, size) ((void)0)
#define SWITCH_END(keep) ((void)0)
#endif

enum { HOST_STACK = 8 << 20, GUEST_STACK = 1 << 20, ROUNDS = 50000, STILL_RUNNING = 259 };
static const uint64_t NEVER = UINT64_MAX;

// What a thread runs on. It has one of its own, and can make more of them and go from one to another (SwitchToFiber).
struct Fiber {
    Cpu cpu = {};
    void *host_place = nullptr, *host_stack = nullptr, *fake_stack = nullptr;
    uint32_t stack = 0, stack_size = 0, start = 0;
    uint32_t block = 0; // what the program knows it by: its parameter, handler list and stack limits, as on Windows
    std::vector<uint32_t> own; // FlsSetValue
};
struct Thread {
    Fiber *fiber = nullptr;
    uint32_t id = 0, code = STILL_RUNNING;
    int suspended = 0, priority = 0;
    bool finished = false, woken = false, helper = false, outside = false;
    DWORD error = 0;
    HANDLE handle = nullptr; // an event that is set when the thread ends
    std::function<bool()> ready;
    uint64_t deadline = NEVER;
    std::function<uint32_t()> run;
    std::deque<ThreadMessage> messages;
    struct Apc { uint32_t function, data; };
    std::deque<Apc> apcs;
    WaitPlace *place = nullptr;
};

extern "C" int64_t rr95_timers_left(void); // the kit's: nanoseconds until the first waitable timer goes off
extern "C" const char *rr95_object_wait_words(HANDLE handle);
extern "C" BOOL kit_post_thread_message(DWORD thread, UINT message, WPARAM wparam, LPARAM lparam);
static uint64_t switches;
static Fiber main_fiber;
static Thread main_thread = {.fiber = &main_fiber}, *current = &main_thread;
static std::vector<Thread *> threads = {&main_thread};
static const bool main_has_place = (wait_running(main_thread.place = wait_place_for(0x104, false)), true);
static std::vector<void *> spare_host_stacks;
static std::vector<std::pair<uint32_t, uint32_t>> spare_stacks;
static std::map<HANDLE, Thread *> by_handle;
static std::map<uint32_t, Fiber *> fibers; // by their blocks

Cpu *guest_cpu() { return &current->fiber->cpu; }
bool on_main_thread() { return current == &main_thread; }
std::deque<ThreadMessage> &thread_messages() { return current->messages; }
DWORD WINAPI GetCurrentThreadId() { return current->id ? current->id : current->id = 0x104; }

// Saves the registers a C function must keep, and carries on with those of another stack.
extern "C" void guest_switch(void **from, void *to);
__asm__(".globl _guest_switch\n.p2align 2\n_guest_switch:\n"
        "sub sp, sp, #160\nstp x19, x20, [sp]\nstp x21, x22, [sp, #16]\nstp x23, x24, [sp, #32]\nstp x25, x26, [sp, #48]\n"
        "stp x27, x28, [sp, #64]\nstp x29, x30, [sp, #80]\nstp d8, d9, [sp, #96]\nstp d10, d11, [sp, #112]\nstp d12, d13, [sp, #128]\n"
        "stp d14, d15, [sp, #144]\nmov x9, sp\nstr x9, [x0]\nmov sp, x1\nldp x19, x20, [sp]\nldp x21, x22, [sp, #16]\nldp x23, x24, [sp, #32]\n"
        "ldp x25, x26, [sp, #48]\nldp x27, x28, [sp, #64]\nldp x29, x30, [sp, #80]\nldp d8, d9, [sp, #96]\nldp d10, d11, [sp, #112]\n"
        "ldp d12, d13, [sp, #128]\nldp d14, d15, [sp, #144]\nadd sp, sp, #160\nret\n");

// To another stack. `ends`: nothing comes back to this one.
static void change_stack(Fiber *before, Fiber *next, bool ends)
{
    char *main_top = static_cast<char *>(pthread_get_stackaddr_np(pthread_self()));
    (void)main_top, (void)ends;
    SWITCH_BEGIN(ends ? nullptr : &before->fake_stack, next->host_stack ? next->host_stack : main_top - pthread_get_stacksize_np(pthread_self()),
                 next->host_stack ? HOST_STACK : pthread_get_stacksize_np(pthread_self()));
    guest_switch(&before->host_place, next->host_place);
    SWITCH_END(before->fake_stack); // something came back to this one
}

static void give_stacks_back(Fiber *f)
{
    if (f->host_stack) spare_host_stacks.push_back(f->host_stack);
    if (f->stack) spare_stacks.push_back({f->stack, f->stack_size});
    f->host_stack = nullptr, f->stack = 0;
}

static void switch_to(Thread *next)
{
    if (next == current) return;
    Thread *before = current;
    before->error = GetLastError();
    current = next;
    wait_running(next->place);
    ++switches;
    change_stack(before->fiber, next->fiber, before->finished);
    SetLastError(current->error);
    for (size_t i = threads.size(); i--;) {
        Thread *t = threads[i];
        if (!t->finished || t == current) continue;
        threads.erase(threads.begin() + static_cast<ptrdiff_t>(i));
        give_stacks_back(t->fiber);
        wait_place_done(t->place);
        if (threads.size() == 1) kit_other_threads = nullptr;
    }
}

static bool can_run(Thread *t)
{
    if (t->finished || t->suspended) return false;
    if (!t->ready) return true;
    Thread *asking = current;
    current = t; // a mutex wants to know who takes it
    t->woken = t->ready();
    current = asking;
    if (!t->woken && (t->deadline == NEVER || kit_ticks() < t->deadline)) return false;
    t->ready = nullptr;
    return true;
}

// Goes to the next thread that can run, which may be this one. When none can, time passes.
static void schedule()
{
    for (int idle = 0;; ++idle) {
        size_t at = 0;
        while (at < threads.size() && threads[at] != current) ++at;
        for (size_t i = 1; i <= threads.size(); ++i) {
            Thread *next = threads[(at + i) % threads.size()];
            if (can_run(next)) return switch_to(next);
        }
        uint64_t first = NEVER;
        bool outside = false;
        for (Thread *t : threads) {
            if (!t->finished && !t->suspended) first = std::min(first, t->deadline), outside |= t->outside;
        }
        if (int64_t left = rr95_timers_left(); left != INT64_MAX) first = std::min(first, kit_ticks() + static_cast<uint64_t>(left + 999999) / 1000000);
        if (outside) {
            usleep(1000);
            if (first != NEVER) kit_clock_advance(std::min(first, kit_ticks() + 10));
            continue;
        }
        if (first != NEVER && kit_clock_advance(first)) continue;
        if (first == NEVER && idle > 10000) guest_stop("all its threads wait for each other");
        usleep(1000); // the Mac may have something for one of them, such as the end of a sound
    }
}

static Wait in_words(Wait wait)
{
    if (wait.object) {
        auto found = by_handle.find(wait.object);
        if (found == by_handle.end()) wait.what = rr95_object_wait_words(wait.object);
        else wait.what = "thread 0x%x to end", wait.number = found->second->id;
    } else if (!wait.what) wait.what = current->outside ? "an answer from outside the game, such as the network or the screen" : "something";
    return wait;
}

bool guest_wait(std::function<bool()> ready, uint32_t milliseconds, const Wait &wait)
{
    if (ready()) return true;
    if (!milliseconds) return false;
    current->ready = std::move(ready);
    current->deadline = milliseconds == INFINITE ? NEVER : kit_ticks() + milliseconds;
    wait_begins(current->place, in_words(wait), milliseconds, current->fiber->cpu.eip);
    schedule();
    wait_ends(current->place);
    return current->woken;
}

void guest_waits_outside(bool outside) { current->outside = outside; }

void guest_slice(Cpu *c)
{
    static unsigned alone;
    c->budget = ROUNDS, c->looked_from = 0;
    if (threads.size() < 2) return;
    uint64_t before = switches;
    schedule();
    if (switches != before) alone = 0;
    // A loop that waits for what a sleeping thread will do reads no clock, so a virtual one must move by itself.
    else if (++alone % 10 == 0) kit_clock_advance(kit_ticks() + 1);
}

// Waiting by going round and round. Such a program takes a whole processor on Windows too, but there is no need to: once
// it is certain that it waits, the other threads get their turn at once, and when none can run the Mac rests for a moment.
// On a virtual clock nothing rests, and nothing here asks what time it really is.
static bool let_others_run()
{
    uint64_t before = switches;
    if (threads.size() > 1) schedule();
    return switches != before;
}
// Resting is no waiting: the thread keeps the turn, and a program that goes round for ever still gets its freeze report.
static void rest()
{
    static const timespec moment = {0, 30000}; // 50 microseconds, as macOS keeps it
    nanosleep(&moment, nullptr);
}

// 64 times `pause`. In between a program may have worked, so a rest needs them close together.
void guest_pause(Cpu *c)
{
    c->pauses = 0;
    bool others = let_others_run();
    if (kit_clock_is_virtual()) {
        static unsigned alone;
        if (!others && ++alone % 150 == 0) kit_clock_advance(kit_ticks() + 1); // about 100 nanoseconds for each `pause`
        return;
    }
    uint64_t now = kit_ticks_ns();
    if (!others && now - c->paused_at < 64 * 500) rest(), now = kit_ticks_ns();
    c->paused_at = now;
}

// A loop that only reads has gone round long enough. When the next round leaves every register as it was, so will all
// others until something outside changes the memory it reads.
void guest_look(Cpu *c, uint32_t loop)
{
    uint32_t registers[8];
    std::memcpy(registers, &c->eax, sizeof registers);
    if (kit_clock_is_virtual() || c->looked_from != loop) {
        guest_slice(c);
        if (kit_clock_is_virtual()) return;
        c->looked_from = loop, c->budget = 0;
    } else if (std::memcmp(registers, c->looked_with, sizeof registers)) {
        c->looked_from = 0, c->budget = ROUNDS;
        return;
    } else {
        if (!let_others_run()) rest();
        c->budget = 0;
    }
    std::memcpy(c->looked_with, registers, sizeof registers);
}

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

// The kit is about to wait. False when no other thread wants the time.
static int others_run(uint64_t until)
{
    uint64_t now = kit_ticks();
    if (until > now) {
        guest_wait([] { return false; }, static_cast<uint32_t>(until - now), {"time to pass, or a message"});
        return 1;
    }
    uint64_t before = switches;
    schedule();
    return switches != before;
}

GUEST_NORETURN static void end_thread(uint32_t code)
{
    current->code = code;
    for (const uint32_t *f = guest_tls_callbacks; *f; ++f) {
        const uint32_t arguments[] = {guest_base, 3, 0}; // DLL_THREAD_DETACH
        guest_callback(*f, arguments, 3);
    }
    current->finished = true;
    if (current->handle) SetEvent(current->handle);
    bool any = false;
    for (Thread *t : threads) any |= !t->finished && !t->helper;
    if (!any) {
        std::fflush(nullptr);
        std::exit(static_cast<int>(code));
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

// Both stacks, with `begins` as the first thing that runs on them.
static Fiber *make_fiber(uint32_t stack_size, void (*begins)())
{
    auto f = new Fiber;
    f->stack_size = std::max<uint32_t>(GUEST_STACK, (stack_size + 0xffff) & ~0xffffu);
    for (size_t i = 0; i < spare_stacks.size() && !f->stack; ++i) {
        if (spare_stacks[i].second != f->stack_size) continue;
        f->stack = spare_stacks[i].first;
        spare_stacks.erase(spare_stacks.begin() + static_cast<ptrdiff_t>(i));
    }
    if (!f->stack) {
        f->stack = guest_reserve(f->stack_size + STACK_SPARE);
        if (!f->stack) guest_stop("no room for another thread");
        f->stack += STACK_SPARE;
        guest_commit(f->stack, f->stack_size);
    }
    if (spare_host_stacks.empty()) {
        void *memory = mmap(nullptr, HOST_STACK, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
        if (memory == MAP_FAILED) guest_stop("no room for another thread");
        mprotect(memory, 0x4000, PROT_NONE);
        spare_host_stacks.push_back(memory);
    }
    f->host_stack = spare_host_stacks.back();
    spare_host_stacks.pop_back();
    ASAN_UNPOISON_MEMORY_REGION(static_cast<char *>(f->host_stack) + 0x4000, HOST_STACK - 0x4000);
    auto saved = reinterpret_cast<uint64_t *>(static_cast<char *>(f->host_stack) + HOST_STACK) - 20;
    std::memset(saved, 0, 160);
    saved[11] = reinterpret_cast<uint64_t>(begins); // x30, where guest_switch returns to
    f->host_place = saved;
    return f;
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

static void bridge_CreateThread(Cpu *c)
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
    finish(c, number_of(theirs), 6);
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
    c->eax = number_of(theirs);
    c->esp += 4;
}
static void bridge_ExitThread(Cpu *c) { end_thread(argument(c, 0)); }
static void bridge_FreeLibraryAndExitThread(Cpu *c) { end_thread(argument(c, 1)); }
static void bridge_TerminateThread(Cpu *c)
{
    Thread *t = thread_of(argument(c, 0));
    if (t == current) end_thread(argument(c, 1));
    if (t && !t->finished) {
        t->finished = true, t->code = argument(c, 1);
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
    if (t && t->suspended) --t->suspended;
    show_suspended(t);
}
static void bridge_SuspendThread(Cpu *c)
{
    Thread *t = thread_of(argument(c, 0));
    finish(c, t ? static_cast<uint32_t>(t->suspended++) : 0xffffffffu, 1);
    show_suspended(t);
    if (t == current) schedule();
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
template <int Arguments> static void wait_for_one(Cpu *c)
{
    HANDLE object = argument(c, 0) ? object_of(argument(c, 0)) : nullptr;
    HANDLE kept = nullptr;
    if (object) DuplicateHandle(GetCurrentProcess(), object, GetCurrentProcess(), &kept, 0, FALSE, DUPLICATE_SAME_ACCESS);
    HANDLE waiting = kept ? kept : object;
    DWORD result = waiting ? WAIT_TIMEOUT : WAIT_FAILED;
    if (waiting)
        guest_wait([&] { return (result = WaitForSingleObject(waiting, 0)) != WAIT_TIMEOUT; }, argument(c, 1), {nullptr, argument(c, 0), 0, object});
    if (kept) CloseHandle(kept);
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
    guest_wait([&] { return (result = WaitForMultipleObjects(static_cast<DWORD>(objects.size()), objects.data(), all, 0)) != WAIT_TIMEOUT; }, argument(c, 3),
               {all ? "all of %u objects, the first of them 0x%x" : "one of %u objects, the first of them 0x%x", argument(c, 0), argument(c, 0) ? M32(argument(c, 1)) : 0});
    for (HANDLE copy : kept) CloseHandle(copy);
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
static bool run_apcs()
{
    if (current->apcs.empty()) return false;
    auto pending = std::move(current->apcs);
    current->apcs.clear();
    for (const Thread::Apc &apc : pending) {
        if (!apc.function) continue;
        const uint32_t arguments[] = {apc.data};
        guest_callback(apc.function, arguments, 1);
    }
    return true;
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
        if (!current->apcs.empty()) completed = run_apcs();
        else if (milliseconds) {
            Thread *self = current;
            if (guest_wait([self] { return !self->apcs.empty(); }, milliseconds, {"its sleep to end, or a call from another thread"})) completed = run_apcs();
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
    t->apcs.push_back({argument(c, 0), argument(c, 2)});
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
    OWN(CreateThread), OWN(_beginthread), OWN(ExitThread), OWN(FreeLibraryAndExitThread), OWN(TerminateThread), OWN(GetExitCodeThread), OWN(ResumeThread),
    OWN(SuspendThread), OWN(SetThreadPriority), OWN(GetThreadPriority), OWN(DuplicateHandle), {"WaitForSingleObject", wait_for_one<2>},
    {"WaitForSingleObjectEx", wait_for_one<3>}, {"WaitForMultipleObjects", wait_for_many<4>}, {"WaitForMultipleObjectsEx", wait_for_many<5>},
    OWN(MsgWaitForMultipleObjects), {"Sleep", sleep_for<1>}, {"SleepEx", bridge_SleepEx}, OWN(QueueUserAPC), OWN(SwitchToThread),
    {"InitializeCriticalSection", bridge_InitializeCriticalSection<1>}, {"InitializeCriticalSectionAndSpinCount", bridge_InitializeCriticalSection<2>},
    {"InitializeCriticalSectionEx", bridge_InitializeCriticalSection<3>}, {"DeleteCriticalSection", bridge_InitializeCriticalSection<1>},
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
