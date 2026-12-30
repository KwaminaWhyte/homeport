// Closes its window when the player quits, never says that it ends, and goes on asking for messages: old games do. The first
// time it opens another window soon after, which is its right. The second time the kit has to end it.
#include "report.h"

struct WindowClass { u32 style; void *procedure; int extra, more; HANDLE program, icon, cursor, brush; const char *menu, *name; };
API unsigned short __stdcall RegisterClassA(const WindowClass *);
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API u32 __stdcall DefWindowProcA(HANDLE, u32, u32, u32);
API int __stdcall IsWindow(HANDLE);
API int __stdcall PeekMessageA(Message *, HANDLE, u32, u32, u32);
API u32 __stdcall DispatchMessageA(const Message *);
enum : u32 { VISIBLE = 0x10cf0000 };

static HANDLE open() { return CreateWindowExA(0, "stays", "stays", VISIBLE, 0, 0, 200, 100, nullptr, nullptr, nullptr, nullptr); }
static void messages()
{
    Message message;
    while (PeekMessageA(&message, nullptr, 0, 0, 1)) DispatchMessageA(&message);
}

extern "C" void start()
{
    WindowClass type = {};
    type.procedure = (void *)DefWindowProcA, type.name = "stays";
    RegisterClassA(&type);
    HANDLE window = open();
    while (IsWindow(window)) messages();
    for (u32 begin = GetTickCount(); GetTickCount() - begin < 1000;) messages();
    window = open();
    say("it opens another window", IsWindow(window) != 0);
    for (;;) messages();
}
