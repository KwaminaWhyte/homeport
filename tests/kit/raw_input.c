/* Raw input: registering, WM_INPUT and what it carries, reading many at a time, and living beside plain messages. */
#include <windows.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#include "../../kit/src/window/window.h"

const char kit_program_name[] = "raw_input_test";
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

enum { MOUSE = 2, KEYBOARD = 6 };
static HWND window;

static BOOL ask(USHORT usage, DWORD flags, HWND target)
{
    RAWINPUTDEVICE device = {1, usage, flags, target};
    SetLastError(0);
    return RegisterRawInputDevices(&device, 1, sizeof device);
}
static bool refused(USHORT usage, DWORD flags, HWND target, DWORD error) { return !ask(usage, flags, target) && GetLastError() == error; }
static void clear(void)
{
    MSG message;
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&message);
}
/* Takes one kind of message, and says how many of it there were. */
static int count(UINT first, UINT last)
{
    MSG message;
    int found = 0;
    while (PeekMessageA(&message, NULL, first, last, PM_REMOVE)) ++found;
    return found;
}
static MSG next(RAWINPUT *input)
{
    MSG message = {0};
    UINT size = sizeof *input;
    memset(input, 0, sizeof *input);
    if (PeekMessageA(&message, NULL, WM_INPUT, WM_INPUT, PM_REMOVE)) GetRawInputData((HRAWINPUT)message.lParam, RID_INPUT, input, &size, sizeof(RAWINPUTHEADER));
    return message;
}
static bool moved(LONG x, LONG y)
{
    RAWINPUT input;
    MSG message = next(&input);
    return message.message == WM_INPUT && input.header.dwType == RIM_TYPEMOUSE && !input.data.mouse.usFlags && !input.data.mouse.usButtonFlags &&
           input.data.mouse.lLastX == x && input.data.mouse.lLastY == y;
}
static bool buttons(USHORT flags, SHORT data)
{
    RAWINPUT input;
    next(&input);
    return input.header.dwType == RIM_TYPEMOUSE && input.data.mouse.usButtonFlags == flags && (SHORT)input.data.mouse.usButtonData == data &&
           !input.data.mouse.lLastX && !input.data.mouse.lLastY;
}
static bool key(USHORT scan, USHORT flags, USHORT code, UINT kind)
{
    RAWINPUT input;
    next(&input);
    const RAWKEYBOARD *data = &input.data.keyboard;
    return input.header.dwType == RIM_TYPEKEYBOARD && data->MakeCode == scan && data->Flags == flags && data->VKey == code && data->Message == kind;
}

static void registering(void)
{
    RAWINPUTDEVICE both[2] = {{1, MOUSE, 0, NULL}, {1, KEYBOARD, RIDEV_INPUTSINK, NULL}}, back[4];
    CHECK(!RegisterRawInputDevices(both, 1, 12) && GetLastError() == ERROR_INVALID_PARAMETER);
    UINT there = 4;
    CHECK(!RegisterRawInputDevices(both, 2, sizeof both[0])); /* a sink without a window: nothing is registered */
    CHECK(GetRegisteredRawInputDevices(back, &there, sizeof back[0]) == 0);
    CHECK(refused(MOUSE, RIDEV_REMOVE, window, ERROR_INVALID_PARAMETER) && refused(MOUSE, RIDEV_CAPTUREMOUSE, window, ERROR_INVALID_PARAMETER));
    CHECK(refused(KEYBOARD, RIDEV_APPKEYS, NULL, ERROR_INVALID_PARAMETER) && refused(MOUSE, RIDEV_PAGEONLY, NULL, ERROR_INVALID_PARAMETER));
    CHECK(refused(MOUSE, 0, (HWND)(uintptr_t)0x1234, ERROR_INVALID_WINDOW_HANDLE));
    CHECK(ask(KEYBOARD, RIDEV_NOHOTKEYS, NULL) && ask(5, 0, NULL) && ask(MOUSE, 0, NULL) && ask(MOUSE, RIDEV_INPUTSINK, window)); /* the last again */
    there = 2;
    CHECK(GetRegisteredRawInputDevices(back, &there, sizeof back[0]) == (UINT)-1 && GetLastError() == ERROR_INSUFFICIENT_BUFFER && there == 3);
    CHECK(GetRegisteredRawInputDevices(back, &there, sizeof back[0]) == 3 && back[2].usUsage == MOUSE && back[2].dwFlags == RIDEV_INPUTSINK && back[2].hwndTarget == window);
    CHECK(ask(KEYBOARD, RIDEV_REMOVE, NULL) && ask(5, RIDEV_REMOVE, NULL) && ask(MOUSE, RIDEV_REMOVE, NULL) && ask(MOUSE, RIDEV_REMOVE, NULL));
    there = 4;
    CHECK(GetRegisteredRawInputDevices(back, &there, sizeof back[0]) == 0);
}

static void devices(void)
{
    RAWINPUTDEVICELIST list[4];
    UINT there = 0, size = 0;
    CHECK(GetRawInputDeviceList(NULL, &there, sizeof list[0]) == 0 && there == 2);
    there = 1;
    CHECK(GetRawInputDeviceList(list, &there, sizeof list[0]) == (UINT)-1 && GetLastError() == ERROR_INSUFFICIENT_BUFFER && there == 2);
    CHECK(GetRawInputDeviceList(list, &there, sizeof list[0]) == 2 && list[0].dwType == RIM_TYPEMOUSE && list[1].dwType == RIM_TYPEKEYBOARD);
    char name[200];
    WCHAR wide[200];
    CHECK(GetRawInputDeviceInfoA(list[0].hDevice, RIDI_DEVICENAME, NULL, &size) == 0 && size > 40 && size < 200);
    UINT exact = size;
    CHECK(GetRawInputDeviceInfoA(list[0].hDevice, RIDI_DEVICENAME, name, &size) == exact && strlen(name) + 1 == exact && !strncmp(name, "\\\\?\\HID#", 8));
    CHECK(GetRawInputDeviceInfoW(list[0].hDevice, RIDI_DEVICENAME, wide, &size) == exact && wide[exact - 2] == '}' && !wide[exact - 1]);
    size = exact - 1;
    CHECK(GetRawInputDeviceInfoA(list[0].hDevice, RIDI_DEVICENAME, name, &size) == (UINT)-1 && GetLastError() == ERROR_INSUFFICIENT_BUFFER && size == exact);
    RID_DEVICE_INFO info = {.cbSize = sizeof info};
    size = sizeof info;
    CHECK(size == 32 && GetRawInputDeviceInfoA(list[0].hDevice, RIDI_DEVICEINFO, &info, &size) == 32 && info.dwType == RIM_TYPEMOUSE && info.mouse.dwNumberOfButtons == 5);
    CHECK(GetRawInputDeviceInfoA(list[1].hDevice, RIDI_DEVICEINFO, &info, &size) == 32 && info.dwType == RIM_TYPEKEYBOARD && info.keyboard.dwNumberOfKeysTotal == 101);
    info.cbSize = 0;
    CHECK(GetRawInputDeviceInfoA(list[1].hDevice, RIDI_DEVICEINFO, &info, &size) == (UINT)-1 && GetLastError() == ERROR_INVALID_PARAMETER);
    CHECK(GetRawInputDeviceInfoA(NULL, RIDI_DEVICENAME, NULL, &size) == (UINT)-1 && GetLastError() == ERROR_INVALID_HANDLE);
}

/* A controller among the devices, and the messages when it comes and goes. Real ones may be here too. */
static void controllers(void)
{
    enum { GAMEPAD = 5, DEVICE_CHANGE = 0x0219 };
    RAWINPUTDEVICELIST list[8];
    UINT before = 8, there = 8, size = 200;
    char name[200] = "";
    RID_DEVICE_INFO info = {.cbSize = sizeof info};
    CHECK((before = GetRawInputDeviceList(list, &before, sizeof list[0])) >= 2 && ask(GAMEPAD, RIDEV_DEVNOTIFY | RIDEV_INPUTSINK, window));
    clear();
    kit_test_pad("in");
    MSG message = {0};
    CHECK(PeekMessageA(&message, NULL, WM_INPUT_DEVICE_CHANGE, WM_INPUT_DEVICE_CHANGE, PM_REMOVE) && message.hwnd == window && message.wParam == GIDC_ARRIVAL);
    const HANDLE pad = (HANDLE)message.lParam;
    CHECK(count(DEVICE_CHANGE, DEVICE_CHANGE) == 1);
    CHECK((there = GetRawInputDeviceList(list, &there, sizeof list[0])) == before + 1 && list[there - 1].dwType == RIM_TYPEHID);
    CHECK(GetRawInputDeviceInfoA(pad, RIDI_DEVICENAME, name, &size) > 40 && strstr(name, "VID_1209&PID_0001&IG_"));
    size = sizeof info;
    CHECK(GetRawInputDeviceInfoA(pad, RIDI_DEVICEINFO, &info, &size) == 32 && info.dwType == RIM_TYPEHID && info.hid.dwVendorId == 0x1209 && info.hid.usUsagePage == 1 && info.hid.usUsage == GAMEPAD);
    clear();
    kit_test_pad("out");
    CHECK(PeekMessageA(&message, NULL, WM_INPUT_DEVICE_CHANGE, WM_INPUT_DEVICE_CHANGE, PM_REMOVE) && message.wParam == GIDC_REMOVAL && (HANDLE)message.lParam == pad);
    CHECK(count(DEVICE_CHANGE, DEVICE_CHANGE) == 1 && GetRawInputDeviceInfoA(pad, RIDI_DEVICENAME, NULL, &size) == (UINT)-1 && GetLastError() == ERROR_INVALID_HANDLE);
    CHECK(ask(GAMEPAD, RIDEV_REMOVE, NULL));
}

static void reading(void)
{
    kit_mouse_move((POINT){10, 10});
    clear();
    CHECK(ask(MOUSE, 0, NULL) && ask(KEYBOARD, 0, NULL));
    kit_mouse_move((POINT){17, 5});
    MSG message;
    RAWINPUT input;
    UINT size = 0, needed = sizeof(RAWINPUTHEADER) + sizeof(RAWMOUSE);
    CHECK(PeekMessageA(&message, NULL, 0, 0, PM_REMOVE) && message.message == WM_INPUT && message.hwnd == window && GET_RAWINPUT_CODE_WPARAM(message.wParam) == RIM_INPUT);
    HRAWINPUT handle = (HRAWINPUT)message.lParam;
    CHECK(GetRawInputData(handle, RID_INPUT, NULL, &size, sizeof(RAWINPUTHEADER)) == 0 && size == needed);
    size = needed - 1;
    CHECK(GetRawInputData(handle, RID_INPUT, &input, &size, sizeof(RAWINPUTHEADER)) == (UINT)-1 && GetLastError() == ERROR_INSUFFICIENT_BUFFER);
    CHECK(GetRawInputData(handle, RID_INPUT, &input, &size, 16) == (UINT)-1 && GetLastError() == ERROR_INVALID_PARAMETER);
    CHECK(GetRawInputData(handle, 1, &input, &size, sizeof(RAWINPUTHEADER)) == (UINT)-1 && GetLastError() == ERROR_INVALID_PARAMETER);
    CHECK(GetRawInputData(NULL, RID_INPUT, &input, &size, sizeof(RAWINPUTHEADER)) == (UINT)-1 && GetLastError() == ERROR_INVALID_HANDLE);
    size = sizeof input;
    CHECK(GetRawInputData(handle, RID_HEADER, &input, &size, sizeof(RAWINPUTHEADER)) == sizeof(RAWINPUTHEADER) && input.header.dwSize == needed && input.header.hDevice);
    /* The handle is still good after a hundred others, as for a program that keeps it while it handles the message. */
    for (int i = 0; i < 50; ++i) kit_key('Q', true, false), kit_key('Q', false, false);
    CHECK(count(WM_INPUT, WM_INPUT) == 100);
    CHECK(GetRawInputData(handle, RID_INPUT, &input, &size, sizeof(RAWINPUTHEADER)) == needed && input.data.mouse.lLastX == 7 && input.data.mouse.lLastY == -5);
    CHECK(DefWindowProcA(window, WM_INPUT, message.wParam, message.lParam) == 0 && DefRawInputProc(NULL, 0, sizeof(RAWINPUTHEADER)) == 0 && DefRawInputProc(NULL, 0, 1) == -1);
    clear();
}

static void mouse(void)
{
    /* Movement that waits grows, but never past a button, and not once the program has read or taken it. */
    kit_mouse_move((POINT){20, 20}), clear();
    kit_mouse_move((POINT){21, 22}), kit_mouse_move((POINT){25, 20});
    kit_mouse_button(0, true), kit_mouse_move((POINT){26, 20}), kit_mouse_button(0, false);
    CHECK(moved(5, 0) && buttons(RI_MOUSE_LEFT_BUTTON_DOWN, 0) && moved(1, 0) && buttons(RI_MOUSE_LEFT_BUTTON_UP, 0));
    CHECK(count(WM_INPUT, WM_INPUT) == 0 && count(WM_MOUSEFIRST, WM_MOUSELAST) == 4); /* and the plain messages came too */
    MSG message;
    kit_mouse_move((POINT){30, 20});
    CHECK(PeekMessageA(&message, NULL, WM_INPUT, WM_INPUT, PM_REMOVE));
    kit_mouse_move((POINT){31, 20});
    CHECK(moved(1, 0));
    for (UINT i = 1; i < 5; ++i) {
        kit_mouse_button(i, true), kit_mouse_button(i, false);
        CHECK(buttons((USHORT)(1 << 2 * i), 0) && buttons((USHORT)(2 << 2 * i), 0));
    }
    kit_mouse_wheel(-2), kit_mouse_wheel_across(1);
    CHECK(buttons(RI_MOUSE_WHEEL, -240) && buttons(RI_MOUSE_HWHEEL, 120));
    /* A program that puts the cursor back in the middle sees no movement from that. */
    SetCursorPos(100, 100);
    kit_mouse_move((POINT){100, 100});
    CHECK(count(WM_INPUT, WM_INPUT) == 0);
    /* However long the program is away, its queue keeps room for a key. */
    clear();
    for (int i = 0; i < 2000; ++i) kit_mouse_move((POINT){i % 2, i % 3});
    kit_key('W', true, false);
    CHECK(count(WM_INPUT, WM_INPUT) == 2 && count(WM_KEYDOWN, WM_KEYDOWN) == 1);
    kit_key('W', false, false);
    clear();
}

static void keyboard(void)
{
    kit_key('W', true, false), kit_key('W', true, true), kit_key('W', false, false);
    CHECK(key(0x11, RI_KEY_MAKE, 'W', WM_KEYDOWN) && key(0x11, RI_KEY_MAKE, 'W', WM_KEYDOWN) && key(0x11, RI_KEY_BREAK, 'W', WM_KEYUP));
    kit_key(VK_UP, true, false), kit_key(VK_UP, false, false);
    CHECK(key(0x48, RI_KEY_E0, VK_UP, WM_KEYDOWN) && key(0x48, RI_KEY_E0 | RI_KEY_BREAK, VK_UP, WM_KEYUP));
    kit_key(VK_RCONTROL, true, false), kit_key(VK_RCONTROL, false, false), kit_key(VK_RSHIFT, true, false), kit_key(VK_RSHIFT, false, false);
    CHECK(key(0x1d, RI_KEY_E0, VK_CONTROL, WM_KEYDOWN) && key(0x1d, RI_KEY_E0 | RI_KEY_BREAK, VK_CONTROL, WM_KEYUP));
    CHECK(key(0x36, 0, VK_SHIFT, WM_KEYDOWN) && key(0x36, RI_KEY_BREAK, VK_SHIFT, WM_KEYUP));
    kit_key(VK_LMENU, true, false), kit_key('X', true, false), kit_key('X', false, false), kit_key(VK_LMENU, false, false);
    CHECK(key(0x38, 0, VK_MENU, WM_SYSKEYDOWN) && key(0x2d, 0, 'X', WM_SYSKEYDOWN) && key(0x2d, RI_KEY_BREAK, 'X', WM_SYSKEYUP) && key(0x38, RI_KEY_BREAK, VK_MENU, WM_SYSKEYUP));
    kit_key(VK_RETURN, true, false), kit_key(VK_RETURN, false, false), kit_key_at(VK_RETURN, 0x9c, true, false), kit_key_at(VK_RETURN, 0x9c, false, false);
    CHECK(key(0x1c, 0, VK_RETURN, WM_KEYDOWN) && key(0x1c, RI_KEY_BREAK, VK_RETURN, WM_KEYUP));
    CHECK(key(0x1c, RI_KEY_E0, VK_RETURN, WM_KEYDOWN) && key(0x1c, RI_KEY_E0 | RI_KEY_BREAK, VK_RETURN, WM_KEYUP)); /* the numpad's */
    kit_key(VK_PAUSE, true, false), kit_key(VK_PAUSE, false, false);
    CHECK(key(0x1d, RI_KEY_E1, VK_PAUSE, WM_KEYDOWN) && key(0x1d, RI_KEY_E1 | RI_KEY_BREAK, VK_PAUSE, WM_KEYUP));
    clear();
}

/* RIDEV_NOLEGACY, for one device and then the other, and who gets it when another program is in front. */
static void alone(void)
{
    CHECK(ask(MOUSE, RIDEV_NOLEGACY, NULL));
    kit_mouse_move((POINT){40, 40}), kit_mouse_button(0, true), kit_mouse_button(0, false), kit_mouse_wheel(1), kit_key('A', true, false), kit_text("a");
    CHECK(count(WM_INPUT, WM_INPUT) == 5 && count(WM_MOUSEFIRST, WM_MOUSELAST) == 0 && count(WM_KEYFIRST, WM_KEYLAST) == 2);
    POINT at;
    CHECK(GetCursorPos(&at) && at.x == 40 && at.y == 40 && GetAsyncKeyState('A') & 0x8000);
    CHECK(ask(KEYBOARD, RIDEV_NOLEGACY | RIDEV_APPKEYS, NULL) && ask(MOUSE, 0, NULL));
    kit_mouse_move((POINT){41, 40}), kit_key('A', false, false), kit_text("a");
    CHECK(count(WM_INPUT, WM_INPUT) == 2 && count(WM_MOUSEFIRST, WM_MOUSELAST) == 1 && count(WM_KEYFIRST, WM_KEYLAST) == 0);

    HWND other = CreateWindowExA(0, "raw", "", WS_POPUP, 0, 0, 10, 10, window, NULL, NULL, NULL);
    CHECK(ask(MOUSE, RIDEV_INPUTSINK, other) && ask(KEYBOARD, 0, other));
    kit_mouse_move((POINT){45, 40});
    RAWINPUT input;
    MSG message = next(&input);
    CHECK(message.hwnd == other && message.wParam == RIM_INPUT);
    kit_activate(false), clear();
    kit_mouse_move((POINT){46, 40}), kit_key('A', true, false), kit_key('A', false, false);
    message = next(&input);
    CHECK(message.hwnd == other && message.wParam == RIM_INPUTSINK && input.header.wParam == RIM_INPUTSINK && input.data.mouse.lLastX == 1);
    CHECK(count(WM_INPUT, WM_INPUT) == 0); /* the keyboard is no sink */
    kit_activate(true);
    kit_mouse_move((POINT){47, 40});
    DestroyWindow(other); /* and its registrations go with it, and the movement that waited */
    CHECK(count(WM_INPUT, WM_INPUT) == 0);
    HWND again = CreateWindowExA(0, "raw", "", WS_POPUP, 0, 0, 10, 10, window, NULL, NULL, NULL);
    CHECK(again == other && ask(MOUSE, RIDEV_INPUTSINK, again));
    kit_mouse_move((POINT){49, 40});
    message = next(&input);
    CHECK(message.hwnd == again && input.data.mouse.lLastX == 2);
    DestroyWindow(again);
    UINT there = 0;
    CHECK(GetRegisteredRawInputDevices(&(RAWINPUTDEVICE){0}, &there, sizeof(RAWINPUTDEVICE)) == 0);
    clear();
    /* A whole page, but for one device. */
    CHECK(ask(0, RIDEV_PAGEONLY, NULL) && ask(KEYBOARD, RIDEV_EXCLUDE, NULL));
    kit_mouse_button(0, true), kit_mouse_button(0, false), kit_key('A', true, false), kit_key('A', false, false);
    CHECK(count(WM_INPUT, WM_INPUT) == 2);
    CHECK(ask(0, RIDEV_PAGEONLY | RIDEV_REMOVE, NULL) && ask(KEYBOARD, RIDEV_REMOVE, NULL));
    kit_mouse_button(0, true), kit_mouse_button(0, false);
    CHECK(count(WM_INPUT, WM_INPUT) == 0);
    clear();
}

static void many_at_a_time(void)
{
    enum { HEADER = sizeof(RAWINPUTHEADER) };
    union { RAWINPUT first; BYTE bytes[200]; } room;
    CHECK(ask(MOUSE, 0, NULL) && ask(KEYBOARD, 0, NULL));
    UINT size = 1;
    CHECK(GetRawInputBuffer(NULL, &size, HEADER) == 0 && size == 0 && GetRawInputBuffer(&room.first, &size, HEADER) == 0);
    kit_key('A', true, false), kit_mouse_button(1, true), kit_mouse_button(1, false), kit_key('A', false, false);
    PostMessageA(window, WM_USER, 0, 0);
    PostQuitMessage(3);
    CHECK(GetRawInputBuffer(NULL, &size, HEADER) == 0 && size == 40);
    size = 39;
    CHECK(GetRawInputBuffer(&room.first, &size, HEADER) == (UINT)-1 && GetLastError() == ERROR_INSUFFICIENT_BUFFER);
    size = 40 + 48 + 47; /* not quite three */
    CHECK(GetRawInputBuffer(&room.first, &size, HEADER) == 2 && room.first.header.dwType == RIM_TYPEKEYBOARD && room.first.data.keyboard.VKey == 'A');
    const RAWINPUT *second = NEXTRAWINPUTBLOCK(&room.first);
    CHECK((const BYTE *)second == room.bytes + 40 && second->header.dwType == RIM_TYPEMOUSE && second->data.mouse.usButtonFlags == RI_MOUSE_RIGHT_BUTTON_DOWN);
    size = sizeof room;
    CHECK(GetRawInputBuffer(&room.first, &size, HEADER) == 2 && room.first.data.mouse.usButtonFlags == RI_MOUSE_RIGHT_BUTTON_UP);
    MSG message; /* the other messages are all still there, and the end of the program */
    int plain = 0;
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE) && message.message != WM_QUIT) plain += message.message == WM_USER || message.message == WM_KEYDOWN || message.message == WM_KEYUP;
    CHECK(plain == 3 && message.message == WM_QUIT && message.wParam == 3);
}

/* SDL gives movement without an end while a program reads it and shows no cursor. The cursor still has a place. */
static void holding(void)
{
    SDL_Window *shown = kit_shown();
    POINT at;
    CHECK(ask(MOUSE, 0, NULL) && !SDL_GetWindowRelativeMouseMode(shown));
    kit_mouse_move((POINT){300, 200});
    ShowCursor(FALSE);
    CHECK(SDL_GetWindowRelativeMouseMode(shown));
    clear();
    kit_mouse_relative(50.5f, 10, 50.5f, 10), kit_mouse_relative(50.5f, -4, 50.5f, -4);
    CHECK(moved(101, 6) && GetCursorPos(&at) && at.x == 319 && at.y == 206 && count(WM_MOUSEMOVE, WM_MOUSEMOVE) == 1);
    SetCursorPos(100, 100), clear();
    kit_mouse_relative(20, 10, 4, 2); /* a fast hand: the cursor goes further than the mouse, as the Mac says */
    CHECK(moved(4, 2) && GetCursorPos(&at) && at.x == 120 && at.y == 110);
    SetCursorPos(160, 120);
    CHECK(count(WM_INPUT, WM_INPUT) == 0 && SDL_GetWindowRelativeMouseMode(shown));
    ClipCursor(&(RECT){150, 110, 170, 130});
    kit_mouse_relative(-500, 0, -500, 0);
    CHECK(moved(-500, 0) && GetCursorPos(&at) && at.x == 150 && at.y == 120);
    ClipCursor(NULL);
    /* A full screen of its own size: the cursor crosses it as fast as the pointer would, and the raw movement stays as it is. */
    int across, down;
    kit_display_open(window, 640, 480, NULL);
    SDL_GetWindowSize(shown, &across, &down);
    SetCursorPos(0, 240), clear();
    kit_mouse_relative((float)across / 2, 0, (float)across / 2, 0);
    CHECK(across != 640 && moved(across / 2, 0) && GetCursorPos(&at) && abs(at.x - 320) <= 1 && at.y == 240);
    kit_display_close();
    SetCursorPos(150, 120);
    /* DirectInput takes the mouse for itself: the cursor stays, and both read the movement. */
    kit_mouse_exclusive(true), clear();
    kit_mouse_relative(9, 9, 9, 9);
    CHECK(moved(9, 9) && GetCursorPos(&at) && at.x == 150 && count(WM_MOUSEMOVE, WM_MOUSEMOVE) == 0);
    kit_mouse_exclusive(false);
    CHECK(SDL_GetWindowRelativeMouseMode(shown));
    ShowCursor(TRUE);
    CHECK(!SDL_GetWindowRelativeMouseMode(shown));
    ShowCursor(FALSE);
    CHECK(SDL_GetWindowRelativeMouseMode(shown) && ask(MOUSE, RIDEV_REMOVE, NULL) && !SDL_GetWindowRelativeMouseMode(shown));
    ShowCursor(TRUE);
    CHECK(!SDL_GetWindowMouseGrab(shown) && ask(MOUSE, RIDEV_NOLEGACY | RIDEV_CAPTUREMOUSE, window) && SDL_GetWindowMouseGrab(shown));
    CHECK(ask(MOUSE, RIDEV_REMOVE, NULL) && !SDL_GetWindowMouseGrab(shown));
}

int main(void)
{
    CHECK(SDL_Init(SDL_INIT_VIDEO));
    WNDCLASSA type = {.lpfnWndProc = DefWindowProcA, .lpszClassName = "raw"};
    RegisterClassA(&type);
    window = CreateWindowExA(0, "raw", "raw", WS_POPUP | WS_VISIBLE, 0, 0, 320, 240, NULL, NULL, NULL, NULL);
    CHECK(window && GetFocus() == window);
    UpdateWindow(window);
    clear();
    kit_mouse_move((POINT){1, 1});
    CHECK(count(WM_INPUT, WM_INPUT) == 0);
    registering();
    devices();
    controllers();
    reading();
    mouse();
    keyboard();
    alone();
    holding();
    many_at_a_time();
    return failures != 0;
}
