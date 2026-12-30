// A program is held back at each picture it shows, and the time of that belongs to its other threads. For 32 and 64 bits,
// each of which includes its own report.h first.
#pragma once
API HANDLE __stdcall LoadLibraryA(const char *);
API void *__stdcall GetProcAddress(HANDLE, const char *);

template <class T> static T find(const char *library, const char *name) { return (T)GetProcAddress(LoadLibraryA(library), name); }
// The virtual clock begins in the year 2000. No picture waits there.
static bool time_is_real()
{
    unsigned short date[8] = {};
    find<void(__stdcall *)(void *)>("kernel32.dll", "GetSystemTime")(date);
    return date[0] != 2000;
}
static volatile int between, enough;
static u32 __stdcall counts(void *)
{
    for (; !enough; Sleep(1)) between = between + 1;
    return 0;
}
template <class F> static void time_is_for_others(const char *what, F show)
{
    between = enough = 0;
    HANDLE thread = CreateThread(nullptr, 0, counts, nullptr, 0, nullptr);
    show();
    bool shown = true;
    const u32 had = (u32)between, start = GetTickCount();
    for (int i = 0; i < 30; ++i) shown &= show();
    const u32 took = GetTickCount() - start, more = (u32)between - had;
    enough = 1;
    say(what, shown && (!time_is_real() || (took >= 200 && more >= took / 8)));
    WaitForSingleObject(thread, 0xffffffffu);
    CloseHandle(thread);
}
