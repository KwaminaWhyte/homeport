// A DLL that the program loads later. It calls the other one.
#include "module.h"
static void *own;
extern "C" int DllMain(void *module, u32 why, void *)
{
    if (why == 0) OutputDebugStringA("ok      the later DLL is told that it goes\n");
    return own = module, 1;
}
static int twice(int value, void *) { return value * 2; }
extern "C" int late_sum(int times) { return module_calls(twice, nullptr, times) + module_value; }
// The program gives something too, as one with plug-ins does.
extern "C" __declspec(dllimport) int program_adds(int);
extern "C" __declspec(dllimport) int program_value;
extern "C" int late_asks(int value) { return program_adds(value) * 10 + program_value; }
extern "C" void *late_module() { return own; }
static int counted = 5, more[2000];
extern "C" int late_counts() { return more[1999] += 100, ++counted + more[1999]; }
