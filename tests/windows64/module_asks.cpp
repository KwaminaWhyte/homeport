// A plug-in that Windows does not load: it wants a function that the program itself does not have.
#include "module.h"
extern "C" __declspec(dllimport) int program_has_not();
extern "C" int DllMain(void *, u32, void *) { return 1; }
extern "C" int asks_value() { return program_has_not(); }
