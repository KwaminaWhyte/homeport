// The setup program of the test game that run.sh makes: a 32-bit one beside a 64-bit game. Without words it is what the player starts,
// and sets the number in the registry one higher. With "-asked" it was started by the game, and tells it the number.
#include "../../tests/windows/report.h"

API const char *__stdcall GetCommandLineA();
API int __stdcall RegCreateKeyExA(HANDLE, const char *, u32, char *, u32, u32, void *, HANDLE *, u32 *);
API int __stdcall RegSetValueExA(HANDLE, const char *, u32, u32, const void *, u32);
API int __stdcall RegQueryValueExA(HANDLE, const char *, u32 *, u32 *, void *, u32 *);

extern "C" void __stdcall start()
{
    HANDLE key;
    u32 number = 0, size = 4;
    const char *words = GetCommandLineA();
    while (*words && !(words[0] == ' ' && words[1] == '-')) ++words; // a folder may have a - in its name
    RegCreateKeyExA((HANDLE)0x80000001, "Software\\Wide game", 0, nullptr, 0, 0xf003f, nullptr, &key, nullptr);
    RegQueryValueExA(key, "number", nullptr, nullptr, &number, &size);
    if (*words) ExitProcess(100 + number);
    ++number;
    say("the setup keeps a number", !RegSetValueExA(key, "number", 0, 4, &number, 4));
    ExitProcess(failures);
}
