// A 32-bit Windows program that waits for the two extra mouse buttons, the sideways wheel and both Enter keys. It expects
// the kit's test options to press them as CMakeLists.txt says. Its exit code is the number of failures.
#include "report.h"

API long __stdcall DispatchMessageA(const Message *);
API int __stdcall PeekMessageA(Message *, HANDLE, u32, u32, u32);
struct WindowClass { u32 style; void *procedure; int extra, more; HANDLE program, icon, cursor, brush; const char *menu, *name; };
API unsigned short __stdcall RegisterClassA(const WindowClass *);
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API long __stdcall DefWindowProcA(HANDLE, u32, u32, u32);
API short __stdcall GetAsyncKeyState(int);

struct Seen { u32 message, wparam, lparam; short first, second; };
static Seen seen[16];
static u32 count;

static long __stdcall procedure(HANDLE window, u32 message, u32 wparam, u32 lparam)
{
    bool wanted = message == 0x100 || message == 0x101 || (message > 0x200 && message <= 0x20e);
    if (wanted && count < 16) seen[count++] = {message, wparam, lparam, GetAsyncKeyState(5), GetAsyncKeyState(6)};
    return DefWindowProcA(window, message, wparam, lparam);
}
static bool is(u32 at, u32 message, u32 wparam) { return seen[at].message == message && seen[at].wparam == wparam; }

extern "C" void __stdcall start()
{
    WindowClass kind = {8, (void *)procedure, 0, 0, nullptr, nullptr, nullptr, nullptr, nullptr, "keys"}; // CS_DBLCLKS
    RegisterClassA(&kind);
    CreateWindowExA(0, "keys", "", 0x90000000, 0, 0, 400, 300, nullptr, nullptr, nullptr, nullptr);
    Message m;
    for (u32 began = GetTickCount(); GetTickCount() - began < 1300; Sleep(5)) {
        while (PeekMessageA(&m, nullptr, 0, 0, 1)) DispatchMessageA(&m);
    }
    say("as many as happened", count == 12);
    say("WM_XBUTTONDOWN and UP", is(0, 0x20b, 0x10020) && is(1, 0x20c, 0x10000));
    say("the button is held, and the other is not", seen[0].first < 0 && seen[0].second >= 0 && seen[1].first >= 0);
    say("WM_XBUTTONDBLCLK", is(2, 0x20d, 0x10020) && is(3, 0x20c, 0x10000));
    say("the second button", is(4, 0x20b, 0x20040) && seen[4].second < 0 && is(5, 0x20c, 0x20000));
    say("WM_MOUSEHWHEEL", is(6, 0x20e, 120u << 16) && is(7, 0x20e, 0xff880000u));
    say("Enter", is(8, 0x100, 13) && is(9, 0x101, 13) && (seen[8].lparam >> 16 & 0x1ff) == 0x1c);
    say("the numpad's Enter", is(10, 0x100, 13) && is(11, 0x101, 13) && (seen[10].lparam >> 16 & 0x1ff) == 0x11c);
    ExitProcess(failures);
}
