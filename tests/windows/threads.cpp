// A 32-bit Windows program that uses threads and exceptions in the ways games do. Its exit code is the number of failures.
#include "report.h"

typedef unsigned int u32ptr;
struct WndClassA { u32 style; void *proc; int class_extra, window_extra; void *instance, *icon, *cursor, *background; const char *menu_name, *class_name; };
API int __stdcall PostMessageA(HANDLE, u32, u32, u32);
API int __stdcall PeekMessageA(Message *, HANDLE, u32, u32, u32);
API int __stdcall DispatchMessageA(const Message *);
API int __stdcall DefWindowProcA(HANDLE, u32, u32, u32);
API int __stdcall DestroyWindow(HANDLE);
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API u32 __stdcall RegisterClassA(const WndClassA *);
API void *__cdecl _beginthread(void (__cdecl *)(void *), u32, void *);
#define NOINLINE __declspec(noinline)

// Threads
static Lock lock;
static volatile u32 total, flag;
static u32 __stdcall add_many(void *)
{
    for (int i = 0; i < 100000; ++i) {
        EnterCriticalSection(&lock);
        u32 before = total;
        for (volatile int wait = 0; wait < 3; ++wait) {}
        total = before + 1;
        LeaveCriticalSection(&lock);
    }
    return 7;
}
static void counting()
{
    InitializeCriticalSection(&lock);
    HANDLE threads[4];
    u32 ids[4], code = 0;
    for (int i = 0; i < 4; ++i) threads[i] = CreateThread(nullptr, 0, add_many, nullptr, 0, &ids[i]);
    say("wait for all", WaitForMultipleObjects(4, threads, 1, FOREVER) == 0);
    say("four threads share a lock", total == 400000);
    say("exit code", GetExitCodeThread(threads[2], &code) && code == 7);
    say("different ids", ids[0] != ids[1] && ids[1] != ids[2] && ids[0] != GetCurrentThreadId());
    for (HANDLE t : threads) CloseHandle(t);
}
static u32 __stdcall raise_flag(void *) { flag = 1; return 0; }
static void spinning()
{
    HANDLE t = CreateThread(nullptr, 0, raise_flag, nullptr, 0, nullptr);
    while (!flag) {}
    say("a loop that only looks at a variable", true);
    WaitForSingleObject(t, FOREVER);
}
// A thread that takes a lock, leaves, and takes it again at once must let a waiter have it: Windows preempts it, and the
// kit's threads only give way where the program waits or its turn ends.
static Lock spin_lock;
static volatile u32 lock_set;
static u32 __stdcall lock_and_set(void *)
{
    EnterCriticalSection(&spin_lock);
    lock_set = 1;
    LeaveCriticalSection(&spin_lock);
    return 0;
}
static void spinning_lock()
{
    InitializeCriticalSection(&spin_lock);
    lock_set = 0;
    HANDLE t = CreateThread(nullptr, 0, lock_and_set, nullptr, 0, nullptr);
    for (;;) {
        EnterCriticalSection(&spin_lock);
        if (lock_set) {
            LeaveCriticalSection(&spin_lock);
            break;
        }
        LeaveCriticalSection(&spin_lock);
    }
    WaitForSingleObject(t, FOREVER);
    CloseHandle(t);
    say("a lock taken again and again lets the next thread take it", lock_set == 1);
}
static void first_turn() // it comes soon, and still after the thread that makes the new one could keep its handle
{
    bool kept = true, begun = true;
    for (int i = 0; i < 4; ++i) {
        flag = 0;
        HANDLE t = CreateThread(nullptr, 0, raise_flag, nullptr, 0, nullptr);
        kept &= !flag;
        for (volatile int round = 0; round < 5000; ++round) {}
        begun &= flag == 1;
        WaitForSingleObject(t, FOREVER);
        CloseHandle(t);
    }
    say("a new thread begins soon", kept && begun);
}
static HANDLE ping, pong, gate, never;
static u32 __stdcall answer(void *)
{
    for (int i = 0; i < 1000; ++i) {
        WaitForSingleObject(ping, FOREVER);
        ++total;
        SetEvent(pong);
    }
    ExitThread(42);
}
static u32 __stdcall mutex_holder(void *m)
{
    WaitForSingleObject(m, FOREVER);
    SetEvent(gate);
    Sleep(30);
    ReleaseMutex(m);
    return 0;
}
static void timers()
{
    long long due = -300000; // 30 ms from now
    HANDLE once = CreateWaitableTimerA(nullptr, 0, nullptr), again = CreateWaitableTimerA(nullptr, 1, nullptr);
    say("a timer not set", WaitForSingleObject(once, 0) == TIMED_OUT);
    u32 start = GetTickCount();
    say("SetWaitableTimer", SetWaitableTimer(once, &due, 0, nullptr, nullptr, 0));
    say("not yet", WaitForSingleObject(once, 5) == TIMED_OUT);
    HANDLE both[2] = {again, once};
    say("the wait ends when it goes off", WaitForMultipleObjects(2, both, 0, FOREVER) == 1 && GetTickCount() - start >= 29 && GetTickCount() - start < 250);
    say("it goes off once", WaitForSingleObject(once, 40) == TIMED_OUT);
    start = GetTickCount();
    SetWaitableTimer(once, &due, 20, nullptr, nullptr, 0);
    bool each = true;
    for (int i = 0; i < 4; ++i) each &= WaitForSingleObject(once, FOREVER) == 0;
    say("one that repeats", each && GetTickCount() - start >= 88 && GetTickCount() - start < 500);
    say("CancelWaitableTimer", CancelWaitableTimer(once) && WaitForSingleObject(once, 60) == TIMED_OUT);
    due = 1; // a date long ago
    SetWaitableTimer(again, &due, 0, nullptr, nullptr, 0);
    say("one set by hand stays on", WaitForSingleObject(again, FOREVER) == 0 && WaitForSingleObject(again, 0) == 0);
    CloseHandle(once), CloseHandle(again);
}
static void waiting()
{
    ping = CreateEventA(nullptr, 0, 0, nullptr), pong = CreateEventA(nullptr, 0, 0, nullptr), gate = CreateEventA(nullptr, 1, 0, nullptr);
    never = CreateEventA(nullptr, 0, 0, nullptr);
    total = 0;
    u32 code = 0;
    HANDLE t = CreateThread(nullptr, 0, answer, nullptr, 4, nullptr);
    say("made suspended", WaitForSingleObject(t, 20) == TIMED_OUT && ResumeThread(t) == 1);
    bool in_step = true;
    for (u32 i = 0; i < 1000; ++i) {
        SetEvent(ping);
        WaitForSingleObject(pong, FOREVER);
        in_step &= total == i + 1;
    }
    say("events in step", in_step);
    WaitForSingleObject(t, FOREVER);
    say("ExitThread", GetExitCodeThread(t, &code) && code == 42);
    u32 start = GetTickCount();
    HANDLE both[2] = {never, never};
    say("time runs out", WaitForMultipleObjects(2, both, 0, 50) == TIMED_OUT && GetTickCount() - start >= 50);
    HANDLE any[2] = {never, gate};
    HANDLE m = CreateMutexA(nullptr, 0, nullptr), holder = CreateThread(nullptr, 0, mutex_holder, m, 0, nullptr);
    say("wait for any", WaitForMultipleObjects(2, any, 0, FOREVER) == 1);
    say("mutex is held", WaitForSingleObject(m, 0) == TIMED_OUT);
    say("mutex is let go", WaitForSingleObject(m, FOREVER) == 0 && WaitForSingleObject(m, 0) == 0);
    WaitForSingleObject(holder, FOREVER);
    HANDLE s = CreateSemaphoreA(nullptr, 2, 5, nullptr);
    say("semaphore", !WaitForSingleObject(s, 0) && !WaitForSingleObject(s, 0) && WaitForSingleObject(s, 0) == TIMED_OUT && ReleaseSemaphore(s, 1, nullptr) &&
                         !WaitForSingleObject(s, 0));
}
static __declspec(thread) int own = 5;
static u32 slot;
static u32 __stdcall own_things(void *result)
{
    bool fresh = own == 5 && !TlsGetValue(slot);
    own = 9;
    TlsSetValue(slot, (void *)9);
    SetLastError(99);
    Sleep(5);
    *(bool *)result = fresh && own == 9 && TlsGetValue(slot) == (void *)9 && (SetLastError(99), Sleep(5), GetLastError() == 99);
    return 0;
}
static void storage()
{
    slot = TlsAlloc();
    own = 6;
    TlsSetValue(slot, (void *)6);
    bool theirs = false;
    HANDLE t = CreateThread(nullptr, 0, own_things, &theirs, 0, nullptr);
    SetLastError(11);
    bool error = GetLastError() == 11;
    WaitForSingleObject(t, FOREVER);
    say("each thread has its own variables", theirs && own == 6 && TlsGetValue(slot) == (void *)6 && error);
}
static u32 srw, ready_condition;
static volatile u32 stock;
static u32 __stdcall producer(void *)
{
    for (int i = 0; i < 200; ++i) {
        AcquireSRWLockExclusive(&srw);
        ++stock;
        ReleaseSRWLockExclusive(&srw);
        WakeAllConditionVariable(&ready_condition);
        if (i % 50 == 0) Sleep(1);
    }
    return 0;
}
static volatile u32 apc_data, apc_count;
static void __stdcall apc_ran(u32 data) { apc_data = data; ++apc_count; }
static u32 __stdcall apc_waiter(void *)
{
    while (!apc_count) SleepEx(1000, 1);
    return 0;
}
static void apcs()
{
    apc_data = 0, apc_count = 0;
    HANDLE t = CreateThread(nullptr, 0, apc_waiter, nullptr, 0, nullptr);
    Sleep(5);
    say("QueueUserAPC", QueueUserAPC(apc_ran, t, 1234) && WaitForSingleObject(t, 1000) == 0 && apc_count == 1 && apc_data == 1234);
    CloseHandle(t);
}
static void conditions()
{
    HANDLE t = CreateThread(nullptr, 0, producer, nullptr, 0, nullptr);
    u32 taken = 0;
    AcquireSRWLockExclusive(&srw);
    while (taken < 200) {
        while (!stock) SleepConditionVariableSRW(&ready_condition, &srw, FOREVER, 0);
        taken += stock;
        stock = 0;
    }
    ReleaseSRWLockExclusive(&srw);
    WaitForSingleObject(t, FOREVER);
    say("condition variable", taken == 200);
}
static u32 __stdcall letters(void *sum)
{
    Message m;
    while (GetMessageA(&m, nullptr, 0, 0)) *(u32 *)sum += m.wparam;
    return m.wparam;
}
static volatile u32 rings;
static void __stdcall ring(u32, u32, u32 user, u32, u32) { rings += user; }
static volatile u32 begin_value;
static void __cdecl begin_body(void *value) { begin_value = (u32)(u32ptr)value; }
static void beginthreads()
{
    HANDLE thread = (HANDLE)_beginthread(begin_body, 0, (void *)42);
    say("_beginthread", thread && thread != (HANDLE)(u32ptr)-1);
    say("_beginthread ends and its handle is set", thread && WaitForSingleObject(thread, FOREVER) == 0 && begin_value == 42);
    if (thread) CloseHandle(thread);
}
// A window made on another thread takes its messages there, not on the main thread.
static HANDLE shared_window, window_made, window_message;
static volatile u32 window_sum;
static int __stdcall window_proc(HANDLE hwnd, u32 message, u32 wparam, u32 lparam) { return DefWindowProcA(hwnd, message, wparam, lparam); }
static u32 __stdcall window_owner(void *)
{
    WndClassA window_class = {};
    window_class.proc = (void *)window_proc;
    window_class.class_name = "threadwindow";
    RegisterClassA(&window_class);
    shared_window = CreateWindowExA(0, "threadwindow", "", 0, 0, 0, 64, 64, nullptr, nullptr, nullptr, nullptr);
    SetEvent(window_made);
    Message m;
    while (GetMessageA(&m, nullptr, 0, 0)) {
        if (m.message == 0x400) {
            window_sum += m.wparam;
            DispatchMessageA(&m);
            SetEvent(window_message);
            break;
        }
        DispatchMessageA(&m);
    }
    if (shared_window) DestroyWindow(shared_window);
    return 0;
}
static void messages_to_other_thread_windows()
{
    shared_window = nullptr;
    window_made = CreateEventA(nullptr, 1, 0, nullptr);
    window_message = CreateEventA(nullptr, 1, 0, nullptr);
    HANDLE thread = CreateThread(nullptr, 0, window_owner, nullptr, 0, nullptr);
    WaitForSingleObject(window_made, FOREVER);
    Message m;
    bool mine_empty = !PeekMessageA(&m, nullptr, 0, 0, 0);
    bool posted = shared_window && PostMessageA(shared_window, 0x400, 7, 0);
    bool wrong_thread_empty = !PeekMessageA(&m, nullptr, 0, 0, 0);
    say("a window on another thread gets its messages", mine_empty && posted && wrong_thread_empty &&
        WaitForSingleObject(window_message, FOREVER) == 0 && window_sum == 7);
    WaitForSingleObject(thread, FOREVER);
    CloseHandle(window_made), CloseHandle(window_message), CloseHandle(thread);
}
// Hooks see messages as the program takes them: the newest first, and one may keep a key or change a message.
API HANDLE __stdcall SetWindowsHookExA(int, void *, HANDLE, u32);
API int __stdcall UnhookWindowsHookEx(HANDLE);
API int __stdcall CallNextHookEx(HANDLE, int, u32, u32);
API int __stdcall ToAscii(u32, u32, const unsigned char *, unsigned short *, u32);
static HANDLE newer_hook;
static u32 hook_order, hook_code;
static int __stdcall older_key(int, u32 key, u32) { return hook_order = hook_order * 10 + 1, key == 'X'; }
static int __stdcall newer_key(int code, u32 key, u32 data) { return hook_order = hook_order * 10 + 2, hook_code = code, CallNextHookEx(newer_hook, code, key, data); }
static int __stdcall change_message(int code, u32 removed, u32 message)
{
    if (code == 0 && removed == 1 && ((Message *)message)->message == 0x400) ((Message *)message)->wparam += 1;
    return 0;
}
// A hook hears of each window of a dialog. The title of an icon is the number of its picture, and no text.
API HANDLE __stdcall CreateDialogIndirectParamA(HANDLE, const void *, HANDLE, void *, long);
static int dialog_windows;
static u32 picture_number;
static int __stdcall dialog_window_made(int code, u32, u32 notice)
{
    if (code == 3) ++dialog_windows, picture_number = (*(u32 **)notice)[9];
    return 0;
}
static int __stdcall no_answer(HANDLE, u32, u32, long) { return 0; }
static void a_dialog_with_an_icon()
{
    static const unsigned short dialog[] = {0, 0x8000, 0, 0, 1, 10, 10, 60, 40, 0, 0, 0, 3, 0x5000, 0, 0, 5, 5, 20, 20, 7, 0xffff, 0x82, 0xffff, 128, 0};
    HANDLE hook = SetWindowsHookExA(5, (void *)dialog_window_made, nullptr, GetCurrentThreadId()), made = CreateDialogIndirectParamA(nullptr, dialog, nullptr, (void *)no_answer, 0);
    say("a hook hears of a dialog and its icon", made && dialog_windows == 2 && picture_number == 128 && UnhookWindowsHookEx(hook));
    DestroyWindow(made);
}
static void hooks()
{
    a_dialog_with_an_icon();
    HANDLE window = CreateWindowExA(0, "threadwindow", "", 0, 0, 0, 64, 64, nullptr, nullptr, nullptr, nullptr);
    Message m;
    while (PeekMessageA(&m, nullptr, 0, 0, 1)) { }
    u32 self = GetCurrentThreadId();
    HANDLE older = SetWindowsHookExA(2, (void *)older_key, nullptr, self), third = SetWindowsHookExA(3, (void *)change_message, nullptr, self);
    newer_hook = SetWindowsHookExA(2, (void *)newer_key, nullptr, self);
    PostMessageA(window, 0x100, 'A', 1);
    bool looked = PeekMessageA(&m, window, 0x100, 0x109, 0) && hook_code == 3, taken = PeekMessageA(&m, window, 0x100, 0x109, 1) && hook_code == 0;
    say("keyboard hooks run, the newest first", older && newer_hook && looked && taken && m.wparam == 'A' && hook_order == 2121);
    PostMessageA(window, 0x100, 'X', 1);
    say("a keyboard hook keeps a key", !PeekMessageA(&m, window, 0x100, 0x109, 1));
    PostMessageA(window, 0x400, 4, 0);
    say("a message hook changes a message", PeekMessageA(&m, window, 0x400, 0x400, 1) && m.wparam == 5);
    bool gone = UnhookWindowsHookEx(older) && UnhookWindowsHookEx(newer_hook) && UnhookWindowsHookEx(third) && !UnhookWindowsHookEx(third);
    hook_order = 0;
    PostMessageA(window, 0x100, 'X', 1);
    say("a hook that is taken out", gone && PeekMessageA(&m, window, 0x100, 0x109, 1) && !hook_order);
    static unsigned char keys[256];
    unsigned short letter = 0, capital = 0;
    bool typed = ToAscii('A', 0x1e, keys, &letter, 0) == 1 && (keys[0x10] = 0x80, ToAscii('A', 0x1e, keys, &capital, 0) == 1);
    say("the letter that a key types", typed && letter == 'a' && capital == 'A' && !ToAscii(0x70, 0x3b, keys, &letter, 0));
    DestroyWindow(window);
}
// A program looks at a thread it has stopped, to see where it hangs.
API int __stdcall GetThreadContext(HANDLE, u32 *);
API u32 __stdcall SuspendThread(HANDLE);
static u32 its_stack;
static u32 __stdcall stands_still(void *event) { return its_stack = (u32)&event, WaitForSingleObject(event, FOREVER); }
static void registers()
{
    HANDLE event = CreateEventA(nullptr, 0, 0, nullptr), thread = CreateThread(nullptr, 0, stands_still, event, 0, nullptr);
    Sleep(20);
    u32 context[179] = {0x10001}; // the control registers and no others
    context[0xb0 / 4] = 0x1234;
    SuspendThread(thread);
    int known = GetThreadContext(thread, context);
    u32 stack = context[0xc4 / 4], place = context[0xb8 / 4];
    say("a stopped thread's registers", known && stack < its_stack && its_stack - stack < 0x1000 && place >= 0x400000 && place < 0x80000000 && context[0xb0 / 4] == 0x1234);
    say("not of a thing that is no thread", !GetThreadContext(event, context) && GetLastError() == 6);
    ResumeThread(thread), SetEvent(event);
    WaitForSingleObject(thread, FOREVER);
    CloseHandle(event), CloseHandle(thread);
}
// A loop that only looks at a variable gets out when a sleeping thread has changed it, whatever the clock.
static volatile u32 woke_up;
static u32 __stdcall wakes_later(void *) { return Sleep(30), woke_up = 1, 0; }
static void a_loop_without_a_wait()
{
    HANDLE thread = CreateThread(nullptr, 0, wakes_later, nullptr, 0, nullptr);
    u32 began = GetTickCount();
    while (!woke_up) { }
    u32 took = GetTickCount() - began;
    say("a loop that waits without waiting", took >= 29 && took < 2000);
    WaitForSingleObject(thread, FOREVER);
    CloseHandle(thread);
}
static void messages_and_timers()
{
    u32 id = 0, sum = 0, code = 0;
    HANDLE t = CreateThread(nullptr, 0, letters, &sum, 0, &id);
    for (u32 i = 1; i <= 10; ++i) PostThreadMessageA(id, 0x400, i, 0);
    PostThreadMessageA(id, 0x12, 3, 0);
    WaitForSingleObject(t, FOREVER);
    say("messages to a thread", sum == 55 && GetExitCodeThread(t, &code) && code == 3);
    u32 timer = timeSetEvent(10, 0, ring, 2, 1);
    Sleep(105);
    timeKillEvent(timer);
    u32 rung = rings;
    Sleep(50);
    say("a timer on its own thread", rung >= 16 && rung <= 22 && rings == rung);
}

// Exceptions
static char order[32];
static int steps;
static void step(char c) { if (steps < 30) order[steps++] = c; order[steps] = 0; }
static bool order_is(const char *expected)
{
    bool same = true;
    for (int i = 0; i <= steps; ++i) same &= order[i] == expected[i];
    steps = 0;
    return same;
}
NOINLINE static void raise_deep(int depth)
{
    volatile char room[64];
    room[depth] = 1;
    if (depth) raise_deep(depth - 1);
    else RaiseException(0xe0001234, 0, 0, nullptr);
    room[depth] = 2;
}
NOINLINE static int with_finally()
{
    int result = 0;
    volatile int kept = 77;
    __try {
        __try {
            step('a');
            raise_deep(3);
            step('x');
        } __finally {
            step('b');
        }
    } __except (step('f'), 1) {
        step('c');
        result = kept;
    }
    step('d');
    return result;
}
NOINLINE static int skips_filter()
{
    __try {
        __try {
            raise_deep(1);
        } __except (0) {
            return 1;
        }
    } __except (1) {
        return 2;
    }
    return 3;
}
NOINLINE static int carries_on()
{
    volatile int n = 0;
    __try {
        RaiseException(0xe0000001, 0, 0, nullptr);
        n = 5;
    } __except (-1) {
        n = 6;
    }
    return n;
}
NOINLINE static int read_bad(volatile int *p) { return *p + 1; }
NOINLINE static void inside_try() { ++total; } // clang only notes that it is in a try block for calls; Microsoft always does
NOINLINE static int bad_pointer(int *p, bool write)
{
    volatile int kept = 31;
    __try {
        inside_try();
        if (write) *(volatile int *)p = 1;
        else kept += read_bad(p);
        inside_try();
        return 0;
    } __except (1) {
        return kept;
    }
}
NOINLINE static int divide(int a, volatile int b)
{
    __try {
        inside_try();
        int result = a / b;
        inside_try();
        return result;
    } __except (1) {
        return -1;
    }
}
struct Base { int value; };
struct Derived : Base { int more; };
struct Leaves { char name; ~Leaves() { step(name); } };
NOINLINE static void throw_deep(int depth, int kind)
{
    Leaves l{(char)('0' + depth)};
    if (depth) return throw_deep(depth - 1, kind);
    if (kind == 1) throw 12;
    if (kind == 2) {
        Derived d;
        d.value = 34, d.more = 1;
        throw d;
    }
    throw "text";
}
NOINLINE static int catches(int kind)
{
    int result = 0;
    try {
        throw_deep(2, kind);
    } catch (int n) {
        result = n;
    } catch (const Base &b) {
        result = b.value;
    } catch (...) {
        result = 56;
    }
    return result + 1000;
}
NOINLINE static u32 catch_in_loop()
{
    u32 sum = 0;
    for (int i = 0; i < 200000; ++i) {
        try {
            if (i % 2) throw i;
            sum += 1;
        } catch (int n) {
            sum += n % 3;
        }
    }
    return sum;
}
NOINLINE static u32 fault_in_loop()
{
    volatile u32 sum = 0;
    for (volatile int i = 0; i < 20000; ++i) {
        __try {
            sum += read_bad((int *)16);
        } __except (1) {
            ++sum;
        }
    }
    return sum;
}
extern "C" int __cdecl set_jump(u32 *) __attribute__((returns_twice));
extern "C" __declspec(noreturn) void __cdecl long_jump(u32 *, int);
static u32 place[16];
NOINLINE static void jump_deep(int depth, int n)
{
    volatile char room[100];
    room[depth] = 1;
    if (depth) jump_deep(depth - 1, n);
    else long_jump(place, n);
    room[depth] = 2;
}
NOINLINE static int jumps()
{
    volatile int count = 0;
    int n = set_jump(place);
    if (n < 5000) {
        ++count;
        jump_deep(4, n + 1);
    }
    return count;
}
static u32 __stdcall raises_in_thread(void *result)
{
    u32 good = 0;
    for (int i = 0; i < 300; ++i) {
        __try {
            Sleep(i % 40 == 0);
            raise_deep(2);
        } __except (Sleep(0), 1) {
            ++good;
        }
        good += catches(1) == 1012;
    }
    *(u32 *)result = good;
    return 0;
}
static void exceptions()
{
    say("filter, finally, handler", with_finally() == 77 && order_is("afbcd"));
    say("a filter that says no", skips_filter() == 2);
    say("a filter that carries on", carries_on() == 5);
    say("reading a bad pointer", bad_pointer(nullptr, false) == 31);
    say("writing to a bad pointer", bad_pointer((int *)0x123, true) == 31);
    say("division", divide(7, 2) == 3 && divide(7, 0) == -1 && divide((int)0x80000000, -1) == -1);
    say("catch int", catches(1) == 1012 && order_is("012"));
    say("catch base class", catches(2) == 1034 && order_is("012"));
    say("catch anything", catches(3) == 1056 && order_is("012"));
    u32 expected = 0;
    for (int i = 0; i < 200000; ++i) expected += i % 2 ? i % 3 : 1;
    say("100,000 in one loop", catch_in_loop() == expected);
    say("20,000 bad pointers in one loop", fault_in_loop() == 20000);
    say("longjmp", jumps() == 5000);
    steps = 0;
}
static void exceptions_in_threads()
{
    u32 good[3] = {};
    HANDLE threads[3];
    for (int i = 0; i < 3; ++i) threads[i] = CreateThread(nullptr, 0, raises_in_thread, &good[i], 0, nullptr);
    WaitForMultipleObjects(3, threads, 1, FOREVER);
    say("exceptions in three threads at once", good[0] == 600 && good[1] == 600 && good[2] == 600);
}

// Instructions that compilers seldom write.
extern "C" __declspec(naked, noinline) int __cdecl add_with_enter(int, int)
{
    __asm {
        enter 16, 0
        mov eax, [ebp + 8]
        mov [ebp - 16], eax
        mov eax, [ebp + 12]
        add eax, [ebp - 16]
        leave
        ret
    }
}
NOINLINE static u32 zeros_below(u32 value)
{
    __asm {
        tzcnt eax, value
        adc eax, 0
    }
}
// Jump tables as Microsoft's memcpy has them: an index that is never 0, and one counted up to -1. Neither has an entry where the jump points.
__asm__(".att_syntax\n .text\n"
        ".globl _pick_from_one\n_pick_from_one:\n movl 4(%esp), %eax\n jmp *one_table-4(,%eax,4)\n .byte 0x90,0x90,0x90,0x90\n"
        "one_table: .long one_a, one_b, one_c\n .byte 0x90,0x90,0x90,0x90\n"
        "one_a: movl $11, %eax\n ret\n one_b: movl $12, %eax\n ret\n one_c: movl $13, %eax\n ret\n"
        ".globl _pick_below_zero\n_pick_below_zero:\n movl 4(%esp), %eax\n jmp *below_end(,%eax,4)\n .byte 0x90,0x90,0x90,0x90\n"
        " .long below_a, below_b, below_c\nbelow_end: .byte 0x90,0x90,0x90,0x90\n"
        "below_a: movl $21, %eax\n ret\n below_b: movl $22, %eax\n ret\n below_c: movl $23, %eax\n ret\n .intel_syntax noprefix\n");
extern "C" int __cdecl pick_from_one(int);
extern "C" int __cdecl pick_below_zero(int);

static void instructions()
{
    say("a jump table that starts at 1", pick_from_one(1) == 11 && pick_from_one(2) == 12 && pick_from_one(3) == 13);
    say("a jump table that ends at -1", pick_below_zero(-3) == 21 && pick_below_zero(-2) == 22 && pick_below_zero(-1) == 23);
    say("enter and leave", add_with_enter(40, 2) == 42);
    say("tzcnt", zeros_below(0x80) == 7 && zeros_below(1) == 0 && zeros_below(0) == 33);
}

// Fibers
extern "C" { API void *__stdcall ConvertThreadToFiber(void *); API int __stdcall ConvertFiberToThread(); API void __stdcall SwitchToFiber(void *); API void __stdcall DeleteFiber(void *);
API void *__stdcall CreateFiber(u32, void (__stdcall *)(void *), void *); API int __stdcall IsThreadAFiber();
API u32 __stdcall FlsAlloc(void *); API void *__stdcall FlsGetValue(u32); API int __stdcall FlsSetValue(u32, void *); API int __stdcall FlsFree(u32); }
static void *this_fiber() { void *f; __asm { mov eax, fs:[0x10] } __asm { mov f, eax } return f; }
static void *home_fiber, *other_fiber, *third_fiber;
static u32 own_slot, fibers_ended;
static u32 sum_down(u32 n) { volatile u32 here = n; if (!(n % 10)) SwitchToFiber(home_fiber); return n ? here + sum_down(n - 1) : 0; }
static void __stdcall adds_in_parts(void *result)
{
    FlsSetValue(own_slot, (void *)77);
    *(u32 *)result = sum_down(40); // in the middle of its calls each time it leaves
    if (FlsGetValue(own_slot) != (void *)77) *(u32 *)result = 0;
    for (;;) SwitchToFiber(home_fiber);
}
static void __stdcall catches(void *result)
{
    __try { SwitchToFiber(home_fiber); RaiseException(0xE0000001, 0, 0, nullptr); }
    __except (1) { *(u32 *)result = 5; }
    SwitchToFiber(home_fiber);
}
static void __stdcall just_ends(void *) { ++fibers_ended; }
static u32 __stdcall thread_with_fiber(void *)
{
    ConvertThreadToFiber(nullptr);
    SwitchToFiber(CreateFiber(0, just_ends, nullptr));
    fibers_ended = 100; // never
    return 0;
}
static void fibers()
{
    u32 total_of_parts = 0, caught = 0, code = 99;
    say("not a fiber yet", !IsThreadAFiber() && !ConvertFiberToThread());
    own_slot = FlsAlloc(nullptr);
    FlsSetValue(own_slot, (void *)11);
    home_fiber = ConvertThreadToFiber((void *)1234);
    say("a thread becomes a fiber", home_fiber && IsThreadAFiber() && this_fiber() == home_fiber && *(u32 *)home_fiber == 1234);
    say("only once", !ConvertThreadToFiber(nullptr) && GetLastError() == 1280);
    other_fiber = CreateFiber(0, adds_in_parts, &total_of_parts), third_fiber = CreateFiber(0x20000, catches, &caught);
    bool early = false;
    int rounds = 0;
    while (!total_of_parts && rounds < 20) { SwitchToFiber(other_fiber); ++rounds; early |= rounds < 6 && total_of_parts; if (rounds == 2) SwitchToFiber(third_fiber); }
    say("a fiber goes on where it left", !early && rounds == 6 && total_of_parts == 820);
    say("each fiber has its own values", FlsGetValue(own_slot) == (void *)11);
    SwitchToFiber(third_fiber);
    say("each fiber has its own handlers", caught == 5);
    __try { RaiseException(0xE0000002, 0, 0, nullptr); caught = 0; } __except (1) { ++caught; }
    say("and the first one kept its", caught == 6);
    DeleteFiber(other_fiber), DeleteFiber(third_fiber);
    HANDLE t = CreateThread(nullptr, 0, thread_with_fiber, nullptr, 0, nullptr);
    say("a fiber that returns ends its thread", WaitForSingleObject(t, 5000) == 0 && GetExitCodeThread(t, &code) && fibers_ended == 1);
    CloseHandle(t);
    say("a fiber becomes a thread", ConvertFiberToThread() && !IsThreadAFiber() && FlsGetValue(own_slot) == (void *)11 && FlsFree(own_slot));
}

extern "C" void __stdcall start()
{
    instructions();
    counting();
    spinning();
    spinning_lock();
    first_turn();
    timers();
    waiting();
    apcs();
    fibers();
    storage();
    conditions();
    beginthreads();
    messages_to_other_thread_windows();
    hooks();
    registers();
    a_loop_without_a_wait();
    messages_and_timers();
    exceptions();
    exceptions_in_threads();
    ExitProcess(failures);
}
