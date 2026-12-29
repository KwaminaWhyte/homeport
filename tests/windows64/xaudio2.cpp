// The 32-bit program of the same name, as a 64-bit one: numbers with a point among the arguments, and callbacks into the program.
#include "report.h"

API HANDLE CreateEventA(void *, int, int, const char *);
API int SetEvent(HANDLE);
API u32 WaitForSingleObject(HANDLE, u32);
API u32 GetCurrentThreadId();
#include "../windows/xaudio2.h"

extern "C" void start()
{
    test_xaudio2();
    OutputDebugStringA(failures ? "FAILED\n" : "all good\n");
    ExitProcess(failures);
}
