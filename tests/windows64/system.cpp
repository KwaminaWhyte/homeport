// Files, the registry, memory, threads and what they wait for.
#include "own_folder.h"
struct Memory { void *base, *allocation; u32 first, partition; u64 size; u32 state, protect, type; };
struct SystemInfo { u16 processor, more; u32 page; void *lowest, *highest; u64 mask; u32 count, type, grain; u16 level, revision; };
struct Section { void *debug; int locks, recursion; void *owner, *event; u64 spin; };
struct Find { u32 attributes, times[6], size_high, size, reserved[2]; char name[260], short_name[14]; };
struct Time { u32 low, high; };
struct Overlapped { u64 a, b; u32 offset, high; HANDLE event; };
typedef u32 Procedure(void *);
API HANDLE CreateFileA(const char *, u32, u32, void *, u32, u32, HANDLE);
API HANDLE CreateFileW(const wchar_t *, u32, u32, void *, u32, u32, HANDLE);
API int ReadFile(HANDLE, void *, u32, u32 *, void *);
API int WriteFile(HANDLE, const void *, u32, u32 *, void *);
API u32 SetFilePointer(HANDLE, int, int *, u32);
API int SetFilePointerEx(HANDLE, u64, u64 *, u32);
API int GetFileSizeEx(HANDLE, u64 *);
API int DeleteFileA(const char *);
API int CreateDirectoryA(const char *, void *);
API int RemoveDirectoryA(const char *);
API HANDLE FindFirstFileA(const char *, Find *);
API int FindNextFileA(HANDLE, Find *);
API int FindClose(HANDLE);
API HANDLE CreateFileMappingA(HANDLE, void *, u32, u32, u32, const char *);
API void *MapViewOfFile(HANDLE, u32, u32, u32, u64);
API int UnmapViewOfFile(const void *);
API void *VirtualAlloc(void *, u64, u32, u32);
API int VirtualFree(void *, u64, u32);
API int VirtualProtect(void *, u64, u32, u32 *);
API u64 VirtualQuery(const void *, Memory *, u64);
API void GetSystemInfo(SystemInfo *);
API HANDLE GetProcessHeap();
API void *HeapAlloc(HANDLE, u32, u64);
API void *HeapReAlloc(HANDLE, u32, void *, u64);
API u64 HeapSize(HANDLE, u32, const void *);
API int HeapFree(HANDLE, u32, void *);
API HANDLE CreateThread(void *, u64, Procedure *, void *, u32, u32 *);
API u32 WaitForSingleObject(HANDLE, u32);
API u32 WaitForMultipleObjects(u32, const HANDLE *, int, u32);
API int GetExitCodeThread(HANDLE, u32 *);
API u32 ResumeThread(HANDLE);
API u32 GetCurrentThreadId();
API HANDLE CreateEventA(void *, int, int, const char *);
API int SetEvent(HANDLE);
API int ResetEvent(HANDLE);
API HANDLE CreateSemaphoreA(void *, int, int, const char *);
API int ReleaseSemaphore(HANDLE, int, int *);
API HANDLE CreateMutexA(void *, int, const char *);
API int ReleaseMutex(HANDLE);
API void InitializeCriticalSection(Section *);
API void EnterCriticalSection(Section *);
API int TryEnterCriticalSection(Section *);
API void LeaveCriticalSection(Section *);
API void DeleteCriticalSection(Section *);
API void AcquireSRWLockExclusive(void **);
API void ReleaseSRWLockExclusive(void **);
API int SleepConditionVariableSRW(void **, void **, u32, u32);
API void WakeAllConditionVariable(void **);
API u32 TlsAlloc();
API int TlsSetValue(u32, void *);
API void *TlsGetValue(u32);
API int TlsFree(u32);
API u32 FlsAlloc(void (*)(void *));
API int FlsSetValue(u32, void *);
API int QueueUserAPC(void (*)(u64), HANDLE, u64);
API u32 SleepEx(u32, int);
API int QueryPerformanceCounter(u64 *);
API int QueryPerformanceFrequency(u64 *);
API void *ConvertThreadToFiber(void *);
API void *CreateFiber(u64, void (*)(void *), void *);
API void SwitchToFiber(void *);
API void DeleteFiber(void *);
API int RegCreateKeyExA(u64, const char *, u32, char *, u32, u32, void *, HANDLE *, u32 *);
API int RegSetValueExA(HANDLE, const char *, u32, u32, const void *, u32);
API int RegQueryValueExA(HANDLE, const char *, u32 *, u32 *, void *, u32 *);
API int RegEnumKeyExW(HANDLE, u32, wchar_t *, u32 *, u32 *, wchar_t *, u32 *, Time *);
API int RegDeleteKeyA(HANDLE, const char *);
API int RegCloseKey(HANDLE);
static const HANDLE BAD = (HANDLE)~0ull;
static const u64 USER_KEYS = 0xffffffff80000001ull;
static_assert(sizeof(Section) == 40 && sizeof(Memory) == 48 && sizeof(Overlapped) == 32, "as on 64-bit Windows");

static bool same(const char *a, const char *b)
{
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
}

#include "../windows/shared_memory.h"

static void file_memory()
{
    HANDLE file = CreateFileA("grows.bin", 0xc0000000, 0, nullptr, 2, 0x80, nullptr);
    u32 done = 0;
    u64 size = 0;
    WriteFile(file, "abc", 3, &done, nullptr);
    file_as_memory(file);
    char text = 0;
    say("and the file has it", GetFileSizeEx(file, &size) && size == 0x18000 && SetFilePointer(file, 0x10000, nullptr, 0) == 0x10000 && ReadFile(file, &text, 1, &done, nullptr) && text == 'x');
    CloseHandle(file), DeleteFileA("grows.bin");
}

static void files()
{
    CreateDirectoryA("system_test", nullptr);
    HANDLE file = CreateFileA("system_test\\one.bin", 0xc0000000, 0, nullptr, 2, 0x80, nullptr);
    u32 done = 0;
    u64 at = 0, size = 0;
    say("a file is written", file != BAD && WriteFile(file, "0123456789", 10, &done, nullptr) && done == 10);
    say("places in it", SetFilePointer(file, -4, nullptr, 2) == 6 && SetFilePointerEx(file, 0x100000000ull, &at, 0) && at == 0x100000000ull && GetFileSizeEx(file, &size) && size == 10);
    char text[16] = {};
    Overlapped where = {0, 0, 3, 0, nullptr};
    say("read from a place", ReadFile(file, text, 4, &done, &where) && done == 4 && same(text, "3456"));
    HANDLE section = CreateFileMappingA(file, nullptr, 4, 0, 10, nullptr);
    char *view = (char *)MapViewOfFile(section, 6, 0, 0, 0);
    say("the file as memory", view && view[9] == '9');
    if (view) view[0] = 'X', UnmapViewOfFile(view);
    CloseHandle(section);
    SetFilePointer(file, 0, nullptr, 0);
    say("and what is written there", ReadFile(file, text, 2, &done, nullptr) && text[0] == 'X' && text[1] == '1');
    CloseHandle(file);
    say("a file that is there cannot be new", CreateFileW(L"system_test\\one.bin", 0x40000000, 0, nullptr, 1, 0, nullptr) == BAD && GetLastError() == 80);
    say("and one that is not cannot be opened", CreateFileA("system_test\\two", 0x80000000, 0, nullptr, 3, 0, nullptr) == BAD && GetLastError() == 2);
    Find found;
    int seen = 0;
    HANDLE search = FindFirstFileA("system_test\\*.bin", &found);
    if (search != BAD) do seen += same(found.name, "one.bin") && found.size == 10; while (FindNextFileA(search, &found));
    say("it is found", seen == 1 && FindClose(search));
    say("and goes", DeleteFileA("system_test\\one.bin") && RemoveDirectoryA("system_test"));
}

static void registry()
{
    HANDLE key = nullptr, inner = nullptr;
    u32 what = 0, kind = 0, size = 8, value = 77, back = 0;
    say("a key of the registry", RegCreateKeyExA(USER_KEYS, "Software\\Kit64Test", 0, nullptr, 0, 0xf003f, nullptr, &key, &what) == 0 && key);
    say("a number in it", RegSetValueExA(key, "number", 0, 4, &value, 4) == 0 && RegQueryValueExA(key, "number", nullptr, &kind, &back, &size) == 0 && kind == 4 && size == 4 && back == 77);
    RegCreateKeyExA((u64)key, "inner", 0, nullptr, 0, 0xf003f, nullptr, &inner, nullptr);
    wchar_t name[20];
    u32 room = 20;
    say("keys in it", RegEnumKeyExW(key, 0, name, &room, nullptr, nullptr, nullptr, nullptr) == 0 && room == 5 && name[0] == 'i' && RegEnumKeyExW(key, 1, name, &(room = 20), nullptr, nullptr, nullptr, nullptr) == 259);
    RegCloseKey(inner);
    say("and it goes", RegDeleteKeyA(key, "inner") == 0 && RegCloseKey(key) == 0 && RegDeleteKeyA((HANDLE)USER_KEYS, "Software\\Kit64Test") == 0);
}

static void memory()
{
    SystemInfo system;
    GetSystemInfo(&system);
    say("pages of 4 KB in places of 64 KB", system.page == 0x1000 && system.grain == 0x10000 && system.processor == 9);
    char *place = (char *)VirtualAlloc(nullptr, 0x100000, 0x2000, 1);
    Memory info = {};
    say("memory is kept free", place && !((u64)place & 0xffff) && VirtualQuery(place + 0x5000, &info, sizeof info) == sizeof info && info.state == 0x2000 && info.size == 0xfb000 && info.allocation == place);
    say("and used by the page", VirtualAlloc(place + 0x3000, 0x1000, 0x1000, 4) == place + 0x3000 && (place[0x3fff] = 5) && VirtualQuery(place + 0x3000, &info, sizeof info) && info.state == 0x1000 &&
        info.size == 0x1000 && info.protect == 4 && info.type == 0x20000);
    u32 before = 0;
    say("protected by the page", VirtualProtect(place + 0x3000, 0x1000, 2, &before) && before == 4 && place[0x3fff] == 5);
    say("and given back", VirtualFree(place + 0x3000, 0x1000, 0x4000) && VirtualQuery(place, &info, sizeof info) && info.size == 0x100000 && VirtualFree(place, 0, 0x8000));
    HANDLE heap = GetProcessHeap();
    char *block = (char *)HeapAlloc(heap, 8, 100);
    say("the heap", block && !((u64)block & 15) && !block[99] && HeapSize(heap, 0, block) == 100 && (block = (char *)HeapReAlloc(heap, 8, block, 5000)) && !block[4999] && HeapFree(heap, 0, block));
}

__declspec(thread) static int of_thread = 3;
static Section section;
static HANDLE event, ready, semaphore, mutex;
static void *lock, *changed;
static int counted, stage, freed;
static u32 slot, flying;
static u32 count(void *how_many)
{
    TlsSetValue(slot, how_many);
    of_thread += (int)(u64)how_many;
    for (int i = 0; i < 1000; ++i) {
        EnterCriticalSection(&section);
        const int now = counted;
        if (i % 100 == 0) Sleep(0);
        counted = now + 1;
        LeaveCriticalSection(&section);
    }
    return TlsGetValue(slot) == how_many ? (u32)of_thread : 0;
}
static u32 play(void *)
{
    SetEvent(ready);
    if (WaitForSingleObject(event, 5000)) return 1;
    AcquireSRWLockExclusive(&lock);
    stage = 1;
    WakeAllConditionVariable(&changed);
    while (stage != 2) if (!SleepConditionVariableSRW(&changed, &lock, 5000, 0)) return 2;
    ReleaseSRWLockExclusive(&lock);
    return 7;
}
static void of_fiber(void *value) { freed += (int)(u64)value; }
static u32 with_slot(void *value) { return FlsSetValue(flying, value), 0; }
static int asked;
static void on_ask(u64 value) { asked += (int)value; }
static u32 sleeper(void *) { return SetEvent(ready), SleepEx(5000, 1); }

static void threads()
{
    InitializeCriticalSection(&section);
    slot = TlsAlloc();
    HANDLE all[4];
    u32 ids[4], codes = 0;
    for (u64 i = 0; i < 4; ++i) all[i] = CreateThread(nullptr, 0, count, (void *)(i + 1), i == 3 ? 4 : 0, &ids[i]);
    say("a thread that has not begun", WaitForSingleObject(all[3], 10) == 0x102 && ResumeThread(all[3]) == 1);
    say("four threads end", WaitForMultipleObjects(4, all, 1, 20000) == 0);
    for (HANDLE thread : all) {
        u32 code = 0;
        GetExitCodeThread(thread, &code), CloseHandle(thread);
        codes = codes * 10 + code;
    }
    say("one at a time in the critical section", counted == 4000);
    say("each with variables of its own", codes == 4567 && of_thread == 3 && !TlsGetValue(slot) && TlsFree(slot));
    say("a critical section twice by one thread", (EnterCriticalSection(&section), TryEnterCriticalSection(&section)) && section.recursion == 2 && section.owner == (void *)(u64)GetCurrentThreadId());
    LeaveCriticalSection(&section), LeaveCriticalSection(&section), DeleteCriticalSection(&section);

    event = CreateEventA(nullptr, 1, 0, nullptr), ready = CreateEventA(nullptr, 0, 0, nullptr);
    HANDLE thread = CreateThread(nullptr, 0x20000, play, nullptr, 0, nullptr);
    say("an event tells that it is ready", WaitForSingleObject(ready, 5000) == 0 && WaitForSingleObject(ready, 0) == 0x102);
    SetEvent(event);
    AcquireSRWLockExclusive(&lock);
    bool in_time = true;
    while (in_time && stage != 1) in_time = SleepConditionVariableSRW(&changed, &lock, 5000, 0);
    stage = 2;
    WakeAllConditionVariable(&changed), ReleaseSRWLockExclusive(&lock);
    u32 code = 0;
    say("a lock and a condition", in_time && WaitForSingleObject(thread, 5000) == 0 && GetExitCodeThread(thread, &code) && code == 7);
    CloseHandle(thread), ResetEvent(event);

    semaphore = CreateSemaphoreA(nullptr, 1, 3, nullptr), mutex = CreateMutexA(nullptr, 1, nullptr);
    int before = 0;
    say("a semaphore counts", WaitForSingleObject(semaphore, 0) == 0 && WaitForSingleObject(semaphore, 0) == 0x102 && ReleaseSemaphore(semaphore, 2, &before) && before == 0 && !ReleaseSemaphore(semaphore, 2, nullptr));
    const HANDLE some[3] = {event, semaphore, mutex};
    say("the first of several", WaitForMultipleObjects(3, some, 0, 1000) == 1 && ReleaseMutex(mutex));

    thread = CreateThread(nullptr, 0, sleeper, nullptr, 0, nullptr);
    WaitForSingleObject(ready, 5000);
    say("a call for a thread that sleeps", QueueUserAPC(on_ask, thread, 5) && WaitForSingleObject(thread, 3000) == 0 && GetExitCodeThread(thread, &code) && code == 0xc0 && asked == 5);
    CloseHandle(thread);
    flying = FlsAlloc(of_fiber);
    thread = CreateThread(nullptr, 0, with_slot, (void *)9, 0, nullptr);
    say("a value is given back as its thread ends", WaitForSingleObject(thread, 3000) == 0 && freed == 9);
    CloseHandle(thread);

    u64 start = 0, end = 0, second = 0;
    QueryPerformanceFrequency(&second), QueryPerformanceCounter(&start);
    const u32 tick = GetTickCount();
    Sleep(50);
    QueryPerformanceCounter(&end);
    say("clocks go on together", (end - start) * 1000 / second >= 49 && (end - start) * 1000 / second < 2000 && GetTickCount() - tick >= 49);
}

// The page with the time that Windows shows every program. The program reads it as the runtime of Go does, and in all other ways compilers have.
template <class T> static T shared(u64 at) { return *(const volatile T *)(0x7ffe0000 + at); }
API void GetSystemTimeAsFileTime(u64 *);
API u64 GetTickCount64();
static u64 shared_time(u64 at)
{
    for (;;) {
        const u32 high = shared<u32>(at + 4), low = shared<u32>(at);
        if (high == shared<u32>(at + 8)) return (u64)high << 32 | low;
    }
}
static void shared_page()
{
    u64 before = 0, after = 0, count = 0;
    GetSystemTimeAsFileTime(&before);
    const u64 now = shared_time(0x14);
    GetSystemTimeAsFileTime(&after);
    say("the shared page has the time", now >= before && now <= after);
    QueryPerformanceCounter(&count);
    say("and how long the PC runs", shared_time(8) >= count && shared_time(8) - count < 10000000);
    const u64 ticks = (shared_time(0x320) * shared<u32>(4)) >> 24, tick = GetTickCount64();
    say("in ticks as well", tick - ticks < 1000 || ticks - tick < 16);
    say("and what Windows it is", shared<u32>(0x26c) == 10 && shared<u32>(0x270) == 0 && shared<u32>(0x264) == 1 && shared<unsigned char>(0x268) == 1);
    static const wchar_t ROOT[] = L"C:\\Windows";
    bool same = true;
    for (int i = 0; i < 11; ++i) same = same && shared<u16>(0x30 + 2 * i) == ROOT[i];
    say("and its folder", same);
    unsigned char whole[64];
    for (int i = 0; i < 64; ++i) whole[i] = shared<unsigned char>(0x274 + i);
    const u64 eight = shared<u64>(0x274);
    say("in one or in parts", eight == *(u64 *)whole && whole[10] == 1 && (int)shared<signed char>(0x268) == 1 && shared<double>(0x274) == *(double *)whole);
    // Something else there is still no memory.
    bool caught = false;
    __try { shared<u32>(0x2000); } __except (1) { caught = true; }
    say("beside it is nothing", caught);
}

struct Authority { unsigned char value[6]; };
API int AllocateAndInitializeSid(const Authority *, unsigned char, u32, u32, u32, u32, u32, u32, u32, u32, void **);
API int CheckTokenMembership(HANDLE, void *, int *);
API int ConvertSidToStringSidW(void *, wchar_t **);
API int CopySid(u32, void *, void *);
API int EqualSid(void *, void *);
API void *FreeSid(void *);
API u32 GetLengthSid(void *);
API u32 *GetSidSubAuthority(void *, u32);
API unsigned char *GetSidSubAuthorityCount(void *);
API int IsValidSid(void *);
API int LookupAccountSidW(const wchar_t *, void *, wchar_t *, u32 *, wchar_t *, u32 *, u32 *);
API void *LocalFree(void *);
static void identifiers()
{
    const Authority nt = {{0, 0, 0, 0, 0, 5}}, world = {{0, 0, 0, 0, 0, 1}};
    void *administrators = nullptr, *everyone = nullptr;
    say("security identifiers", AllocateAndInitializeSid(&nt, 2, 32, 544, 0, 0, 0, 0, 0, 0, &administrators) && AllocateAndInitializeSid(&world, 1, 0, 0, 0, 0, 0, 0, 0, 0, &everyone) && IsValidSid(administrators));
    say("their parts", GetLengthSid(administrators) == 16 && *GetSidSubAuthorityCount(administrators) == 2 && *GetSidSubAuthority(administrators, 1) == 544 && !EqualSid(administrators, everyone));
    u32 copy[4] = {}, letters = 0;
    say("a copy", !CopySid(15, copy, administrators) && GetLastError() == 122 && CopySid(sizeof copy, copy, administrators) && EqualSid(copy, administrators));
    wchar_t *text = nullptr;
    static const wchar_t WRITTEN[] = L"S-1-5-32-544";
    bool same = ConvertSidToStringSidW(administrators, &text) && text;
    for (int i = 0; same && i < 13; ++i) same = text[i] == WRITTEN[i];
    say("written out", same && !LocalFree(text));
    int is_one = 5, is_other = 5;
    say("the player is an ordinary user", CheckTokenMembership(nullptr, administrators, &is_one) && !is_one && CheckTokenMembership(nullptr, everyone, &is_other) && is_other == 1);
    say("whose name is not told", !LookupAccountSidW(nullptr, everyone, nullptr, &letters, nullptr, &letters, nullptr) && GetLastError() == 1332);
    FreeSid(administrators), FreeSid(everyone);
}

static void *main_fiber, *other_fiber;
static int turns;
static void on_fiber(void *value)
{
    for (int own = (int)(u64)value;;) {
        turns = turns * 10 + own++;
        SwitchToFiber(main_fiber);
    }
}

// Coroutines that the program makes itself, on memory of its own: Windows does not know of them. Go's runtime works so.
__attribute__((naked)) static void change(u64 *, u64)
{
    __asm__("pushq %rbp\npushq %rbx\npushq %rsi\npushq %rdi\npushq %r12\npushq %r13\npushq %r14\npushq %r15\nmovq %rsp, (%rcx)\nmovq %rdx, %rsp\n"
            "popq %r15\npopq %r14\npopq %r13\npopq %r12\npopq %rdi\npopq %rsi\npopq %rbx\npopq %rbp\nretq");
}
static u64 main_place, places[3];
static int steps;
__declspec(noinline) static void deeper(int i, int left)
{
    if (left) deeper(i, left - 1);
    else steps = steps * 10 + i, change(&places[i], i == 2 ? main_place : places[i + 1]);
    steps += left == 3;
}
template <int I> static void coroutine() { for (;;) deeper(I, I + 2); }
// Go looks at the last error, and clears it, in the thread's block and not with a call.
static u32 block_error()
{
    u32 value;
    __asm__ volatile("movl %%gs:0x68, %0" : "=r"(value) : : "memory");
    return value;
}
static void last_error()
{
    say("the last error lies in the thread's block", CreateFileA("system_test\\none", 0x80000000, 0, nullptr, 3, 0, nullptr) == BAD && block_error() != 0 && block_error() == GetLastError());
    __asm__ volatile("movl $77, %%gs:0x68" : : : "memory");
    say("and is taken from there", GetLastError() == 77 && block_error() == 77);
    HANDLE thread = CreateThread(nullptr, 0, [](void *) -> u32 { const u32 before = block_error(); __asm__ volatile("movl $5, %%gs:0x68" : : : "memory"); Sleep(1); return before * 10 + GetLastError(); }, nullptr, 0, nullptr);
    u32 code = 0;
    __asm__ volatile("movl $77, %%gs:0x68" : : : "memory"); // CreateThread may leave any number
    const u32 waited = WaitForSingleObject(thread, 5000);
    say("for each thread its own", waited == 0 && GetExitCodeThread(thread, &code) && code == 5 && GetLastError() == 77);
}
static void own_stacks()
{
    void (*const begins[])() = {coroutine<0>, coroutine<1>, coroutine<2>};
    for (int i = 0; i < 3; ++i) {
        u64 *top = (u64 *)((char *)VirtualAlloc(nullptr, 0x10000, 0x3000, 4) + 0xff00);
        *--top = 0, *--top = (u64)begins[i], top -= 8;
        places[i] = (u64)top;
    }
    change(&main_place, places[0]);
    say("coroutines on stacks of their own", steps == 12);
    steps = 0;
    for (int i = 0; i < 5000; ++i) change(&main_place, places[i % 3]), steps = 0;
    say("many times over", !steps);
    steps = 7; // the coroutine adds one as it leaves deeper(), and then puts a 2 behind it
    HANDLE thread = CreateThread(nullptr, 0, [](void *) -> u32 { change(&main_place, places[2]); return 5; }, nullptr, 0, nullptr);
    u32 code = 0;
    say("and from another thread", WaitForSingleObject(thread, 5000) == 0 && GetExitCodeThread(thread, &code) && code == 5 && steps == 82);
    say("a look at the program itself gives nothing away", WaitForSingleObject((HANDLE)-1, 0) == 0x102 && WaitForSingleObject((HANDLE)-1, 20) == 0x102);
}
extern "C" void start()
{
    { OwnFolder folder; files(); }
    registry();
    memory();
    ::shared_memory();
    { OwnFolder folder; file_memory(); } // another copy of this test may run beside it
    threads();
    shared_page();
    identifiers();
    main_fiber = ConvertThreadToFiber(nullptr), other_fiber = CreateFiber(0, on_fiber, (void *)4);
    SwitchToFiber(other_fiber), SwitchToFiber(other_fiber), SwitchToFiber(other_fiber);
    say("fibers take turns", turns == 456);
    DeleteFiber(other_fiber);
    last_error();
    own_stacks();
    ExitProcess(failures);
}
