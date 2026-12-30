// The 64-bit form of tests/windows/freeze.cpp, for test_freeze.py: its main thread wants a lock that a second thread holds
// while it waits for an event nobody sets.
#include "report.h"
struct Message { HANDLE window; u32 what; u64 w, l; u32 time; int x, y; };
struct Section { u64 parts[5]; };
API int PeekMessageA(Message *, HANDLE, u32, u32, u32);
API void InitializeCriticalSection(Section *);
API void EnterCriticalSection(Section *);
API void LeaveCriticalSection(Section *);
API HANDLE CreateEventA(void *, int, int, const char *);
API int SetEvent(HANDLE);
API u32 WaitForSingleObject(HANDLE, u32);
API HANDLE CreateThread(void *, u64, u32 (*)(void *), void *, u32, u32 *);

static Section lock;
static HANDLE nobody, holding;
API int SetThreadDescription(HANDLE, const wchar_t *);
API void RaiseException(u32, u32, u32, const u64 *);
static u32 holder(void *)
{
    SetThreadDescription((HANDLE)-2, L"the loader");
    EnterCriticalSection(&lock);
    SetEvent(holding);
    WaitForSingleObject(nobody, 12000);
    LeaveCriticalSection(&lock);
    return 0;
}
static u32 never_let_go(void *) { return 0; }

extern "C" void start()
{
    Message message;
    const u64 name[] = {0x1000, (u64)"the player", 0xffffffff}; // as Visual C++'s documentation names a thread
    __try { RaiseException(0x406d1388, 0, 3, name); } __except (1) {}
    InitializeCriticalSection(&lock);
    nobody = CreateEventA(nullptr, 1, 0, nullptr);
    holding = CreateEventA(nullptr, 1, 0, nullptr);
    HANDLE one = CreateThread(nullptr, 0, holder, nullptr, 0, nullptr);
    CreateThread(nullptr, 0, never_let_go, nullptr, 4, nullptr); // suspended
    WaitForSingleObject(holding, ~0u);
    EnterCriticalSection(&lock);
    say("the lock came at last", true);
    LeaveCriticalSection(&lock);
    say("the holder ended", WaitForSingleObject(one, ~0u) == 0);
    for (int i = 0; i < 25; ++i) PeekMessageA(&message, nullptr, 0, 0, 1), Sleep(100);
    ExitProcess(failures);
}
