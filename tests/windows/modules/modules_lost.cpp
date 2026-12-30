// A DLL that Windows does not load: it wants a function that modules_b.dll does not have.
#include "../tiny_windows.h"
extern "C" __declspec(dllimport) int __cdecl ModB_NotThere();
extern "C" int __stdcall DllMain(void *, u32, void *) { return 1; }
extern "C" int __cdecl ModLost_Value() { return ModB_NotThere(); }
