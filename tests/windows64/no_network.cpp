#include "report.h"
#include "../windows/no_network.h"

API const char *__stdcall GetCommandLineA();

extern "C" void __stdcall start()
{
    char last = 0; // of its command line: "off" or "on"
    for (const char *at = GetCommandLineA(); *at; ++at) last = *at;
    network(last == 'f');
    ExitProcess(failures);
}
