// Loaded and freed by the program. It needs modules_held.dll, which goes with it.
#include "../tiny_windows.h"
#include "module_tls.h"

extern "C" __declspec(dllimport) int __cdecl ModHeld_Count();
static __declspec(thread) int own = 5;
extern "C" int __stdcall DllMain(void *, u32, void *) { return 1; }
extern "C" void __stdcall ModuleTlsCallback(void *, u32, void *) {}
extern "C" int __cdecl ModHolds_Count() { return ModHeld_Count() * 1000 + ++own; }
extern "C" void *__cdecl ModHolds_Place() { return (void *)&ModHolds_Count; }
