// Programs that end before their time, each in a way of its own, for test_ends.py. The command line says which.
// For 32 and 64 bits: report.h comes first.
API void *__stdcall GetStdHandle(u32);
API int __stdcall WriteFile(HANDLE, const void *, u32, u32 *, void *);
API int __stdcall WriteConsoleW(HANDLE, const wchar_t *, u32, u32 *, void *);
API const char *__stdcall GetCommandLineA();
API HANDLE __stdcall LoadLibraryA(const char *);
#ifndef _WIN64
API void *__stdcall GetProcAddress(HANDLE, const char *);
#endif
API int __stdcall MessageBoxA(HANDLE, const char *, const char *, u32);

static bool asked(const char *word)
{
    for (const char *at = GetCommandLineA(); *at; ++at) {
        u32 i = 0;
        while (word[i] && at[i] == word[i]) ++i;
        if (!word[i]) return true;
    }
    return false;
}
template <class F> static F ask_library(const char *name) { return reinterpret_cast<F>(GetProcAddress(LoadLibraryA("msvcrt.dll"), name)); }

static void end()
{
    u32 done = 1;
    if (asked("write-file")) {
        static const char text[] = "panic: there is no picture\n";
        for (int i = 0; i < 200; ++i) WriteFile(GetStdHandle(u32(-12)), "a line that is too old to matter\n", 33, &done, nullptr);
        const int result = WriteFile(GetStdHandle(u32(-12)), text, sizeof text - 1, &done, nullptr); // STD_ERROR_HANDLE, which it has not
        ExitProcess(result || done ? 9 : 2);
    }
    if (asked("write-console")) {
        WriteConsoleW(GetStdHandle(u32(-11)), L"no level \u00e9 here", 15, &done, nullptr);
        ExitProcess(4);
    }
    if (asked("library-exit")) ask_library<void(__cdecl *)(int)>("exit")(5);
    // From here on its error output goes to a file.
    const int file = ask_library<int(__cdecl *)(const char *, int, int)>("_open")("errors.txt", 0x301, 0x180); // written, made, emptied
    if (file < 0 || ask_library<int(__cdecl *)(int, int)>("_dup2")(file, 2)) ExitProcess(8);
    LoadLibraryA("nowhere.dll");
    const auto call = ask_library<void(__cdecl *)()>("no_such_call");
    if (asked("box")) MessageBoxA(nullptr, "This game needs a joystick.", "Sorry", 0), ExitProcess(6);
    if (asked("null")) call();
    ExitProcess(0);
}
