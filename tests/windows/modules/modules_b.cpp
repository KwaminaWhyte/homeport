#include "../tiny_windows.h"
#include "module_tls.h"

static int ready;
static __declspec(thread) int b_tls = 23;

extern "C" int __stdcall DllMain(void *base, u32 reason, void *reserved)
{
    (void)base;
    (void)reserved;
    if (reason == 1) ready = 1;
    return 1;
}

extern "C" void __stdcall ModuleTlsCallback(void *base, u32 reason, void *reserved)
{
    (void)base;
    (void)reason;
    (void)reserved;
}

extern "C" int __cdecl ModB_Value() { return 7; }
extern "C" int __cdecl ModB_Ready() { return ready; }
extern "C" int __cdecl ModB_GetTls() { return b_tls; }
extern "C" void __cdecl ModB_SetTls(int value) { b_tls = value; }
