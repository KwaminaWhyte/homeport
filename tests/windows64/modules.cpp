// A program with two DLLs of its own: one that it needs, and one that it loads.
#include "module.h"
API HANDLE CreateThread(void *, u64, u32 (*)(void *), void *, u32, u32 *);
API u32 WaitForSingleObject(HANDLE, u32);
API int GetExitCodeThread(HANDLE, u32 *);
API u32 GetModuleFileNameA(void *, char *, u32);
API int LoadStringA(void *, u32, char *, int);
API void *FindResourceExW(void *, const wchar_t *, const wchar_t *, u16);
API u32 SizeofResource(void *, void *);
API void *LoadLibraryExA(const char *, void *, u32);
#include "../windows/modules/library_checks.h"

static int seen;
static int back(int value, void *context) { return seen += context == &seen, value * value; }
static u32 other_thread(void *) { return module_count(), (u32)module_count(); }
static void throws() { throw 17; }

extern "C" __declspec(dllexport) int program_value = 3;
extern "C" __declspec(dllexport) int program_adds(int value) { return value + ++program_value; }

extern "C" void start()
{
    say("the DLL was started before", module_events() == 1);
    say("its functions call the program's", module_calls(back, &seen, 4) == 30 && seen == 4);
    say("a variable of the DLL", module_value == 42 && ++module_value == 43);
    const Big big = module_big(5, 3.5);
    say("a large result", big.a == 5 && big.b == 7 && big.c == 3);
    Shape *shape = module_shape(3);
    say("an object of the DLL's", shape->area(0.5) == 4.5);
    shape->end();
    say("an exception from the program is caught in the DLL", module_catches(throws) == 17);
    u32 code = 0;
    module_count();
    HANDLE thread = CreateThread(nullptr, 0, other_thread, nullptr, 0, nullptr);
    say("each thread has the DLL's variables", WaitForSingleObject(thread, 5000) == 0 && GetExitCodeThread(thread, &code) && code == 102 && module_count() == 102);
    say("and it hears of the thread", module_events() == 123);

    void *one = GetModuleHandleA("module_one.dll");
    say("a function by its name", one && GetProcAddress(one, "module_events") == (void *)module_events && !GetProcAddress(one, "none") && GetLastError() == 127);
    say("the later DLL is not there yet", !GetModuleHandleA("module_late"));
    char beside[260]; // the program, where the folder that it runs in need not be
    u32 at = GetModuleFileNameA(nullptr, beside, 260);
    while (at && beside[at - 1] != '\\') --at;
    for (const char *file = "module_late.dll"; (beside[at] = *file); ++file) ++at;
    say("it is not started for its data", LoadLibraryExA(beside, nullptr, 2 /* LOAD_LIBRARY_AS_DATAFILE */) && !GetModuleHandleA("module_late"));
    void *late = LoadLibraryA("module_late.dll");
    say("it is loaded", late && GetModuleHandleA("module_late") == late);
    say("the process block lists the program", program_listed(GetModuleHandleA(nullptr)));
    say("and its DLLs that run", listed(late, "module_late.dll") == 3 && listed(one, "module_one.dll") == 3);
    if (!late) ExitProcess(failures);
    auto sum = (int (*)(int))GetProcAddress(late, (const char *)7);
    say("a function by its number, which calls the other DLL", sum && sum(3) == 55);
    auto own = (void *(*)())GetProcAddress(late, "late_module");
    say("it knows itself", own && own() == late && *(u16 *)late == 0x5a4d);
    auto asks = (int (*)(int))GetProcAddress(late, "late_asks");
    say("it calls the program, and reads its variable", asks && asks(5) == 94 && program_value == 4);
    say("a name that stands for one of another DLL", GetProcAddress(late, "late_events") == (void *)module_events);
    auto counts = (int (*)())GetProcAddress(late, "late_counts");
    say("its own variables", counts && counts() == 106 && counts() == 207);
    char name[260];
    const u32 length = GetModuleFileNameA(late, name, 260);
    say("its file", length > 15 && name[1] == ':' && name[length - 15] == 'm' && name[length - 1] == 'l');
    say("and it goes", FreeLibrary(late) && !GetModuleHandleA("module_late") && listed(late, "module_late.dll") == 0);
    say("when it is loaded again its variables are as in its file", LoadLibraryA("module_late.dll") == late && counts() == 106 && own() == late && sum(3) == 55 && asks(5) == 105);
    say("and it goes again", FreeLibrary(late) && !GetModuleHandleA("module_late"));

    void *texts = LoadLibraryA("module_texts.dll");
    const int length_of_text = texts ? LoadStringA(texts, 300, name, sizeof name) : 0;
    say("a DLL without any code, and its texts", length_of_text == 13 && name[0] == 't' && name[12] == 'd');
    const auto strings = (const wchar_t *)6, block = (const wchar_t *)(300 / 16 + 1); // RT_STRING, and sixteen texts in one
    void *found = FindResourceExW(texts, strings, block, 0x409);
    say("a resource by type and then name", found && SizeofResource(texts, found) >= 42 && !FindResourceExW(texts, block, strings, 0x409));
    say("a menu, a dialog, a bitmap and keys out of it", makes_windows(texts) && !LoadMenuA(nullptr, (const char *)5));
    say("a DLL that Windows cannot load is not loaded", !LoadLibraryA("module_lost.dll") && GetLastError() == 127 && !GetModuleHandleA("module_lost"));
    say("nor one that wants what the program does not have", !LoadLibraryA("module_asks.dll") && GetLastError() == 127 && !GetModuleHandleA("module_asks"));
    module_error = error_place(), *module_error = 77;
    ExitProcess(failures);
}
