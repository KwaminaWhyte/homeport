// Converted multi-module test: forwarded exports, per-module TLS and DllMain notifications, LoadLibrary/FreeLibrary,
// DisableThreadLibraryCalls, a failing DllMain and a subfolder .ocx discovered while converting.
#include "../report.h"

API HANDLE __stdcall LoadLibraryA(const char *);
API HANDLE __stdcall GetModuleHandleA(const char *);
API int __stdcall FreeLibrary(HANDLE);
API void *__stdcall GetProcAddress(HANDLE, const void *);
API HANDLE __stdcall LoadLibraryExA(const char *, HANDLE, u32);
API int __stdcall LoadStringA(HANDLE, u32, char *, int);
API int __stdcall LoadStringW(HANDLE, u32, wchar_t *, int);
API HANDLE __stdcall FindResourceA(HANDLE, const char *, const char *);
API HANDLE __stdcall LoadResource(HANDLE, HANDLE);
API u32 __stdcall SizeofResource(HANDLE, HANDLE);
API u32 __stdcall GetModuleFileNameA(HANDLE, char *, u32);

extern "C" __declspec(dllimport) int __cdecl ModA_Value();
extern "C" __declspec(dllimport) int __cdecl ModA_GetTls();
extern "C" __declspec(dllimport) void __cdecl ModA_SetTls(int);
extern "C" __declspec(dllimport) int __cdecl ModA_ProcessAttach();
extern "C" __declspec(dllimport) int __cdecl ModA_DllThreadAttach();
extern "C" __declspec(dllimport) int __cdecl ModA_DllThreadDetach();
extern "C" __declspec(dllimport) int __cdecl ModA_TlsProcessAttach();
extern "C" __declspec(dllimport) int __cdecl ModA_TlsThreadAttach();
extern "C" __declspec(dllimport) int __cdecl ModA_TlsThreadDetach();
extern "C" __declspec(dllimport) int __cdecl ModA_BReadyAtAttach();
extern "C" __declspec(dllimport) int __cdecl ModA_OrderBad();
extern "C" __declspec(dllimport) u32 __declspec(dllimport) __cdecl ModA_AllocSlot();
extern "C" __declspec(dllimport) int __cdecl ModA_GetSlot();
extern "C" __declspec(dllimport) void __cdecl ModA_SetSlot(int);
extern "C" __declspec(dllimport) int __cdecl ModA_FreeSlot();
extern "C" __declspec(dllimport) u32 __cdecl ModA_ForwardToKernel();
extern "C" __declspec(dllimport) int __cdecl ModA_ForwardToB();
extern "C" __declspec(dllimport) u32 __cdecl ModA_Chain();
extern "C" __declspec(dllimport) int __cdecl ModA_ForwardOrdinal();
extern "C" __declspec(dllimport) int __cdecl ModB_Value();
extern "C" __declspec(dllimport) int __cdecl ModB_Ready();
extern "C" __declspec(dllimport) int __cdecl ModB_GetTls();
extern "C" __declspec(dllimport) void __cdecl ModB_SetTls(int);
extern "C" __declspec(dllimport) int __cdecl ModSub_Value();

typedef int (__cdecl *IntFn)();
typedef u32 (__cdecl *U32Fn)();

static int thread_a, thread_b, thread_slot;
static u32 __stdcall tls_thread(void *)
{
    thread_a = ModA_GetTls();
    thread_b = ModB_GetTls();
    thread_slot = ModA_GetSlot();
    ModA_SetSlot(88);
    ModA_SetTls(31);
    ModB_SetTls(41);
    return 0;
}

static IntFn quiet_value;
static int quiet_called;
static u32 __stdcall quiet_thread(void *)
{
    quiet_called = quiet_value();
    return 0;
}

static void modules()
{
    say("forwarded export reaches another module", ModA_ForwardToB() == 7);
    say("forwarded export by ordinal reaches another module", ModA_ForwardOrdinal() == 7);
    say("forwarded export reaches the bridge", ModA_ForwardToKernel() == GetTickCount());
    say("forwarded chain reaches the bridge", ModA_Chain() == GetTickCount());
    say("subfolder .ocx was converted and imported", ModSub_Value() == 99);
    say("dependency DllMain ran first", ModA_BReadyAtAttach() == 1);
    say("process attach TLS callback and DllMain ran", ModA_TlsProcessAttach() == 1 && ModA_ProcessAttach() == 1 && ModB_Ready() == 1);
    say("module TLS starts at its template", ModA_GetTls() == 11 && ModB_GetTls() == 23 && ModA_Value() == 111);
    ModA_SetTls(21);
    ModB_SetTls(22);
    HANDLE thread = CreateThread(nullptr, 0, tls_thread, nullptr, 0, nullptr);
    WaitForSingleObject(thread, FOREVER);
    CloseHandle(thread);
    say("a new thread gets fresh module TLS", thread_a == 11 && thread_b == 23);
    say("the main thread keeps its module TLS", ModA_GetTls() == 21 && ModB_GetTls() == 22);
    say("DllMain saw thread attach and detach", ModA_DllThreadAttach() == 1 && ModA_DllThreadDetach() == 1);
    say("TLS callbacks saw thread attach and detach", ModA_TlsThreadAttach() == 1 && ModA_TlsThreadDetach() == 1);
    say("TLS callbacks run around DllMain in order", ModA_OrderBad() == 0);
    u32 slot = ModA_AllocSlot();
    say("TlsAlloc works beside module TLS", slot != 0xffffffffu);
    ModA_SetSlot(77);
    thread_a = thread_b = thread_slot = 0;
    thread = CreateThread(nullptr, 0, tls_thread, nullptr, 0, nullptr);
    WaitForSingleObject(thread, FOREVER);
    CloseHandle(thread);
    say("TlsGetValue/TlsSetValue are per thread", thread_a == 11 && thread_b == 23 && thread_slot == 0 && ModA_GetSlot() == 77);
    say("TlsFree frees the slot", ModA_FreeSlot() != 0);
    HANDLE module = GetModuleHandleA("modules_a.dll");
    auto to_b = (IntFn)GetProcAddress(module, "ModA_ForwardToB");
    auto ordinal_b = (IntFn)GetProcAddress(module, "ModA_ForwardOrdinal");
    say("GetProcAddress follows forwarded exports", to_b && to_b() == 7 && ordinal_b && ordinal_b() == 7);
}

extern "C" __declspec(dllexport) int program_value = 3;
extern "C" __declspec(dllexport) int __cdecl program_adds(int value) { return value + ++program_value; }
static void dynamic()
{
    HANDLE first = LoadLibraryA("modules_dyn.dll"), again = LoadLibraryA("modules_dyn.dll");
    say("a module loaded while it runs is converted", first != nullptr && first == again);
    auto value = (IntFn)GetProcAddress(first, "ModDyn_Value");
    auto ordinal = (IntFn)GetProcAddress(first, (const char *)2);
    auto forward = (U32Fn)GetProcAddress(first, "ModDyn_Fwd");
    say("its exports work", value && value() == 55 && ordinal && ordinal() == 1);
    say("GetProcAddress follows a forwarded export", forward && forward() == GetTickCount());
    auto asks = (int(__cdecl *)(int))GetProcAddress(first, "ModDyn_Asks");
    say("it calls the program, and reads its variable", asks && asks(5) == 94 && program_value == 4);
    say("one FreeLibrary keeps it loaded", FreeLibrary(first) && value() == 55);
    say("the last FreeLibrary detaches it", FreeLibrary(again));
    HANDLE third = LoadLibraryA("modules_dyn.dll");
    auto attach = (IntFn)GetProcAddress(third, "ModDyn_AttachCount");
    auto detach = (IntFn)GetProcAddress(third, "ModDyn_DetachCount");
    say("loading again runs DllMain again, with the variables as they were in its file", third && attach && detach && attach() == 1 && detach() == 0);
    FreeLibrary(third);
    HANDLE failed = LoadLibraryA("modules_fail.dll");
    u32 error = GetLastError();
    say("DllMain FALSE fails the load", failed == nullptr && error == 1114);
}

static void quiet()
{
    HANDLE library = LoadLibraryA("modules_quiet.dll");
    say("quiet module loaded", library != nullptr);
    quiet_value = (IntFn)GetProcAddress(library, "ModQuiet_Value");
    auto attach = (IntFn)GetProcAddress(library, "ModQuiet_Attach");
    auto thread_attach = (IntFn)GetProcAddress(library, "ModQuiet_ThreadAttach");
    auto thread_detach = (IntFn)GetProcAddress(library, "ModQuiet_ThreadDetach");
    HANDLE thread = CreateThread(nullptr, 0, quiet_thread, nullptr, 0, nullptr);
    WaitForSingleObject(thread, FOREVER);
    CloseHandle(thread);
    say("DisableThreadLibraryCalls stops thread notifications",
        quiet_called == 3 && attach && attach() == 1 && thread_attach && thread_attach() == 0 && thread_detach && thread_detach() == 0);
    FreeLibrary(library);
}

static bool same(const char *a, const char *b)
{
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
}
static bool texts_of(HANDLE library)
{
    char text[40];
    bool good = LoadStringA(library, 7, text, sizeof text) == 5 && same(text, "seven");
    wchar_t wide[8] = {};
    const wchar_t *itself = nullptr;
    good = good && LoadStringW(library, 7, wide, 8) == 5 && wide[0] == 's' && wide[4] == 'n' && !wide[5] && LoadStringW(library, 300, wide, 4) == 3 && wide[2] == 'r' && !wide[3];
    good = good && LoadStringW(library, 300, reinterpret_cast<wchar_t *>(&itself), 0) == 13 && itself && itself[12] == 'd';
    good = good && LoadStringA(library, 300, text, 6) == 5 && same(text, "three") && !LoadStringA(library, 8, text, sizeof text);
    HANDLE found = FindResourceA(library, (const char *)4, (const char *)10);
    const char *data = found ? (const char *)LoadResource(library, found) : nullptr;
    return good && data && SizeofResource(library, found) > 20 && data[0] == ';';
}
static void resources()
{
    HANDLE library = LoadLibraryA("modules_texts.dll");
    say("a DLL without any code is loaded", library != nullptr && GetModuleHandleA("modules_texts") == library && !GetProcAddress(library, "none"));
    if (library) say("its texts and data", texts_of(library));
    char path[260]; // beside the program, where the folder that it runs in need not be
    u32 at = GetModuleFileNameA(nullptr, path, sizeof path);
    while (at && path[at - 1] != '\\') --at;
    for (const char *name = "modules_unknown.dll"; (path[at] = *name); ++name) ++at;
    say("a DLL that was not converted is not loaded", !LoadLibraryA("modules_unknown.dll") && GetLastError() == 126);
    HANDLE data = LoadLibraryExA(path, nullptr, 2 /* LOAD_LIBRARY_AS_DATAFILE */);
    say("but as data it is", data != nullptr);
    if (data) say("with its texts", texts_of(data));
    for (at = GetModuleFileNameA(nullptr, path, sizeof path); at && path[at - 1] != '\\';) --at;
    for (const char *name = "modules_fail.dll"; (path[at] = *name); ++name) ++at;
    data = LoadLibraryExA(path, nullptr, 2); // its DllMain says no
    say("a converted DLL is not started for its data", data != nullptr && !GetModuleHandleA("modules_fail"));
}
static void left_out()
{
    say("a DLL that Windows cannot load is not loaded", !LoadLibraryA("modules_lost.dll") && GetLastError() == 127 && !GetModuleHandleA("modules_lost"));
    say("nor one that wants what the program does not have", !LoadLibraryA("modules_asks.dll") && GetLastError() == 127 && !GetModuleHandleA("modules_asks"));
}

extern "C" void __stdcall start()
{
    modules();
    dynamic();
    quiet();
    resources();
    left_out();
    ExitProcess(failures);
}
