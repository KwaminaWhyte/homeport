// A 32-bit Windows program that stands still for twelve seconds and then goes on, for test_freeze.py: its main thread wants a
// lock that a second thread holds while it waits for an event nobody sets.
#include "report.h"

API int __stdcall PeekMessageA(Message *, HANDLE, u32, u32, u32);

static Lock lock;
static HANDLE nobody, holding;
static u32 __stdcall holder(void *)
{
    EnterCriticalSection(&lock);
    SetEvent(holding);
    WaitForSingleObject(nobody, 12000);
    LeaveCriticalSection(&lock);
    return 0;
}
static u32 __stdcall never_let_go(void *) { return 0; }

extern "C" void __stdcall start()
{
    Message message;
    InitializeCriticalSection(&lock);
    nobody = CreateEventA(nullptr, 1, 0, nullptr);
    holding = CreateEventA(nullptr, 1, 0, nullptr);
    HANDLE one = CreateThread(nullptr, 0, holder, nullptr, 0, nullptr);
    CreateThread(nullptr, 0, never_let_go, nullptr, 4, nullptr); // suspended
    WaitForSingleObject(holding, FOREVER);
    EnterCriticalSection(&lock);
    say("the lock came at last", true);
    LeaveCriticalSection(&lock);
    say("the holder ended", WaitForSingleObject(one, FOREVER) == 0);
    for (int i = 0; i < 25; ++i) PeekMessageA(&message, nullptr, 0, 0, 1), Sleep(100);
    ExitProcess(failures);
}
