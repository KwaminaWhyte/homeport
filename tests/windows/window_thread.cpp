// See window_thread.h.
#include "report.h"
#include "window_thread.h"

extern "C" void __stdcall start() { ExitProcess(window_thread::run()); }
