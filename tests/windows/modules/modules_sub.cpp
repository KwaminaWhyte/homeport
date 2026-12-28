#include "../tiny_windows.h"
#include "module_tls.h"

extern "C" int __stdcall DllMain(void *base, u32 reason, void *reserved)
{
    (void)base;
    (void)reserved;
    return reason == 1 ? 1 : 1;
}

extern "C" void __stdcall ModuleTlsCallback(void *base, u32 reason, void *reserved)
{
    (void)base;
    (void)reason;
    (void)reserved;
}

extern "C" int __cdecl ModSub_Value() { return 99; }
