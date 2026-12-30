// See sent.h.
#include "report.h"
#include "sent.h"

extern "C" void __stdcall start() { ExitProcess(sent::all()); }
