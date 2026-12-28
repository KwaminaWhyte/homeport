#include "../tiny_windows.h"
#include "module_tls.h"

extern "C" int __declspec(dllimport) __cdecl ModB_Ready();
extern "C" __declspec(dllimport) int __stdcall TlsFree(u32);
extern "C" int __declspec(dllimport) __cdecl ModB_Value();

typedef unsigned int u32ptr;
static int process_attach, process_detach, dll_thread_attach, dll_thread_detach;
static int tls_process_attach, tls_process_detach, tls_thread_attach, tls_thread_detach;
static int b_ready_at_attach, order_bad;
static __declspec(thread) int a_tls = 11;

extern "C" int __stdcall DllMain(void *base, u32 reason, void *reserved)
{
    (void)reserved;
    if (reason == 1) {
        ++process_attach;
        b_ready_at_attach = ModB_Ready();
        if (tls_process_attach != 1) order_bad = 1;
    } else if (reason == 0) {
        ++process_detach;
    } else if (reason == 2) {
        ++dll_thread_attach;
        if (tls_thread_attach != dll_thread_attach) order_bad = 1;
    } else if (reason == 3) {
        ++dll_thread_detach;
        if (tls_thread_detach + 1 != dll_thread_detach) order_bad = 1;
    }
    return 1;
}

extern "C" void __stdcall ModuleTlsCallback(void *base, u32 reason, void *reserved)
{
    (void)base;
    (void)reserved;
    if (reason == 1) ++tls_process_attach;
    else if (reason == 0) ++tls_process_detach;
    else if (reason == 2) {
        ++tls_thread_attach;
        if (dll_thread_attach + 1 != tls_thread_attach) order_bad = 1;
    } else if (reason == 3) {
        ++tls_thread_detach;
        if (tls_thread_detach != dll_thread_detach) order_bad = 1;
    }
}

extern "C" int __cdecl ModA_Value() { return a_tls + process_attach * 100; }
extern "C" int __cdecl ModA_GetTls() { return a_tls; }
extern "C" void __cdecl ModA_SetTls(int value) { a_tls = value; }
extern "C" int __cdecl ModA_ProcessAttach() { return process_attach; }
extern "C" int __cdecl ModA_ProcessDetach() { return process_detach; }
extern "C" int __cdecl ModA_DllThreadAttach() { return dll_thread_attach; }
extern "C" int __cdecl ModA_DllThreadDetach() { return dll_thread_detach; }
extern "C" int __cdecl ModA_TlsProcessAttach() { return tls_process_attach; }
extern "C" int __cdecl ModA_TlsProcessDetach() { return tls_process_detach; }
extern "C" int __cdecl ModA_TlsThreadAttach() { return tls_thread_attach; }
extern "C" int __cdecl ModA_TlsThreadDetach() { return tls_thread_detach; }
extern "C" int __cdecl ModA_BReadyAtAttach() { return b_ready_at_attach; }
extern "C" int __cdecl ModA_OrderBad() { return order_bad; }

static u32 dynamic_slot = 0xffffffffu;
extern "C" u32 __cdecl ModA_AllocSlot() { return dynamic_slot = TlsAlloc(); }
extern "C" int __cdecl ModA_GetSlot() { return (int)(u32ptr)TlsGetValue(dynamic_slot); }
extern "C" void __cdecl ModA_SetSlot(int value) { TlsSetValue(dynamic_slot, (void *)(u32ptr)value); }
extern "C" int __cdecl ModA_FreeSlot() { return TlsFree(dynamic_slot); }
