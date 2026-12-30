// See programs.h.
#include "report.h"
API void *__stdcall LoadLibraryA(const char *);
API void *__stdcall GetProcAddress(void *, const char *);
#include "programs.h"

extern "C" void __stdcall start() { ExitProcess(programs::all("msvcrt.dll")); }
