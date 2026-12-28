#include "../tiny_windows.h"
#include "module_tls.h"

static int attempts;

extern "C" int __stdcall DllMain(void *base, u32 reason, void *reserved)
{
    (void)base;
    (void)reserved;
    if (reason == 1) {
        ++attempts;
        return 0; // DLL_PROCESS_ATTACH fails
    }
    return 1;
}

extern "C" void __stdcall ModuleTlsCallback(void *base, u32 reason, void *reserved)
{
    (void)base;
    (void)reason;
    (void)reserved;
}

extern "C" int __cdecl ModFail_Value() { return attempts; }
