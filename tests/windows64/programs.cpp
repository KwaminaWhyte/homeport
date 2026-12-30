// See tests/windows/programs.h.
#include "report.h"
#include "../windows/programs.h"

extern "C" void start() { ExitProcess(programs::all("ucrtbase.dll")); }
