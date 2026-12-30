#include "../tiny_windows.h"
#include "module_tls.h"

static int attach_count, detach_count;

extern "C" int __stdcall DllMain(void *base, u32 reason, void *reserved)
{
    (void)base;
    (void)reserved;
    if (reason == 1) ++attach_count;
    else if (reason == 0) ++detach_count;
    return 1;
}

extern "C" void __stdcall ModuleTlsCallback(void *base, u32 reason, void *reserved)
{
    (void)base;
    (void)reason;
    (void)reserved;
}

extern "C" int __cdecl ModDyn_Value() { return 55; }
// The program gives something too, as one with plug-ins does.
extern "C" __declspec(dllimport) int __cdecl program_adds(int);
extern "C" __declspec(dllimport) int program_value;
extern "C" int __cdecl ModDyn_Asks(int value) { return program_adds(value) * 10 + program_value; }
extern "C" int __cdecl ModDyn_AttachCount() { return attach_count; }
extern "C" int __cdecl ModDyn_DetachCount() { return detach_count; }
