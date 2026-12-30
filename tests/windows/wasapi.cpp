// A 32-bit Windows program that plays sound with WASAPI. Its exit code is the number of failures.
#include "report.h"

API HANDLE __stdcall LoadLibraryA(const char *);
API void *__stdcall GetProcAddress(HANDLE, const char *);
#include "wasapi.h"

extern "C" void start()
{
    test_wasapi();
    OutputDebugStringA(failures ? "FAILED\n" : "all good\n");
    ExitProcess(failures);
}
