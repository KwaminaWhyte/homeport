// See tests/windows/sent.h.
#include "report.h"
#include "../windows/sent.h"

extern "C" void start() { ExitProcess(sent::all()); }
