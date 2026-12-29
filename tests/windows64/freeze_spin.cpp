// The 64-bit form of tests/windows/freeze_spin.cpp: goes round and round for twelve seconds, looking at a variable that a
// second thread sets, and then goes on.
#include "report.h"
struct Message { HANDLE window; u32 what; u64 w, l; u32 time; int x, y; };
API int PeekMessageA(Message *, HANDLE, u32, u32, u32);
API HANDLE CreateThread(void *, u64, u32 (*)(void *), void *, u32, u32 *);

static volatile u32 flag;
static u32 sets_flag(void *) { return Sleep(12000), flag = 1, 0; }

extern "C" void start()
{
    Message message;
    CreateThread(nullptr, 0, sets_flag, nullptr, 0, nullptr);
    while (!flag) { }
    say("the variable changed at last", true);
    for (int i = 0; i < 25; ++i) PeekMessageA(&message, nullptr, 0, 0, 1), Sleep(100);
    ExitProcess(failures);
}
