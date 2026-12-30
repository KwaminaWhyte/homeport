// DLLs that no import list tells of: two that the program carries and writes into its temporary folder, of which only the first was
// converted, and one in a folder of the game that it loads by name. tests/windows64 makes the same program for 64 bits.
#include "report.h"
#include "found_parts.h" // carried_one, carried_two: made from found_one.cpp by found.cmake

API HANDLE __stdcall CreateFileA(const char *, u32, u32, void *, u32, u32, HANDLE);
API int __stdcall WriteFile(HANDLE, const void *, u32, u32 *, void *);
API int __stdcall DeleteFileA(const char *);
API u32 __stdcall GetTempPathA(u32, char *);
API HANDLE __stdcall LoadLibraryA(const char *);
API HANDLE __stdcall GetModuleHandleA(const char *);
API void *__stdcall GetProcAddress(HANDLE, const char *);
API int __stdcall FreeLibrary(HANDLE);
API u32 __stdcall GetCurrentProcessId();
API const char *__stdcall GetCommandLineA();
API int __cdecl wsprintfA(char *, const char *, ...);

static void add(volatile char *to, const char *text) // volatile, or the compiler calls strlen
{
    while (*to) ++to;
    while ((*to++ = *text++)) {}
}
struct Unpacked {
    char path[300], *name;
    Unpacked(const char *kind, const unsigned char *data, u32 size)
    {
        char own[] = "00000000";
        for (int i = 0; i < 8; ++i) own[i] = "0123456789abcdef"[GetCurrentProcessId() >> 4 * i & 15];
        name = path + GetTempPathA(260, path);
        add(path, kind), add(path, own), add(path, ".tmp");
        u32 done = 0;
        HANDLE file = CreateFileA(path, 0x40000000, 0, nullptr, 2, 0x80, nullptr);
        say("the program writes a DLL", WriteFile(file, data, size, &done, nullptr) && done == size && CloseHandle(file));
    }
    ~Unpacked() { say("and takes it away", DeleteFileA(path)); }
};
static int answer(HANDLE library)
{
    auto ask = library ? reinterpret_cast<int(__stdcall *)(int)>(GetProcAddress(library, "found_answer")) : nullptr;
    return ask ? ask(2) : 0;
}

extern "C" void start()
{
    const volatile char *last = GetCommandLineA();
    while (last[1]) ++last;
    if (*last == '!') { // see what is kept about a DLL in which the program ends
        auto ask = reinterpret_cast<int(__stdcall *)(int)>(GetProcAddress(LoadLibraryA("found_named.dll"), "found_answer"));
        ExitProcess(ask ? ask(-1) & 0 : 0);
    }
    {
        Unpacked one("One", carried_one, sizeof carried_one);
        say("nobody knows the name", !GetModuleHandleA(one.name));
        HANDLE library = LoadLibraryA(one.path);
        say("the DLL is known by what is in it", library && answer(library) == 41);
        for (char *c = one.name; *c; ++c) if (*c >= 'a' && *c <= 'z') *c -= 32;
        say("and then by its name", library && GetModuleHandleA(one.name) == library && LoadLibraryA(one.path) == library);
        say("it goes", FreeLibrary(library) && FreeLibrary(library));
    }
    {
        Unpacked two("Two", carried_two, sizeof carried_two);
        SetLastError(0);
        say("one that was not converted is not loaded", !LoadLibraryA(two.path) && GetLastError() == 126);
        say("and not the second time", !LoadLibraryA(two.path) && GetLastError() == 126);
    }
    HANDLE named = LoadLibraryA("parts\\found_named.dll");
    say("one that lies in the game's folder", answer(named) == 43);
    char pieces[60] = "parts\\";
    wsprintfA(pieces + 6, "%s_of_pieces.dll", GetCommandLineA()[0] ? "found" : "lost");
    say("one whose name is put together", answer(LoadLibraryA(pieces)) == 44);
    ExitProcess(failures);
}
