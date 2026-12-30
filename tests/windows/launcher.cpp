// A launcher: it starts the game, which is this program again with a word, and ends at once. tests/python/test_launcher.py runs it.
#include "report.h"

struct WindowClass { u32 style; void *procedure; int extra, more; HANDLE program, icon, cursor, brush; const char *menu, *name; };
struct Info { HANDLE process, thread; u32 process_id, thread_id; };
struct Startup { u32 size, rest[16]; };
API unsigned short __stdcall RegisterClassA(const WindowClass *);
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API u32 __stdcall DefWindowProcA(HANDLE, u32, u32, u32);
API int __stdcall IsWindow(HANDLE);
API int __stdcall PeekMessageA(Message *, HANDLE, u32, u32, u32);
API u32 __stdcall DispatchMessageA(const Message *);
API const char *__stdcall GetCommandLineA();
API u32 __stdcall GetModuleFileNameA(HANDLE, char *, u32);
API int __stdcall CreateProcessA(const char *, char *, void *, void *, int, u32, void *, const char *, const Startup *, Info *);
enum : u32 { VISIBLE = 0x10cf0000 };

extern "C" void start()
{
    const char *words = GetCommandLineA();
    while (*words) ++words;
    if (words[-1] != '!') { // the launcher
        static char command[600] = "\"";
        u32 length = 1 + GetModuleFileNameA(nullptr, command + 1, 500);
        for (const char *more = "\" play!"; *more;) command[length++] = *more++;
        const Startup startup = {sizeof startup};
        Info info;
        say("it starts the game", CreateProcessA(nullptr, command, nullptr, nullptr, 0, 0, nullptr, nullptr, &startup, &info) != 0);
        ExitProcess(failures);
    }
    WindowClass type = {};
    type.procedure = (void *)DefWindowProcA, type.name = "game", type.brush = (HANDLE)6; // COLOR_WINDOW + 1
    RegisterClassA(&type);
    HANDLE window = CreateWindowExA(0, "game", "the game", VISIBLE, 0, 0, 200, 100, nullptr, nullptr, nullptr, nullptr);
    Message message;
    while (IsWindow(window)) while (PeekMessageA(&message, nullptr, 0, 0, 1)) DispatchMessageA(&message);
    ExitProcess(0);
}
