// A 64-bit Windows program that plays sound with WASAPI. Its exit code is the number of failures.
#include "report.h"

API HANDLE CreateEventA(void *, int, int, const char *);
API int CloseHandle(HANDLE);
API void Sleep(u32);
API u32 WaitForSingleObject(HANDLE, u32);
#include "../windows/wasapi.h"

extern "C" void start()
{
    test_wasapi();
    OutputDebugStringA(failures ? "FAILED\n" : "all good\n");
    ExitProcess(failures);
}
