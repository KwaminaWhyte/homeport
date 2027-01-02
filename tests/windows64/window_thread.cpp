// See tests/windows/window_thread.h.
#include "report.h"
#include "../windows/window_thread.h"

extern "C" void start() { ExitProcess(window_thread::run()); }
