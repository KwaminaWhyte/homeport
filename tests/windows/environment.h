// What Windows gives threads beside their stack, for both sizes of program: values per fiber with a function for their end, the last error
// in the thread's block, calls that interrupt a wait, the thread pool, completion ports and the like. environment.cpp of each size includes this.
typedef void *Any;
struct Overlapped { size_type status, moved; u32 at, at_high; HANDLE event; };
API HANDLE __stdcall CreateThread(void *, u32, u32(__stdcall *)(void *), void *, u32, u32 *); API HANDLE __stdcall CreateEventA(void *, int, int, const char *);
API HANDLE __stdcall CreateWaitableTimerA(void *, int, const char *); API int __stdcall SetWaitableTimer(HANDLE, const long long *, int, void *, void *, int);
API int __stdcall CancelWaitableTimer(HANDLE); API int __stdcall SetEvent(HANDLE); API int __stdcall ResetEvent(HANDLE); API u32 __stdcall GetCurrentThreadId();
API u32 __stdcall WaitForSingleObject(HANDLE, u32); API int __stdcall GetExitCodeThread(HANDLE, u32 *); API u32 __stdcall SleepEx(u32, int);
API void __stdcall GetSystemTimeAsFileTime(u32 *); API u32 __stdcall FlsAlloc(void (__stdcall *)(void *)); API void *__stdcall FlsGetValue(u32); API int __stdcall FlsSetValue(u32, void *); API int __stdcall FlsFree(u32);
API void *__stdcall ConvertThreadToFiber(void *); API int __stdcall ConvertFiberToThread(); API void __stdcall SwitchToFiber(void *); API void __stdcall DeleteFiber(void *);
API void *__stdcall CreateFiber(size_type, void (__stdcall *)(void *), void *);
API HANDLE __stdcall CreateFileA(const char *, u32, u32, void *, u32, u32, HANDLE); API u32 __stdcall GetTempPathA(u32, char *);
API int __stdcall ReadFile(HANDLE, void *, u32, u32 *, Overlapped *);
API int __stdcall ReadFileEx(HANDLE, void *, u32, Overlapped *, void (__stdcall *)(u32, u32, Overlapped *));
API int __stdcall WriteFileEx(HANDLE, const void *, u32, Overlapped *, void (__stdcall *)(u32, u32, Overlapped *));
API u32 __stdcall WaitForSingleObjectEx(HANDLE, u32, int);
API u32 __stdcall MsgWaitForMultipleObjectsEx(u32, const HANDLE *, u32, u32, u32);
API u32 __stdcall GetThreadId(HANDLE); API HANDLE __stdcall OpenThread(u32, int, u32); API u32 __stdcall GetCurrentProcessId();
API long __stdcall SetThreadDescription(HANDLE, const wchar_t *); API long __stdcall GetThreadDescription(HANDLE, wchar_t **); API Any __stdcall LocalFree(Any);
API int __stdcall DuplicateHandle(HANDLE, HANDLE, HANDLE, HANDLE *, u32, int, u32); API HANDLE __stdcall GetCurrentProcess(); API HANDLE __stdcall GetCurrentThread();
API int __stdcall QueueUserWorkItem(u32 (__stdcall *)(void *), void *, u32);
API int __stdcall CreateTimerQueueTimer(Any *, Any, void (__stdcall *)(void *, u8), void *, u32, u32, u32); API int __stdcall DeleteTimerQueueTimer(Any, Any, HANDLE);
API Any __stdcall CreateTimerQueue(); API int __stdcall DeleteTimerQueueEx(Any, HANDLE); API int __stdcall ChangeTimerQueueTimer(Any, Any, u32, u32);
API int __stdcall RegisterWaitForSingleObject(Any *, HANDLE, void (__stdcall *)(void *, u8), void *, u32, u32); API int __stdcall UnregisterWaitEx(Any, HANDLE);
API Any __stdcall CreateThreadpoolWork(void (__stdcall *)(Any, void *, Any), void *, void *); API void __stdcall SubmitThreadpoolWork(Any);
API void __stdcall WaitForThreadpoolWorkCallbacks(Any, int); API void __stdcall CloseThreadpoolWork(Any);
API Any __stdcall CreateThreadpoolTimer(void (__stdcall *)(Any, void *, Any), void *, void *); API void __stdcall SetThreadpoolTimer(Any, const long long *, u32, u32);
API int __stdcall IsThreadpoolTimerSet(Any); API void __stdcall WaitForThreadpoolTimerCallbacks(Any, int); API void __stdcall CloseThreadpoolTimer(Any);
API Any __stdcall CreateThreadpoolWait(void (__stdcall *)(Any, void *, Any, u32), void *, void *); API void __stdcall SetThreadpoolWait(Any, HANDLE, const long long *);
API void __stdcall CloseThreadpoolWait(Any);
API Any __stdcall CreateThreadpoolIo(HANDLE, void (__stdcall *)(Any, void *, void *, u32, size_type, Any), void *, void *); API void __stdcall StartThreadpoolIo(Any);
API void __stdcall WaitForThreadpoolIoCallbacks(Any, int); API void __stdcall CloseThreadpoolIo(Any);
API Any __stdcall CreateThreadpoolCleanupGroup(); API void __stdcall CloseThreadpoolCleanupGroupMembers(Any, int, void *); API void __stdcall CloseThreadpoolCleanupGroup(Any);
API void __stdcall SetEventWhenCallbackReturns(Any, HANDLE);
API HANDLE __stdcall CreateIoCompletionPort(HANDLE, HANDLE, size_type, u32); API int __stdcall PostQueuedCompletionStatus(HANDLE, u32, size_type, Overlapped *);
API int __stdcall GetQueuedCompletionStatus(HANDLE, u32 *, size_type *, Overlapped **, u32);
API int __stdcall WaitOnAddress(volatile void *, void *, size_type, u32); API void __stdcall WakeByAddressAll(void *);
API u32 __stdcall GetModuleFileNameA(HANDLE, char *, u32);

static const HANDLE BY_HAND = (HANDLE)~(size_type)0; // INVALID_HANDLE_VALUE
static const long long soon = -200000;                // 20 ms from now

// -- Values per fiber
static u32 ended, value_place;
static void __stdcall value_ends(void *value) { ended = ended * 10 + (u32)(size_type)value; }
static u32 __stdcall has_a_value(void *value) { return FlsSetValue(value_place, value); }
static void *main_fiber;
static void __stdcall fiber_with_value(void *value) { FlsSetValue(value_place, value), SwitchToFiber(main_fiber); }
static void values()
{
    value_place = FlsAlloc(value_ends);
    HANDLE thread = CreateThread(nullptr, 0, has_a_value, (void *)1, 0, nullptr);
    WaitForSingleObject(thread, FOREVER), CloseHandle(thread);
    say("a thread's value ends with it", ended == 1);
    thread = CreateThread(nullptr, 0, has_a_value, nullptr, 0, nullptr);
    WaitForSingleObject(thread, FOREVER), CloseHandle(thread);
    say("but not one that is zero", ended == 1);
    main_fiber = ConvertThreadToFiber(nullptr);
    void *one = CreateFiber(0, fiber_with_value, (void *)2), *other = CreateFiber(0, fiber_with_value, (void *)3);
    SwitchToFiber(one), SwitchToFiber(other);
    FlsSetValue(value_place, (void *)4);
    say("nothing ends as fibers change", ended == 1);
    DeleteFiber(one);
    say("a fiber's value ends with it", ended == 12);
    FlsFree(value_place);
    say("the others end with their place", ended == 1234 || ended == 1243);
    DeleteFiber(other), ConvertFiberToThread();
    say("and only once", ended == 1234 || ended == 1243);
}

// -- The thread's own block
static u32 __stdcall reads_block(void *out)
{
    ((u32 *)out)[0] = block_word(BLOCK_PROCESS), ((u32 *)out)[1] = block_word(BLOCK_THREAD), ((u32 *)out)[2] = GetCurrentThreadId();
    ((u32 *)out)[3] = block_word(BLOCK_ERROR);
    SetLastError(6);
    return 0;
}
static void block()
{
    SetLastError(1234);
    say("SetLastError writes to the thread's block", block_word(BLOCK_ERROR) == 1234);
    set_block_word(BLOCK_ERROR, 4321);
    say("GetLastError reads from there", GetLastError() == 4321);
    u32 seen[4] = {9, 9, 9, 9};
    HANDLE thread = CreateThread(nullptr, 0, reads_block, seen, 0, nullptr);
    WaitForSingleObject(thread, FOREVER);
    say("each thread has its own", seen[3] == 0 && block_word(BLOCK_ERROR) != 6);
    say("its numbers stand there too", seen[0] == GetCurrentProcessId() && seen[1] == seen[2] && seen[1] != GetCurrentThreadId() && block_word(BLOCK_THREAD) == GetCurrentThreadId());
    say("GetThreadId", GetThreadId(thread) == seen[2] && GetThreadId(GetCurrentThread()) == GetCurrentThreadId());
    CloseHandle(thread);
    HANDLE own = OpenThread(0x1fffff, 0, GetCurrentThreadId()), copy = nullptr;
    say("OpenThread", own && GetThreadId(own) == GetCurrentThreadId() && !OpenThread(0x1fffff, 0, 7) && GetLastError() == 87);
    say("GetCurrentThread's own handle", DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &copy, 0, 0, 2) && GetThreadId(copy) == GetCurrentThreadId());
    CloseHandle(own), CloseHandle(copy);
    wchar_t *name = nullptr;
    say("a thread's name", SetThreadDescription(GetCurrentThread(), L"first") >= 0 && GetThreadDescription(GetCurrentThread(), &name) >= 0 && name[0] == 'f' && name[4] == 't' && !name[5]);
    LocalFree(name);
}
static u32 __stdcall nothing(void *) { return 5; }
static void many_threads()
{
    u32 code = 0, good = 0;
    for (u32 i = 0; i < 3000; ++i) {
        HANDLE thread = CreateThread(nullptr, 0, nothing, nullptr, 0, nullptr);
        good += WaitForSingleObject(thread, 5000) == 0 && GetExitCodeThread(thread, &code) && code == 5 && CloseHandle(thread);
    }
    say("three thousand threads, one after the other", good == 3000);
}

// -- Calls to a thread that waits
static u32 calls, called_in, moved_bytes, call_error;
static u32 when[2];
static void __stdcall timer_calls(void *add, u32 low, u32 high) { calls += (u32)(size_type)add, called_in = GetCurrentThreadId(), when[0] = low, when[1] = high; }
static void __stdcall file_calls(u32 error, u32 bytes, Overlapped *o) { ++calls, call_error = error, moved_bytes = bytes, o->event = (HANDLE)77; }
static void interrupted()
{
    HANDLE timer = CreateWaitableTimerA(nullptr, 0, nullptr);
    say("a timer with a routine", SetWaitableTimer(timer, &soon, 0, (void *)timer_calls, (void *)1, 0));
    Sleep(60);
    say("nothing is called while the thread does not let itself be interrupted", calls == 0);
    say("then it is, in its thread", SleepEx(1000, 1) == 0xc0 && calls == 1 && called_in == GetCurrentThreadId());
    u32 now[2];
    GetSystemTimeAsFileTime(now);
    say("with the time", when[1] && now[1] - when[1] <= 1);
    say("the timer has gone off all the same", WaitForSingleObject(timer, 0) == 0);
    SetWaitableTimer(timer, &soon, 10, (void *)timer_calls, (void *)10, 0);
    u32 turns = 0;
    while (turns < 3 && SleepEx(1000, 1) == 0xc0) ++turns;
    say("again and again", turns == 3 && calls == 31);
    CancelWaitableTimer(timer);
    say("until it is cancelled", SleepEx(50, 1) == 0 && calls == 31);
    SetWaitableTimer(timer, &soon, 0, (void *)timer_calls, (void *)100, 0);
    Sleep(50);
    CancelWaitableTimer(timer);
    say("a call that has not come yet is taken back", SleepEx(20, 1) == 0 && calls == 31);
    HANDLE never = CreateEventA(nullptr, 1, 0, nullptr);
    SetWaitableTimer(timer, &soon, 0, (void *)timer_calls, (void *)100, 0);
    say("MsgWaitForMultipleObjectsEx is interrupted", MsgWaitForMultipleObjectsEx(1, &never, 1000, 0, 2) == 0xc0 && calls == 131);
    SetWaitableTimer(timer, &soon, 0, (void *)timer_calls, (void *)100, 0);
    say("but not unless it says so", MsgWaitForMultipleObjectsEx(1, &never, 50, 0, 0) == 258 && calls == 131);
    CloseHandle(timer);

    char path[300];
    u32 at = GetTempPathA(260, path);
    for (const char *name = "environment.tmp"; (path[at] = *name); ++name) ++at;
    HANDLE file = CreateFileA(path, 0xc0000000, 0, nullptr, 2, 0x44000000 /* overlapped, deleted when closed */, nullptr);
    Overlapped o = {};
    calls = 0, o.event = nullptr;
    say("WriteFileEx", WriteFileEx(file, "0123456789", 10, &o, file_calls) && calls == 0 && WaitForSingleObjectEx(never, 1000, 1) == 0xc0 && calls == 1 && moved_bytes == 10 && !call_error);
    char text[16] = {};
    o = {}, o.at = 4;
    say("ReadFileEx reads where it is told to", ReadFileEx(file, text, 3, &o, file_calls) && SleepEx(0, 1) == 0xc0 && calls == 2 && moved_bytes == 3 && text[0] == '4' && text[2] == '6' && o.event == (HANDLE)77);

    // Completion ports
    HANDLE port = CreateIoCompletionPort(file, nullptr, 55, 0);
    u32 bytes = 0;
    size_type key = 0;
    Overlapped *back = nullptr;
    say("a port that nothing came to", port && !GetQueuedCompletionStatus(port, &bytes, &key, &back, 10) && GetLastError() == 258 && !back);
    o = {}, o.at = 2;
    ReadFile(file, text, 5, &bytes, &o), bytes = 0;
    say("a read tells the file's port", GetQueuedCompletionStatus(port, &bytes, &key, &back, 1000) && bytes == 5 && key == 55 && back == &o && text[0] == '2');
    o = {}, o.event = (HANDLE)((size_type)never | 1);
    ReadFile(file, text, 5, &bytes, &o);
    say("but not when the event's low bit says so", !GetQueuedCompletionStatus(port, &bytes, &key, &back, 0) && WaitForSingleObject(never, 0) == 0);
    say("the program tells it something", PostQueuedCompletionStatus(port, 7, 8, (Overlapped *)9) && GetQueuedCompletionStatus(port, &bytes, &key, &back, 0) && bytes == 7 && key == 8 && back == (Overlapped *)9);
    CloseHandle(port), CloseHandle(file), CloseHandle(never);
}

// -- The thread pool
static volatile u32 worked, worked_in;
static HANDLE told;
static u32 __stdcall item(void *add) { worked += (u32)(size_type)add, worked_in = GetCurrentThreadId(), SetEvent(told); return 0; }
static void __stdcall turn(void *add, u8 late) { worked += (u32)(size_type)add + 1000 * late, SetEvent(told); }
static void __stdcall slow_turn(void *, u8) { SetEvent(told), Sleep(100), worked += 1; }
static void __stdcall work(Any instance, void *add, Any) { SetEventWhenCallbackReturns(instance, told), Sleep(5), worked += (u32)(size_type)add; }
static void __stdcall object_came(Any, void *, Any, u32 why) { worked = 1 + why, SetEvent(told); }
static void __stdcall file_ended(Any, void *, void *o, u32 error, size_type bytes, Any) { worked = (u32)bytes + error + (((Overlapped *)o)->at == 3 ? 100 : 0); }
static void __stdcall never_came(void *context, void *cleaning) { worked += (u32)(size_type)context * (u32)(size_type)cleaning; }
static void pool()
{
    told = CreateEventA(nullptr, 0, 0, nullptr);
    say("QueueUserWorkItem", QueueUserWorkItem(item, (void *)3, 0) && WaitForSingleObject(told, 1000) == 0 && worked == 3 && worked_in != GetCurrentThreadId());
    Any timer = nullptr, queue = CreateTimerQueue();
    worked = 0;
    CreateTimerQueueTimer(&timer, queue, turn, (void *)1, 20, 0, 0);
    say("a timer of a queue", queue && timer && WaitForSingleObject(told, 1000) == 0 && worked == 1001 && WaitForSingleObject(told, 60) == 258);
    say("it goes", DeleteTimerQueueTimer(queue, timer, nullptr));
    worked = 0;
    CreateTimerQueueTimer(&timer, queue, turn, (void *)1, 500, 0, 0);
    say("a timer is changed", ChangeTimerQueueTimer(queue, timer, 10, 10) && WaitForSingleObject(told, 200) == 0 && WaitForSingleObject(told, 200) == 0 && WaitForSingleObject(told, 200) == 0 && worked >= 3003);
    say("and its queue ends", DeleteTimerQueueEx(queue, BY_HAND));
    ResetEvent(told), worked = 0;
    CreateTimerQueueTimer(&timer, nullptr, slow_turn, nullptr, 0, 0, 0);
    WaitForSingleObject(told, 1000);
    say("a timer whose function still runs", !DeleteTimerQueueTimer(nullptr, timer, nullptr) && GetLastError() == 997 && !worked);
    Sleep(150);
    CreateTimerQueueTimer(&timer, nullptr, slow_turn, nullptr, 0, 0, 0);
    WaitForSingleObject(told, 1000);
    say("or that is waited for", DeleteTimerQueueTimer(nullptr, timer, BY_HAND) && worked == 2);

    HANDLE event = CreateEventA(nullptr, 0, 0, nullptr);
    Any wait = nullptr;
    worked = 0;
    RegisterWaitForSingleObject(&wait, event, turn, (void *)1, FOREVER, 0);
    say("nobody has set it", WaitForSingleObject(told, 30) == 258);
    SetEvent(event);
    say("RegisterWaitForSingleObject", wait && WaitForSingleObject(told, 1000) == 0 && worked == 1 && SetEvent(event) && WaitForSingleObject(told, 1000) == 0 && worked == 2);
    say("it ends", UnregisterWaitEx(wait, BY_HAND) && SetEvent(event) && WaitForSingleObject(told, 30) == 258 && ResetEvent(event));
    worked = 0;
    RegisterWaitForSingleObject(&wait, event, turn, (void *)1, 20, 8 /* once */);
    say("its time is up, once", WaitForSingleObject(told, 1000) == 0 && worked == 1001 && WaitForSingleObject(told, 60) == 258 && UnregisterWaitEx(wait, nullptr));

    worked = 0;
    Any one = CreateThreadpoolWork(work, (void *)10, nullptr);
    for (int i = 0; i < 4; ++i) SubmitThreadpoolWork(one);
    WaitForThreadpoolWorkCallbacks(one, 0);
    say("work", worked == 40 && WaitForSingleObject(told, 0) == 0);
    CloseThreadpoolWork(one);
    worked = 0;
    Any clock = CreateThreadpoolTimer(work, (void *)1, nullptr);
    SetThreadpoolTimer(clock, &soon, 10, 0);
    say("a timer of the pool", IsThreadpoolTimerSet(clock) && WaitForSingleObject(told, 1000) == 0 && WaitForSingleObject(told, 1000) == 0 && worked >= 2);
    SetThreadpoolTimer(clock, nullptr, 0, 0), WaitForThreadpoolTimerCallbacks(clock, 1), ResetEvent(told);
    say("it is stopped", !IsThreadpoolTimerSet(clock) && WaitForSingleObject(told, 50) == 258);
    CloseThreadpoolTimer(clock);
    Any object = CreateThreadpoolWait(object_came, nullptr, nullptr);
    SetThreadpoolWait(object, event, nullptr), SetEvent(event);
    say("a wait of the pool", WaitForSingleObject(told, 1000) == 0 && worked == 1 && SetEvent(event) && WaitForSingleObject(told, 30) == 258 && ResetEvent(event));
    SetThreadpoolWait(object, event, &soon);
    say("and its time", WaitForSingleObject(told, 1000) == 0 && worked == 259);
    CloseThreadpoolWait(object);

    char path[300];
    u32 at = GetModuleFileNameA(nullptr, path, 300), bytes = 0;
    HANDLE file = CreateFileA(path, 0x80000000, 1, nullptr, 3, 0x40000000, nullptr);
    if (file == BY_HAND) { // it may run without its .exe beside it
        at = GetTempPathA(260, path);
        for (const char *name = "environment.pool"; (path[at] = *name); ++name) ++at;
        file = CreateFileA(path, 0xc0000000, 0, nullptr, 2, 0x44000000, nullptr);
        Overlapped first = {};
        WriteFileEx(file, "0123456789", 10, &first, file_calls), SleepEx(0, 1);
    }
    Overlapped o = {};
    o.at = 3, worked = 0;
    Any io = CreateThreadpoolIo(file, file_ended, nullptr, nullptr);
    char some[4];
    StartThreadpoolIo(io), ReadFile(file, some, 4, &bytes, &o), WaitForThreadpoolIoCallbacks(io, 0);
    say("a file of the pool", io && worked == 104);
    CloseThreadpoolIo(io), CloseHandle(file);

    struct { size_type version; Any pool, group; void (__stdcall *cancel)(void *, void *); Any more[8]; } around = {1, nullptr, CreateThreadpoolCleanupGroup(), never_came, {}};
    worked = 0;
    clock = CreateThreadpoolTimer(work, (void *)3, &around);
    const long long late = -100000000;
    SetThreadpoolTimer(clock, &late, 0, 0);
    CloseThreadpoolCleanupGroupMembers(around.group, 1, (void *)5), CloseThreadpoolCleanupGroup(around.group);
    say("a group is told of what never came", worked == 15);
    CloseHandle(event);
}

static volatile u32 watched = 1;
static u32 __stdcall changes(void *) { Sleep(10), watched = 2, WakeByAddressAll((void *)&watched); return 0; }
static void addresses()
{
    u32 as_before = 1;
    say("WaitOnAddress gives up", !WaitOnAddress(&watched, &as_before, 4, 10) && GetLastError() == 1460);
    HANDLE thread = CreateThread(nullptr, 0, changes, nullptr, 0, nullptr);
    say("and hears of a change", WaitOnAddress(&watched, &as_before, 4, 1000) && watched == 2);
    WaitForSingleObject(thread, FOREVER), CloseHandle(thread);
}

extern "C" void __stdcall start()
{
    values();
    block();
    many_threads();
    interrupted();
    pool();
    addresses();
    ExitProcess(failures);
}
