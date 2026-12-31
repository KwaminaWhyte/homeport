// How the program's threads take turns, for both machines. threads.cpp and threads64.cpp each say what theirs is before they
// include this: Machine has its registers, a Word holds one of them or an address.
#include "../../kit/src/window/clock.h"
#include "../../kit/src/platform/posix/processes.h"
#include "sent_messages.h"

#include <sanitizer/asan_interface.h>
#include <algorithm>
#include <atomic>
#include <cstring>
#include <functional>
#include <mach/mach.h>
#include <map>
#include <memory>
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

static uint32_t caller_of(const Machine &cpu); // where the program made its last call, for reports
static void machine_ends(Machine *cpu); // gives back what the program's memory has for a thread
static Word new_stack(Word size); // for the program, with room below it to notice when it is used up; 0 when there is none

enum { HOST_STACK = 8 << 20, GUEST_STACK = 1 << 20, ROUNDS = 50000, FEW_ROUNDS = 2000, SOON = 1000, STILL_RUNNING = 259 };
static const uint64_t NEVER = UINT64_MAX;

// What a thread runs on. It has one of its own, and can make more of them and go from one to another (SwitchToFiber).
struct Fiber {
    Machine cpu = {};
    void *host_place = nullptr, *host_stack = nullptr, *fake_stack = nullptr;
    Word stack = 0, stack_size = 0, start = 0;
    Word block = 0; // what the program knows it by: its parameter, handler list and stack limits, as on Windows
    std::vector<Word> own; // FlsSetValue
};
struct Sent {
    std::function<LRESULT()> handle;
    LRESULT result = 0;
    bool done = false;
};
struct Thread {
    Fiber *fiber = nullptr;
    uint32_t id = 0, code = STILL_RUNNING;
    int suspended = 0, priority = 0;
    bool finished = false, woken = false, helper = false, outside = false, over = false;
    DWORD error = 0;
    HANDLE handle = nullptr; // an event that is set when the thread ends
    std::u16string name; // SetThreadDescription
    std::function<bool()> ready;
    uint64_t deadline = NEVER;
    std::function<uint32_t()> run;
    std::deque<ThreadMessage> messages;
    struct Call { Word function; std::vector<Word> arguments; std::function<bool(bool)> still = {}; }; // see thread_call_later
    std::deque<Call> calls; // for when it waits and may be interrupted
    WaitPlace *place = nullptr;
    std::deque<std::shared_ptr<Sent>> sent; // to its windows
    std::vector<std::shared_ptr<Sent>> handling; // the last one is the one it is at
    Word at_slice[std::extent_v<decltype(Machine::looked_with)>] = {}; // its registers when its last turn was over, and
    unsigned same_slices = 0;                                          // how often they were the same again
    bool watches_clock = false;                                        // see processor_ticks

    // For own_threads.h.
    enum { HERE, AWAY, LOST }; // outside the program's code: AWAY still has the turn, LOST has not
    std::atomic<int> where = HERE;
    std::atomic<uint64_t> journeys = 0;
    pthread_cond_t called = PTHREAD_COND_INITIALIZER;
    bool turn = false, asks = false, looks = false, foreign = false; // looks: it has the turn to find out who can run
    bool gone = false; // its thread of the Mac has left, and touches none of this any more
    std::atomic<mach_port_t> mac = 0; // that thread, once it runs
    void (*begins)() = nullptr;
};

static void end_fiber_block(Fiber *f);

extern "C" void (*kit_handle_gone)(HANDLE handle); // the kit's: nothing refers to the object of this handle any more
extern "C" int64_t rr95_timers_left(void); // the kit's: nanoseconds until the first waitable timer goes off
extern "C" const char *rr95_object_wait_words(HANDLE handle);
static uint64_t switches;
static Fiber main_fiber;
static Thread main_thread = {.fiber = &main_fiber}, *current = &main_thread;
static std::vector<Thread *> threads = {&main_thread};
static const bool main_has_place = (wait_running(main_thread.place = wait_place_for(0x104, false)), true);
static const bool take_turns = kit_threads_take_turns = true;
static std::vector<void *> spare_host_stacks;
static std::vector<std::pair<Word, Word>> spare_stacks;
static std::map<HANDLE, Thread *> by_handle;
static std::map<Word, Fiber *> fibers; // by their blocks

Machine *guest_cpu() { return &current->fiber->cpu; }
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
    char *main_bottom = static_cast<char *>(pthread_get_stackaddr_np(pthread_self())) - pthread_get_stacksize_np(pthread_self());
    (void)ends;
    SWITCH_BEGIN(ends ? nullptr : &before->fake_stack, next->host_stack ? next->host_stack : main_bottom,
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

static bool can_run(Thread *t);
static void schedule();
#include "own_threads.h"

// A thread that ended leaves its exit code behind, for as long as the program has a handle to it.
static void thread_goes(Thread *t)
{
    if (t == &main_thread) return;
    if (own_threads && !t->gone) return;
    if (t->fiber != &main_fiber) delete t->fiber;
    delete t;
}
static void handle_gone(HANDLE handle)
{
    if (own_threads ? mine.t != current : !pthread_main_np()) return; // one of the kit's own objects: the program's are let go by the one that has the turn
    auto found = by_handle.find(handle);
    if (found == by_handle.end()) return;
    Thread *t = found->second;
    by_handle.erase(found);
    if (t->over) thread_goes(t);
}
static const bool hears_of_handles = (kit_handle_gone = handle_gone, true);
static void thread_is_over(Thread *t)
{
    if (own_threads && !t->gone) return wait_place_done(t->place); // terminated: its thread of the Mac still sleeps on all this
    give_stacks_back(t->fiber);
    wait_place_done(std::exchange(t->place, nullptr));
    machine_ends(&t->fiber->cpu);
    if (t->fiber->block) end_fiber_block(t->fiber); // nobody can go to the fiber that it ended in
    t->run = nullptr, t->ready = nullptr;
    t->over = true;
    if (HANDLE own = std::exchange(t->handle, nullptr)) CloseHandle(own); // the last one, unless the program has others: then handle_gone does the rest
    else thread_goes(t);
}

static void switch_to(Thread *next)
{
    if (next == current) return;
    Thread *before = current;
    before->error = GetLastError();
    ++switches;
    if (own_threads) hand_over(before, next);
    else {
        current = next;
        wait_running(next->place);
        change_stack(before->fiber, next->fiber, before->finished);
    }
    SetLastError(current->error);
    for (size_t i = threads.size(); i--;) {
        Thread *t = threads[i];
        if (!t->finished || t == current) continue;
        threads.erase(threads.begin() + static_cast<ptrdiff_t>(i));
        thread_is_over(t);
        if (threads.size() == 1) kit_other_threads = nullptr;
    }
}

static bool can_run(Thread *t)
{
    if (t->finished || t->suspended || (turns_held && stopped_by_others(t))) return false;
    if (t->where == Thread::LOST) return t->asks;
    if (!t->ready) return true;
    Thread *looking = current;
    current = t; // a mutex wants to know who takes it
    t->woken = t->ready();
    current = looking;
    if (!t->woken && (t->deadline == NEVER || kit_ticks() < t->deadline)) return false;
    t->ready = nullptr;
    return true;
}

// Nobody can run for now.
static void rest_a_while()
{
    if (!own_threads) return void(usleep(1000));
    pthread_mutex_lock(&turn_lock);
    if (!asking || turns_held) sleep_for(&somebody_asks, 1000); // who asks while it is stopped goes on asking
    pthread_mutex_unlock(&turn_lock);
}

// Goes to the next thread that can run, which may be this one. When none can, time passes.
static void schedule()
{
    size_t first_try = 1; // the next one; who only has the turn to look for others is the first to be asked
    for (int idle = 0;; ++idle) {
        settle_foreign();
        size_t at = 0;
        while (at < threads.size() && threads[at] != current) ++at;
        for (size_t i = std::exchange(first_try, 1); i <= threads.size(); ++i) {
            Thread *next = threads[(at + i) % threads.size()];
            if (!can_run(next)) continue;
            switch_to(next);
            if (!std::exchange(current->looks, false)) return;
            first_try = 0;
            break;
        }
        uint64_t first = NEVER;
        bool outside = kit_processes_running() > 0; // another program of the game may end, or write what one waits for
        for (Thread *t : threads) {
            if (t->where == Thread::LOST) outside |= !t->foreign; // it comes back when it likes
            else if (!t->finished && !t->suspended) first = std::min(first, t->deadline), outside |= t->outside;
        }
        if (int64_t left = rr95_timers_left(); left != INT64_MAX) first = std::min(first, kit_ticks() + static_cast<uint64_t>(left + 999999) / 1000000);
        if (kit_clock_step && kit_clock_is_virtual()) first = std::min(first, kit_ticks() + static_cast<uint64_t>(kit_clock_step)); // a sound may set an event
        if (outside) {
            rest_a_while();
            if (first != NEVER) kit_clock_advance(std::min(first, kit_ticks() + 10));
            continue;
        }
        if (first != NEVER && kit_clock_advance(first)) continue;
        if (first == NEVER && idle > 10000) guest_stop("all its threads wait for each other");
        rest_a_while(); // the Mac may have something for one of them, such as the end of a sound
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
    wait_begins(current->place, in_words(wait), milliseconds, caller_of(current->fiber->cpu));
    schedule();
    wait_ends(current->place);
    return current->woken;
}

void thread_call_later(uint32_t thread, Word function, std::vector<Word> arguments, std::function<bool(bool)> still)
{
    for (Thread *t : threads) if ((t->id ? t->id : 0x104) == thread && !t->finished) return t->calls.push_back({function, std::move(arguments), std::move(still)});
}
static bool is_called(Thread *t)
{
    auto &calls = t->calls;
    calls.erase(std::remove_if(calls.begin(), calls.end(), [](const Thread::Call &call) { return call.still && !call.still(false); }), calls.end());
    return !t->calls.empty();
}
// Visual C++'s way to name a thread, which debuggers know, is an exception with this number. 0xffffffff: the one that raises it.
void thread_named(uint32_t id, const char *name)
{
    for (Thread *t : threads) if ((id == 0xffffffff ? t == current : t->id == id) && !t->finished) wait_place_named(t->place, name);
}
// GetCurrentThread's own handle, or OpenThread's.
static HANDLE handle_for(Thread *t)
{
    if (!t->handle) t->handle = CreateEventA(nullptr, TRUE, FALSE, nullptr), by_handle[t->handle] = t;
    HANDLE copy = nullptr;
    return DuplicateHandle(GetCurrentProcess(), t->handle, GetCurrentProcess(), &copy, 0, FALSE, DUPLICATE_SAME_ACCESS) ? copy : nullptr;
}
static HANDLE open_thread(uint32_t id)
{
    for (Thread *t : threads) if ((t->id ? t->id : 0x104) == id && !t->finished) return handle_for(t);
    return SetLastError(ERROR_INVALID_PARAMETER), nullptr;
}
std::vector<uint32_t> thread_numbers()
{
    std::vector<uint32_t> all;
    for (Thread *t : threads) if (!t->finished && !t->helper) all.push_back(t->id ? t->id : 0x104);
    return all;
}
void guest_each_thread(void (*tell)(Machine *cpu))
{
    for (Thread *t : threads) if (!t->finished) tell(&t->fiber->cpu);
}
std::function<bool()> thread_is_called() { return [self = current] { return is_called(self); }; }

void guest_waits_outside(bool outside) { current->outside = outside; }

// A new thread begins on Windows while the one that made it goes on, as another processor has time for it. Here that one goes on a little,
// so that it can keep the handle, and then the new one has its first turn, well before a whole turn is over.
[[maybe_unused]] static void soon(Machine *c) { c->budget = std::min<int32_t>(c->budget, SOON); }

static bool let_others_run();
static void rest();

// A turn is over with every register as it was when the last one was: the thread goes round and round, and waits for something in a way
// that guest_look cannot be sure of, with calls or locked instructions in its loop. On Windows it would have a processor to itself. Here
// it would take as much time as a thread that works, so its turns become short. A wrong guess costs it time and nothing else.
static bool goes_round(const Machine *c)
{
    Word registers[std::extent_v<decltype(c->looked_with)>]; // they come first
    std::memcpy(registers, c, sizeof registers);
    const bool same = !std::memcmp(registers, current->at_slice, sizeof registers);
    std::memcpy(current->at_slice, registers, sizeof registers);
    current->same_slices = same ? current->same_slices + 1 : 0;
    return current->same_slices > 1;
}

void guest_slice(Machine *c)
{
    static unsigned alone;
    c->budget = ROUNDS, c->looked_from = 0;
    if (threads.size() < 2 || turns_held) return;
    if (std::exchange(current->watches_clock, false)) {
        if (!let_others_run()) rest();
        return;
    }
    if (!kit_clock_is_virtual() && goes_round(c)) c->budget = FEW_ROUNDS;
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
    if (threads.size() > 1 && !turns_held) schedule();
    return switches != before;
}
// Resting is no waiting: the thread keeps the turn, and a program that goes round for ever still gets its freeze report.
static void rest()
{
    static const timespec moment = {0, 30000}; // 50 microseconds, as macOS keeps it
    nanosleep(&moment, nullptr);
}

// The processor's clock, for rdtsc. When one place reads it again and again with hardly anything between, it waits for the time to come.
// The program's registers are not in c here, so others get their turn at the end of the loop's round, which is near.
static uint64_t processor_ticks(const void *from)
{
    static const void *last;
    static unsigned count;
    static uint64_t since;
    enum { READS = 256, NANOSECONDS_EACH = 60 };
    if (!kit_clock_is_virtual() && !turns_held) {
        if (from != last) last = from, count = 0;
        if (!count++) since = kit_ticks_ns();
        else if (count > READS) {
            count = 0;
            if (kit_ticks_ns() - since < static_cast<uint64_t>(READS) * NANOSECONDS_EACH) {
                if (threads.size() < 2) rest();
                else current->watches_clock = true, current->fiber->cpu.budget = 0;
            }
        }
    }
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return static_cast<uint64_t>(now.QuadPart) * 200;
}

// 64 times `pause`. In between a program may have worked, so a rest needs them close together.
void guest_pause(Machine *c)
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
void guest_look(Machine *c, Word loop)
{
    Word registers[std::extent_v<decltype(c->looked_with)>]; // they come first
    std::memcpy(registers, c, sizeof registers);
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

// The kit is about to wait. False when no other thread wants the time.
static int others_run(uint64_t until)
{
    uint64_t now = kit_ticks();
    if (until > now) {
        guest_wait([self = current] { return !self->sent.empty(); }, static_cast<uint32_t>(until - now), {"time to pass, or a message"});
        return 1;
    }
    uint64_t before = switches;
    schedule();
    return switches != before;
}

// -- Messages to windows of other threads: sent_messages.h ------------------------------------------------

static void handle_sent()
{
    while (!current->sent.empty()) {
        const std::shared_ptr<Sent> sent = current->sent.front();
        current->sent.pop_front();
        current->handling.push_back(sent);
        const LRESULT result = sent->handle();
        current->handling.pop_back();
        if (!sent->done) sent->result = result, sent->done = true;
    }
}
static const bool handles_sent = (kit_handle_sent = handle_sent, true);

static bool has_ended(uint32_t id)
{
    return std::none_of(threads.begin(), threads.end(), [id](const Thread *t) { return t->id == id && !t->finished; });
}
static std::pair<Thread *, std::shared_ptr<Sent>> send_to(DWORD thread, std::function<LRESULT()> handle)
{
    for (Thread *t : threads) {
        if (t->id != thread || t->finished) continue;
        t->sent.push_back(std::make_shared<Sent>(Sent{std::move(handle)}));
        return {t, t->sent.back()};
    }
    return {};
}
void thread_handles_later(DWORD thread, std::function<LRESULT()> handle) { send_to(thread, std::move(handle)); }
bool thread_handles(DWORD thread, std::function<LRESULT()> handle, LRESULT *result, uint32_t milliseconds, bool blocks)
{
    const auto [to, sent] = send_to(thread, std::move(handle));
    if (!to) return false;
    const uint64_t end = milliseconds == INFINITE ? NEVER : kit_ticks() + milliseconds;
    while (!sent->done) {
        if (!blocks) handle_sent();
        const uint64_t now = kit_ticks();
        if (sent->done) break;
        if (has_ended(thread)) return false;
        if (now >= end) {
            if (const auto at = std::find(to->sent.begin(), to->sent.end(), sent); at != to->sent.end()) to->sent.erase(at);
            return false;
        }
        guest_wait([sent = sent, self = current, thread, blocks] { return sent->done || has_ended(thread) || (!blocks && !self->sent.empty()); },
                   end == NEVER ? INFINITE : static_cast<uint32_t>(end - now), {"thread 0x%x to look for messages, as it sent one to a window of that", thread});
    }
    return *result = sent->result, true;
}
bool thread_replies(LRESULT result)
{
    if (current->handling.empty()) return false;
    Sent &sent = *current->handling.back();
    if (!sent.done) sent.result = result, sent.done = true;
    return true;
}
bool thread_was_sent(bool *replied) { return !current->handling.empty() && (*replied = current->handling.back()->done, true); }

// Both stacks, with `begins` as the first thing that runs on them. Without it: the program's only.
static Fiber *make_fiber(Word stack_size, void (*begins)())
{
    auto f = new Fiber;
    f->stack_size = std::max<Word>(GUEST_STACK, (stack_size + 0xffff) & ~static_cast<Word>(0xffff));
    for (size_t i = 0; i < spare_stacks.size() && !f->stack; ++i) {
        if (spare_stacks[i].second != f->stack_size) continue;
        f->stack = spare_stacks[i].first;
        spare_stacks.erase(spare_stacks.begin() + static_cast<ptrdiff_t>(i));
    }
    if (!f->stack) f->stack = new_stack(f->stack_size);
    if (!f->stack) guest_stop("no room for another thread");
    if (!begins) return f;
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
