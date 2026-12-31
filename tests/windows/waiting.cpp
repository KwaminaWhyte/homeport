// A program that waits by going round and round leaves the processor alone, still sees at once what it waits for, and a
// loop that works is not held up. Each kind of loop says how much processor time it took.
#include "report.h"

API int __stdcall GetProcessTimes(HANDLE, long long *, long long *, long long *, long long *);
API int __stdcall QueryPerformanceCounter(long long *);
API int __stdcall SwitchToThread();
API u32 __stdcall timeGetTime();
API u32 __stdcall GetEnvironmentVariableA(const char *, char *, u32);
#define NOINLINE __declspec(noinline)

static volatile u32 flag, turn;
static u32 __stdcall sets_flag(void *after) { return Sleep((u32)after), flag = 1, 0; }

static u32 processor_time() // in microseconds
{
    long long made, ended, kernel, user;
    GetProcessTimes((HANDLE)-1, &made, &ended, &kernel, &user);
    return (u32)((u32)(kernel + user) / 10);
}
static u32 microseconds()
{
    long long now;
    QueryPerformanceCounter(&now);
    return (u32)now / 10;
}

NOINLINE static void pause_for_flag() { while (!flag) __builtin_ia32_pause(); }
NOINLINE static void look_at_flag() { while (!flag) { } }
NOINLINE static void pause_for_clock() { u32 began = microseconds(); while (microseconds() - began < 200000) __builtin_ia32_pause(); }
NOINLINE static void watch_clock() { u32 began = timeGetTime(); while (timeGetTime() - began < 200) { } }
NOINLINE static void watch_fine_clock() { long long began, now; QueryPerformanceCounter(&began); do QueryPerformanceCounter(&now); while ((u32)(now - began) < 2000000u); }
NOINLINE static void sleep_for_flag() { while (!flag) Sleep(0); }
NOINLINE static void switch_for_flag() { while (!flag) SwitchToThread(); }

// Virtual time only moves when the program rests, after a number of rounds that takes a slow Mac longer: there the limit only finds
// a loop that hardly ever rests.
static bool time_is_virtual()
{
    char clock[16] = "";
    GetEnvironmentVariableA("TEST_CLOCK", clock, sizeof clock);
    return clock[0] == 'v';
}
static u32 most_processor_time() { return time_is_virtual() ? 1000000 : 100000; }

static void waits(const char *what, void (*wait)(), bool thread)
{
    flag = 0;
    HANDLE t = thread ? CreateThread(nullptr, 0, sets_flag, (void *)200, 0, nullptr) : nullptr;
    u32 before = processor_time(), began = GetTickCount();
    wait();
    u32 took = GetTickCount() - began, used = processor_time() - before;
    if (t) WaitForSingleObject(t, FOREVER), CloseHandle(t);
    say_number("processor time, us: ", used);
    say(what, took >= 199 && used < most_processor_time());
}

// Two threads that hand a number to each other, as locks that spin do.
enum { HANDED = 20000 };
static u32 __stdcall gives_back(void *)
{
    for (u32 i = 0; i < HANDED; ++i) {
        while (turn != i * 2 + 1) __builtin_ia32_pause();
        turn = i * 2 + 2;
    }
    return 0;
}
static void hand_over()
{
    turn = 0;
    HANDLE t = CreateThread(nullptr, 0, gives_back, nullptr, 0, nullptr);
    u32 began = microseconds();
    for (u32 i = 0; i < HANDED; ++i) {
        turn = i * 2 + 1;
        while (turn != i * 2 + 2) __builtin_ia32_pause();
    }
    say_number("20,000 there and back, us: ", microseconds() - began);
    say("two threads that wait for each other", turn == HANDED * 2);
    WaitForSingleObject(t, FOREVER);
}

// The processor's own clock. How fast it counts is measured first, as programs do.
static u32 ticks_in_20;
NOINLINE static void watch_processor_clock() { unsigned long long began = __builtin_ia32_rdtsc(); while (__builtin_ia32_rdtsc() - began < (unsigned long long)ticks_in_20 * 11) { } }
static void measure_processor_clock()
{
    unsigned long long began = __builtin_ia32_rdtsc();
    Sleep(20);
    ticks_in_20 = (u32)(__builtin_ia32_rdtsc() - began);
}

// Looks at the clock after each piece of work: that is no waiting.
static u32 numbers[256];
NOINLINE static u32 work(u32 seed) { for (u32 &n : numbers) n = n * 31 + (seed ^= n >> 3); return seed; }
static void working()
{
    u32 before = processor_time(), began = timeGetTime(), seed = 1, pieces = 0;
    while (timeGetTime() - began < 200) seed = work(seed), ++pieces;
    say_number("pieces of work: ", pieces);
    say_number("processor time, us: ", processor_time() - before);
    say("a loop that works goes on", seed != 0 && pieces > 10000);
}

// Threads that wait in ways of their own, with a call or a locked instruction in the loop. Nobody can be sure that such a loop only waits, but
// they must not take the time of the one thread that works.
static volatile long held = 1;
NOINLINE static bool is_set() { return flag != 0; }
static u32 __stdcall asks_a_function(void *) { while (!is_set()) { } return 0; }
static u32 __stdcall tries_a_lock(void *) { while (!__sync_bool_compare_and_swap(&held, 0, 1)) { } return held = 0; }
static u32 time_for_work()
{
    u32 began = microseconds(), seed = 1;
    for (int i = 0; i < 400000; ++i) seed = work(seed);
    return seed ? microseconds() - began : 0;
}
static void beside_others_that_wait()
{
    flag = 0;
    u32 alone = time_for_work();
    HANDLE all[4];
    for (int i = 0; i < 4; ++i) all[i] = CreateThread(nullptr, 0, i & 1 ? tries_a_lock : asks_a_function, nullptr, 0, nullptr);
    Sleep(1);
    u32 beside = time_for_work();
    flag = 1, held = 0;
    for (HANDLE t : all) WaitForSingleObject(t, FOREVER), CloseHandle(t);
    say_number("work alone, us: ", alone);
    say_number("beside four that wait, us: ", beside);
    say("threads that wait in ways of their own leave the time to the one that works", time_is_virtual() || beside < alone * 4);
}

extern "C" void __stdcall start()
{
    measure_processor_clock();
    waits("pause until a variable changes", pause_for_flag, true);
    waits("look at a variable until it changes", look_at_flag, true);
    waits("pause until the time has come", pause_for_clock, false);
    waits("look at the clock until then", watch_clock, false);
    waits("look at the fine clock until then", watch_fine_clock, false);
    waits("look at the processor's clock until then", watch_processor_clock, false);
    waits("sleep for no time until a variable changes", sleep_for_flag, true);
    waits("let others run until a variable changes", switch_for_flag, true);
    hand_over();
    working();
    beside_others_that_wait();
    ExitProcess(failures);
}
