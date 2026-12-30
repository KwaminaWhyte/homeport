// A 32-bit Windows program that reads the mouse and keyboard through raw input. It expects the kit's test options to move,
// click and press as CMakeLists.txt says. Its exit code is the number of failures.
#include "report.h"

typedef unsigned short u16;
typedef unsigned char u8;
struct Device { u16 page, usage; u32 flags; HANDLE target; };
struct Header { u32 kind, size; HANDLE device; u32 wparam; };
struct Mouse { u16 flags, unused, buttons, data; u32 raw; int x, y; u32 extra; };
struct Key { u16 scan, flags, reserved, code; u32 message, extra; };
struct Raw { Header header; union { Mouse mouse; Key key; }; };
struct Listed { HANDLE device; u32 kind; };
struct Info { u32 size, kind, data[6]; };
static_assert(sizeof(Device) == 12 && sizeof(Header) == 16 && sizeof(Mouse) == 24 && sizeof(Key) == 16 && sizeof(Raw) == 40 && sizeof(Listed) == 8 && sizeof(Info) == 32, "as on Windows");
API int __stdcall RegisterRawInputDevices(const Device *, u32, u32);
API u32 __stdcall GetRegisteredRawInputDevices(Device *, u32 *, u32);
API u32 __stdcall GetRawInputData(u32, u32, void *, u32 *, u32);
API u32 __stdcall GetRawInputBuffer(void *, u32 *, u32);
API u32 __stdcall GetRawInputDeviceList(Listed *, u32 *, u32);
API u32 __stdcall GetRawInputDeviceInfoA(HANDLE, u32, void *, u32 *);
API u32 __stdcall GetRawInputDeviceInfoW(HANDLE, u32, void *, u32 *);
API long __stdcall DefRawInputProc(Raw **, int, u32);
API int __stdcall SetCursorPos(int, int);
API long __stdcall DispatchMessageA(const Message *);
API short __stdcall GetAsyncKeyState(int);
struct Sent { u32 kind; int x, y; u32 data, flags, time, extra; }; // for a key, x is the key and y are the flags
API u32 __stdcall SendInput(u32, const Sent *, int);
API int __stdcall PeekMessageA(Message *, HANDLE, u32, u32, u32);
struct WindowClass { u32 style; void *procedure; int extra, more; HANDLE program, icon, cursor, brush; const char *menu, *name; };
API u16 __stdcall RegisterClassA(const WindowClass *);
API HANDLE __stdcall CreateWindowExA(u32, const char *, const char *, u32, int, int, int, int, HANDLE, HANDLE, HANDLE, void *);
API long __stdcall DefWindowProcA(HANDLE, u32, u32, u32);

enum : u32 { INPUT_MESSAGE = 0xff, READ_ALL = 0x10000003, READ_HEADER = 0x10000005, NAME = 0x20000007, ABOUT = 0x2000000b, WRONG = 0xffffffffu };
enum : u32 { REMOVE = 1, NO_LEGACY = 0x30, SINK = 0x100 };
enum : u32 { INVALID_HANDLE = 6, INVALID_PARAMETER = 87, TOO_SMALL = 122 };

static HANDLE window;
static Raw seen[32];
static u32 seen_count, plain_mouse, plain_keys, last_handle;
static bool all_well = true;

// As a game does it: the size first, then the data, and then the usual procedure.
static long __stdcall procedure(HANDLE hwnd, u32 message, u32 wparam, u32 lparam)
{
    if (message == INPUT_MESSAGE) {
        u32 size = 0;
        Raw raw = {};
        all_well &= hwnd == window && wparam == 0 && GetRawInputData(lparam, READ_ALL, nullptr, &size, sizeof(Header)) == 0 && size <= sizeof raw;
        all_well &= GetRawInputData(lparam, READ_ALL, &raw, &size, sizeof(Header)) == size && raw.header.size == size && raw.header.device;
        if (seen_count < 32) seen[seen_count++] = raw;
        last_handle = lparam;
    }
    plain_mouse += message >= 0x200 && message <= 0x20e;
    plain_keys += message >= 0x100 && message <= 0x109;
    return DefWindowProcA(hwnd, message, wparam, lparam);
}
static u32 began;
static u32 now() { return GetTickCount() - began; }
static void run_until(u32 time)
{
    Message m;
    while (now() < time) {
        while (PeekMessageA(&m, nullptr, 0, 0, 1)) DispatchMessageA(&m);
        Sleep(5);
    }
}
static bool is_mouse(const Raw &raw, u32 buttons, int data, int x, int y)
{
    return raw.header.kind == 0 && raw.header.size == 40 && raw.mouse.flags == 0 && raw.mouse.buttons == buttons && (short)raw.mouse.data == data && raw.mouse.x == x && raw.mouse.y == y;
}
static bool is_key(const Raw &raw, u32 scan, u32 flags, u32 code, u32 message)
{
    return raw.header.kind == 1 && raw.header.size == 32 && raw.key.scan == scan && raw.key.flags == flags && raw.key.code == code && raw.key.message == message;
}

static void devices()
{
    u32 count = 0, size = 0;
    Listed list[4] = {};
    say("GetRawInputDeviceList asks how many", GetRawInputDeviceList(nullptr, &count, sizeof(Listed)) == 0 && count == 2);
    say("a mouse and a keyboard", GetRawInputDeviceList(list, &count, sizeof(Listed)) == 2 && list[0].kind == 0 && list[1].kind == 1 && list[0].device);
    count = 1;
    say("no room", GetRawInputDeviceList(list, &count, sizeof(Listed)) == WRONG && GetLastError() == TOO_SMALL && count == 2);
    char name[128] = {};
    u16 wide[128] = {};
    say("the length of a name", GetRawInputDeviceInfoA(list[1].device, NAME, nullptr, &size) == 0 && size > 40 && size < 128);
    u32 exact = size;
    say("the name", GetRawInputDeviceInfoA(list[1].device, NAME, name, &size) == exact && name[0] == '\\' && name[exact - 2] == '}');
    say("the wide name", GetRawInputDeviceInfoW(list[1].device, NAME, wide, &size) == exact && wide[0] == '\\' && wide[exact - 2] == '}');
    Info info = {sizeof info};
    size = sizeof info;
    say("what a keyboard has", GetRawInputDeviceInfoA(list[1].device, ABOUT, &info, &size) == sizeof info && info.kind == 1 && info.data[5] == 101);
}

static void registering()
{
    Device both[2] = {{1, 2, 0, nullptr}, {1, 6, SINK, nullptr}}, back[3] = {};
    u32 count = 3;
    say("a sink without a window", !RegisterRawInputDevices(both, 2, sizeof(Device)) && GetLastError() == INVALID_PARAMETER);
    say("then nothing is registered", GetRegisteredRawInputDevices(back, &count, sizeof(Device)) == 0);
    say("a wrong size", !RegisterRawInputDevices(both, 1, 16) && GetLastError() == INVALID_PARAMETER);
    both[1] = {1, 6, SINK, window};
    say("RegisterRawInputDevices", RegisterRawInputDevices(both, 2, sizeof(Device)));
    count = 1;
    say("no room for them", GetRegisteredRawInputDevices(back, &count, sizeof(Device)) == WRONG && GetLastError() == TOO_SMALL && count == 2);
    say("GetRegisteredRawInputDevices", GetRegisteredRawInputDevices(back, &count, sizeof(Device)) == 2 && back[1].usage == 6 && back[1].flags == SINK && back[1].target == window);
}

static void messages()
{
    run_until(950);
    say("every message read well", all_well);
    say("as many as happened", seen_count == 9);
    say("the mouse moved", is_mouse(seen[0], 0, 0, 100, 50));
    say("SetCursorPos is no movement", is_mouse(seen[1], 0, 0, 5, -7));
    say("the button", is_mouse(seen[2], 1, 0, 0, 0) && is_mouse(seen[3], 2, 0, 0, 0));
    say("the wheel, towards the player", is_mouse(seen[4], 0x400, -240, 0, 0));
    say("a letter", is_key(seen[5], 0x11, 0, 'W', 0x100) && is_key(seen[6], 0x11, 1, 'W', 0x101));
    say("an arrow has E0", is_key(seen[7], 0x4d, 2, 0x27, 0x100) && is_key(seen[8], 0x4d, 3, 0x27, 0x101));
    say("plain messages came too", plain_mouse >= 4 && plain_keys >= 4);
    u32 size = sizeof(Raw);
    Raw raw = {};
    say("a handle stays good for a while", GetRawInputData(last_handle, READ_HEADER, &raw, &size, sizeof(Header)) == sizeof(Header) && raw.header.kind == 1);
    size = 31;
    say("no room for it", GetRawInputData(last_handle, READ_ALL, &raw, &size, sizeof(Header)) == WRONG && GetLastError() == TOO_SMALL);
    say("a wrong handle", GetRawInputData(77, READ_ALL, &raw, &size, sizeof(Header)) == WRONG && GetLastError() == INVALID_HANDLE);
    say("a wrong header", GetRawInputData(last_handle, READ_ALL, &raw, &size, 24) == WRONG && GetLastError() == INVALID_PARAMETER);
    say("DefRawInputProc", DefRawInputProc(nullptr, 0, sizeof(Header)) == 0 && DefRawInputProc(nullptr, 0, 24) == -1);
}

// Without other messages, and many at a time.
static void buffered()
{
    u32 size = 5;
    say("nothing waits", GetRawInputBuffer(nullptr, &size, sizeof(Header)) == 0 && size == 0);
    Device alone[2] = {{1, 2, NO_LEGACY, nullptr}, {1, 6, NO_LEGACY, nullptr}};
    say("RIDEV_NOLEGACY", RegisterRawInputDevices(alone, 2, sizeof(Device)));
    plain_mouse = plain_keys = 0;
    while (now() < 1500) Sleep(50);
    union { Raw first; u8 bytes[96]; } room = {};
    say("the first is a mouse", GetRawInputBuffer(nullptr, &size, sizeof(Header)) == 0 && size == 40);
    size = 39;
    say("no room for one", GetRawInputBuffer(&room, &size, sizeof(Header)) == WRONG && GetLastError() == TOO_SMALL);
    size = sizeof room;
    say("two fit", GetRawInputBuffer(&room, &size, sizeof(Header)) == 2 && is_mouse(room.first, 0, 0, 10, 10));
    say("the next one lies behind it", is_key(*(Raw *)(room.bytes + 40), 0x1e, 0, 'A', 0x100));
    size = sizeof room;
    say("and the last", GetRawInputBuffer(&room, &size, sizeof(Header)) == 1 && is_key(room.first, 0x1e, 1, 'A', 0x101));
    seen_count = 0;
    run_until(1600);
    say("no messages are left", seen_count == 0 && plain_mouse == 0 && plain_keys == 0);
    Device off[2] = {{1, 2, REMOVE, nullptr}, {1, 6, REMOVE, nullptr}};
    say("RIDEV_REMOVE", RegisterRawInputDevices(off, 2, sizeof(Device)));
    run_until(2000);
    say("only plain messages now", seen_count == 0 && plain_mouse == 1 && plain_keys == 3);
}

// What the program itself puts in arrives like the player's own.
static void sending()
{
    Sent keys[2] = {{1, 'K'}, {1, 'K', 2}}, mouse[2] = {{0, 7, 3, 0, 1 | 2}, {0, 0, 0, 0, 4}};
    seen_count = plain_mouse = plain_keys = 0;
    say("a key goes down", SendInput(1, keys, sizeof *keys) == 1 && GetAsyncKeyState('K') < 0);
    say("and up", SendInput(1, keys + 1, sizeof *keys) == 1 && GetAsyncKeyState('K') >= 0);
    say("the mouse, moved and pressed", SendInput(2, mouse, sizeof *mouse) == 2);
    run_until(now() + 50);
    say("the window hears of all", plain_keys == 2 && plain_mouse >= 3);
    SetLastError(0);
    say("a wrong size", SendInput(1, keys, sizeof *keys + 4) == 0 && GetLastError() == INVALID_PARAMETER);
}

extern "C" void __stdcall start()
{
    began = GetTickCount();
    WindowClass kind = {0, (void *)procedure, 0, 0, nullptr, nullptr, nullptr, nullptr, nullptr, "raw"};
    RegisterClassA(&kind);
    window = CreateWindowExA(0, "raw", "", 0x90000000, 0, 0, 400, 300, nullptr, nullptr, nullptr, nullptr);
    devices();
    registering();
    run_until(250);
    SetCursorPos(200, 200);
    messages();
    buffered();
    sending();
    ExitProcess(failures);
}
