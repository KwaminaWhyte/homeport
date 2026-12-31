// A DLL that only modules_holds.dll needs: it runs for as long as something holds it.
#include "../tiny_windows.h"
#include "module_tls.h"

extern "C" __declspec(dllimport) void __stdcall OutputDebugStringA(const char *);
static __declspec(thread) int own = 31;
static __declspec(thread) int own_zero;
extern "C" int __stdcall DllMain(void *, u32 reason, void *)
{
    if (reason == 1) OutputDebugStringA("held begins\n");
    if (reason == 0) OutputDebugStringA("held ends\n");
    return 1;
}
extern "C" void __stdcall ModuleTlsCallback(void *, u32, void *) {}
extern "C" int __cdecl ModHeld_Count() { return own_zero += 100, ++own + own_zero; }
