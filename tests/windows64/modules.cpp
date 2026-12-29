// A program with two DLLs of its own: one that it needs, and one that it loads.
#include "module.h"
API HANDLE CreateThread(void *, u64, u32 (*)(void *), void *, u32, u32 *);
API u32 WaitForSingleObject(HANDLE, u32);
API int GetExitCodeThread(HANDLE, u32 *);
API u32 GetModuleFileNameA(void *, char *, u32);

static int seen;
static int back(int value, void *context) { return seen += context == &seen, value * value; }
static u32 other_thread(void *) { return module_count(), (u32)module_count(); }
static void throws() { throw 17; }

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
    void *late = LoadLibraryA("module_late.dll");
    say("it is loaded", late && GetModuleHandleA("module_late") == late);
    if (!late) ExitProcess(failures);
    auto sum = (int (*)(int))GetProcAddress(late, (const char *)7);
    say("a function by its number, which calls the other DLL", sum && sum(3) == 55);
    auto own = (void *(*)())GetProcAddress(late, "late_module");
    say("it knows itself", own && own() == late && *(u16 *)late == 0x5a4d);
    say("a name that stands for one of another DLL", GetProcAddress(late, "late_events") == (void *)module_events);
    char name[260];
    const u32 length = GetModuleFileNameA(late, name, 260);
    say("its file", length > 15 && name[1] == ':' && name[length - 15] == 'm' && name[length - 1] == 'l');
    say("and it goes", FreeLibrary(late) && !GetModuleHandleA("module_late"));
    ExitProcess(failures);
}
