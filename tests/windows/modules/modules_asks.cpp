// A plug-in that Windows does not load: it wants a function that the program itself does not have.
#include "../tiny_windows.h"
extern "C" __declspec(dllimport) int __cdecl program_has_not();
extern "C" int __stdcall DllMain(void *, u32, void *) { return 1; }
extern "C" int __cdecl ModAsks_Value() { return program_has_not(); }
