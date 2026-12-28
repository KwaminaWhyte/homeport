// For test_freeze.py: goes round and round for twelve seconds, looking at a variable that a second thread sets, and then goes on.
#include "report.h"

API int __stdcall PeekMessageA(Message *, HANDLE, u32, u32, u32);

static volatile u32 flag;
static u32 __stdcall sets_flag(void *) { return Sleep(12000), flag = 1, 0; }

extern "C" void __stdcall start()
{
    Message message;
    CreateThread(nullptr, 0, sets_flag, nullptr, 0, nullptr);
    while (!flag) { }
    say("the variable changed at last", true);
    for (int i = 0; i < 25; ++i) PeekMessageA(&message, nullptr, 0, 0, 1), Sleep(100);
    ExitProcess(failures);
}
