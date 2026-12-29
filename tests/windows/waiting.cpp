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
static u32 most_processor_time()
{
    char clock[16] = "";
    GetEnvironmentVariableA("TEST_CLOCK", clock, sizeof clock);
    return clock[0] == 'v' ? 1000000 : 100000;
}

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

extern "C" void __stdcall start()
{
    waits("pause until a variable changes", pause_for_flag, true);
    waits("look at a variable until it changes", look_at_flag, true);
    waits("pause until the time has come", pause_for_clock, false);
    waits("look at the clock until then", watch_clock, false);
    waits("look at the fine clock until then", watch_fine_clock, false);
    waits("sleep for no time until a variable changes", sleep_for_flag, true);
    waits("let others run until a variable changes", switch_for_flag, true);
    hand_over();
    working();
    ExitProcess(failures);
}
