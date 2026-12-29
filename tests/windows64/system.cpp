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

static void *main_fiber, *other_fiber;
static int turns;
static void on_fiber(void *value)
{
    for (int own = (int)(u64)value;;) {
        turns = turns * 10 + own++;
        SwitchToFiber(main_fiber);
    }
}
extern "C" void start()
{
    { OwnFolder folder; files(); }
    registry();
    memory();
    threads();
    main_fiber = ConvertThreadToFiber(nullptr), other_fiber = CreateFiber(0, on_fiber, (void *)4);
    SwitchToFiber(other_fiber), SwitchToFiber(other_fiber), SwitchToFiber(other_fiber);
    say("fibers take turns", turns == 456);
    DeleteFiber(other_fiber);
    ExitProcess(failures);
}
