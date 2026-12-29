// A 32-bit Windows program that plays sound with XAudio2: several versions of it, the program's own callbacks and effects,
// the effects that come with it, and X3DAudio. Its exit code is the number of failures.
#include "report.h"

API HANDLE __stdcall LoadLibraryA(const char *);
API void *__stdcall GetProcAddress(HANDLE, const char *);
#include "xaudio2.h"

extern "C" void start()
{
    test_xaudio2();
    OutputDebugStringA(failures ? "FAILED\n" : "all good\n");
    ExitProcess(failures);
}
