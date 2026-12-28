#include "../tiny_windows.h"
#include "module_tls.h"

extern "C" __declspec(dllimport) int __stdcall DisableThreadLibraryCalls(HANDLE);

static int process_attach, thread_attach, thread_detach;

extern "C" int __stdcall DllMain(void *base, u32 reason, void *reserved)
{
    (void)reserved;
    if (reason == 1) {
        ++process_attach;
        DisableThreadLibraryCalls((HANDLE)base);
    } else if (reason == 2) {
        ++thread_attach;
    } else if (reason == 3) {
        ++thread_detach;
    }
    return 1;
}

extern "C" void __stdcall ModuleTlsCallback(void *base, u32 reason, void *reserved)
{
    (void)base;
    (void)reason;
    (void)reserved;
}

extern "C" int __cdecl ModQuiet_Value() { return 3; }
extern "C" int __cdecl ModQuiet_Attach() { return process_attach; }
extern "C" int __cdecl ModQuiet_ThreadAttach() { return thread_attach; }
extern "C" int __cdecl ModQuiet_ThreadDetach() { return thread_detach; }
