// A DLL that Windows does not load: it wants a function that module_one.dll does not have.
#include "module.h"
extern "C" __declspec(dllimport) int module_not_there();
extern "C" int DllMain(void *, u32, void *) { return 1; }
extern "C" int lost_value() { return module_not_there(); }
