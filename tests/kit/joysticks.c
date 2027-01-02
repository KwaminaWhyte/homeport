/* The old joystick calls of winmm, with virtual controllers: numbers, what they can do, positions, and messages to a window. */
#include <windows.h>
#include <mmsystem.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

const char kit_program_name[] = "joysticks_test";

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "line %d: %s\n", __LINE__, #condition); return false; } } while (0)

static SDL_Joystick *attach(SDL_JoystickType type, int axes, int buttons, Uint16 product, const char *name, SDL_JoystickID *id)
{
    SDL_VirtualJoystickDesc about;
    SDL_INIT_INTERFACE(&about);
    about.type = (Uint16)type, about.naxes = (Uint16)axes, about.nbuttons = (Uint16)buttons, about.nhats = 1, about.name = name, about.vendor_id = 0x046d, about.product_id = product;
    *id = SDL_AttachVirtualJoystick(&about);
    return SDL_OpenJoystick(*id);
}

static UINT got[64], count;
static WPARAM with[64];
static LPARAM at[64];
static LRESULT CALLBACK keep(HWND hwnd, UINT message, WPARAM w, LPARAM l)
{
    if (message >= MM_JOY1MOVE && message <= MM_JOY2BUTTONUP && count < 64) got[count] = message, with[count] = w, at[count++] = l;
    return DefWindowProcA(hwnd, message, w, l);
}
static void wait_ms(DWORD ms)
{
    MSG message;
    count = 0;
    for (DWORD end = GetTickCount() + ms; (int)(end - GetTickCount()) > 0; Sleep(1)) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&message);
    }
}
/* Waits the other way, asleep in GetMessage: only the joystick can wake it. */
static UINT next_message(void)
{
    MSG message;
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        if (message.message >= MM_JOY1MOVE && message.message <= MM_JOY2BUTTONUP) return message.message;
    }
    return 0;
}

static bool asked(void)
{
    JOYCAPSA caps;
    JOYCAPSW wide;
    JOYINFO info;
    JOYINFOEX more = {.dwSize = sizeof more, .dwFlags = JOY_RETURNALL};
    UINT threshold = 9;
    CHECK(joyGetNumDevs() == 16);
    CHECK(joyGetPos(0, &info) == JOYERR_UNPLUGGED && joyGetPosEx(15, &more) == JOYERR_UNPLUGGED && joyGetDevCapsA(0, &caps, sizeof caps) == JOYERR_UNPLUGGED);
    CHECK(joyGetPosEx(16, &more) == JOYERR_PARMS && joyGetThreshold(0, &threshold) == JOYERR_UNPLUGGED);

    SDL_JoystickID wheel_id, stick_id, last_id;
    SDL_Joystick *wheel = attach(SDL_JOYSTICK_TYPE_WHEEL, 4, 25, 0xc24f, "Test wheel", &wheel_id);
    SDL_Joystick *stick = attach(SDL_JOYSTICK_TYPE_FLIGHT_STICK, 3, 6, 0x1111, "Stick with a name that is much longer than there is room for", &stick_id);
    CHECK(wheel && stick);
    CHECK(joyGetDevCapsA(0, &caps, sizeof caps) == JOYERR_NOERROR && !strcmp(caps.szPname, "Test wheel") && !strcmp(caps.szRegKey, "DINPUT.DLL"));
    CHECK(caps.wMid == 0x046d && caps.wPid == 0xc24f && caps.wXmax == 65535 && caps.wNumButtons == 25 && caps.wNumAxes == 4 && caps.wMaxAxes == 6 && caps.wMaxButtons == 32);
    CHECK(caps.wCaps == (JOYCAPS_HASZ | JOYCAPS_HASR | JOYCAPS_HASPOV | JOYCAPS_POV4DIR | JOYCAPS_POVCTS) && caps.wPeriodMin == 10 && caps.wPeriodMax == 1000);
    CHECK(joyGetDevCapsW(1, &wide, sizeof wide) == JOYERR_NOERROR && wide.szPname[0] == 'S' && wide.szPname[30] && !wide.szPname[31] && wide.wNumAxes == 3 && wide.wCaps & JOYCAPS_HASZ);
    CHECK(joyGetDevCapsA(1, &caps, sizeof caps) == JOYERR_NOERROR && strlen(caps.szPname) == 31);
    CHECK(joyGetDevCapsA((UINT_PTR)-1, &caps, sizeof caps) == JOYERR_NOERROR && !caps.szPname[0] && caps.szRegKey[0]);

    /* The wheel straight and no pedal pressed, before it has sent anything. */
    CHECK(joyGetPosEx(0, &more) == JOYERR_NOERROR && more.dwXpos == 32768 && more.dwYpos == 65535 && more.dwRpos == 65535 && more.dwZpos == 65535 && more.dwPOV == JOY_POVCENTERED);
    SDL_SetJoystickVirtualAxis(wheel, 0, -32768), SDL_SetJoystickVirtualAxis(wheel, 1, 32767), SDL_SetJoystickVirtualAxis(wheel, 2, -32768), SDL_SetJoystickVirtualAxis(wheel, 3, 0);
    SDL_SetJoystickVirtualButton(wheel, 1, true), SDL_SetJoystickVirtualButton(wheel, 24, true), SDL_SetJoystickVirtualHat(wheel, 0, SDL_HAT_LEFTUP);
    CHECK(joyGetPosEx(0, &more) == JOYERR_NOERROR && more.dwXpos == 0 && more.dwYpos == 0 && more.dwRpos == 32768 && more.dwZpos == 65535 && more.dwPOV == 31500);
    CHECK(more.dwButtons == (1u << 1 | 1u << 24) && more.dwButtonNumber == 2);
    CHECK(joyGetPos(0, &info) == JOYERR_NOERROR && info.wXpos == 0 && info.wYpos == 0 && info.wZpos == 65535 && info.wButtons == (1u << 1 | 1u << 24));
    more = (JOYINFOEX){.dwSize = sizeof more, .dwFlags = JOY_RETURNX, .dwYpos = 77, .dwButtons = 78};
    CHECK(joyGetPosEx(0, &more) == JOYERR_NOERROR && more.dwYpos == 77 && more.dwButtons == 78); /* only what was asked for */
    more.dwSize = 20;
    CHECK(joyGetPosEx(0, &more) == JOYERR_PARMS);
    SDL_SetJoystickVirtualAxis(stick, 0, 900);
    more = (JOYINFOEX){.dwSize = sizeof more, .dwFlags = JOY_RETURNX};
    CHECK(joyGetPosEx(1, &more) == JOYERR_NOERROR && more.dwXpos == 32768 + 900);
    more.dwFlags |= JOY_USEDEADZONE;
    CHECK(joyGetPosEx(1, &more) == JOYERR_NOERROR && more.dwXpos == 32768);
    CHECK(joySetThreshold(1, 500) == JOYERR_NOERROR && joyGetThreshold(1, &threshold) == JOYERR_NOERROR && threshold == 500 && joyGetThreshold(0, &threshold) == JOYERR_NOERROR && threshold == 0);

    /* The second stays the second when the first is gone, and a new one takes the free number. */
    SDL_CloseJoystick(wheel), SDL_DetachVirtualJoystick(wheel_id);
    CHECK(joyGetPos(0, &info) == JOYERR_UNPLUGGED && joyGetPos(1, &info) == JOYERR_NOERROR);
    wheel = attach(SDL_JOYSTICK_TYPE_UNKNOWN, 2, 4, 0x2222, "Another", &last_id);
    CHECK(joyGetDevCapsA(0, &caps, sizeof caps) == JOYERR_NOERROR && caps.wPid == 0x2222 && caps.wNumAxes == 2 && !(caps.wCaps & JOYCAPS_HASZ));
    SDL_CloseJoystick(wheel), SDL_DetachVirtualJoystick(last_id), SDL_CloseJoystick(stick), SDL_DetachVirtualJoystick(stick_id);
    CHECK(joyGetPos(0, &info) == JOYERR_UNPLUGGED && joyGetPos(1, &info) == JOYERR_UNPLUGGED);
    return true;
}

/* Sony's pads: SDL has their buttons in the order of an Xbox pad and L2 and R2 only as axes. Windows has them as the pad sends them. */
static bool playstation(void)
{
    static const struct { Uint16 product; UINT buttons; } pads[] = {{0x05c4, 14}, {0x09cc, 14}, {0x0ba0, 14}, {0x0ce6, 15}, {0x0df2, 15}};
    static const int sdl[15] = {SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_NORTH,
        SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, -1, -1, SDL_GAMEPAD_BUTTON_BACK, SDL_GAMEPAD_BUTTON_START,
        SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_BUTTON_RIGHT_STICK, SDL_GAMEPAD_BUTTON_GUIDE, 11, 12};
    for (int n = 0; n < 5; ++n) {
        SDL_VirtualJoystickDesc about;
        SDL_INIT_INTERFACE(&about);
        about.type = SDL_JOYSTICK_TYPE_GAMEPAD, about.naxes = SDL_GAMEPAD_AXIS_COUNT, about.nbuttons = 17, about.nhats = 1, about.name = "Pad", about.vendor_id = 0x054c, about.product_id = pads[n].product;
        SDL_JoystickID id = SDL_AttachVirtualJoystick(&about);
        SDL_Joystick *pad = SDL_OpenJoystick(id);
        JOYCAPSA caps;
        JOYINFOEX now = {.dwSize = sizeof now, .dwFlags = JOY_RETURNALL};
        CHECK(pad && joyGetDevCapsA(0, &caps, sizeof caps) == JOYERR_NOERROR && caps.wPid == pads[n].product && caps.wNumButtons == pads[n].buttons && caps.wNumAxes == 6);
        CHECK(joyGetPosEx(0, &now) == JOYERR_NOERROR && !now.dwButtons); /* nothing is pulled before the pad has sent anything */
        SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -32768), SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, -32768);
        CHECK(joyGetPosEx(0, &now) == JOYERR_NOERROR && !now.dwButtons);
        for (UINT i = 0; i < pads[n].buttons; ++i) {
            SDL_GamepadAxis trigger = i == 6 ? SDL_GAMEPAD_AXIS_LEFT_TRIGGER : SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
            if (sdl[i] < 0) SDL_SetJoystickVirtualAxis(pad, trigger, 0);
            else SDL_SetJoystickVirtualButton(pad, sdl[i], true);
            CHECK(joyGetPosEx(0, &now) == JOYERR_NOERROR && now.dwButtons == 1u << i);
            CHECK(i != 6 || (now.dwUpos == 32768 && now.dwVpos == 0)); /* and it is an axis too */
            if (sdl[i] < 0) SDL_SetJoystickVirtualAxis(pad, trigger, -32768);
            else SDL_SetJoystickVirtualButton(pad, sdl[i], false);
        }
        SDL_CloseJoystick(pad), SDL_DetachVirtualJoystick(id);
    }
    return true;
}

static bool told(void)
{
    SDL_JoystickID id;
    SDL_Joystick *stick = attach(SDL_JOYSTICK_TYPE_FLIGHT_STICK, 3, 6, 0x1111, "Stick", &id);
    HWND hwnd = CreateWindowExA(0, "joysticks", "joysticks", WS_POPUP | WS_VISIBLE, 0, 0, 320, 240, NULL, NULL, NULL, NULL);
    CHECK(joySetCapture(hwnd, 1, 20, TRUE) == JOYERR_UNPLUGGED && joySetCapture(hwnd, 2, 20, TRUE) == JOYERR_PARMS && joySetCapture(NULL, 0, 20, TRUE) == JOYERR_PARMS);

    /* Without the wish for changes only, it is told again and again. */
    CHECK(joySetCapture(hwnd, 0, 20, FALSE) == JOYERR_NOERROR && joySetCapture(hwnd, 0, 20, FALSE) == JOYERR_NOCANDO);
    wait_ms(300);
    CHECK(count >= 10 && count <= 30 && got[0] == MM_JOY1MOVE && got[1] == MM_JOY1ZMOVE && at[0] == MAKELPARAM(32768, 32768));
    CHECK(joyReleaseCapture(0) == JOYERR_NOERROR);
    wait_ms(20), wait_ms(100);
    CHECK(count == 0);

    CHECK(joySetThreshold(0, 1000) == JOYERR_NOERROR && joySetCapture(hwnd, 0, 10, TRUE) == JOYERR_NOERROR);
    wait_ms(100), wait_ms(100);
    CHECK(count == 0);
    SDL_SetJoystickVirtualAxis(stick, 0, 900);
    wait_ms(100);
    CHECK(count == 0); /* less than the threshold */
    SDL_SetJoystickVirtualAxis(stick, 0, 16384);
    wait_ms(100);
    CHECK(count == 1 && got[0] == MM_JOY1MOVE && LOWORD(at[0]) == 49152 && HIWORD(at[0]) == 32768 && with[0] == 0);
    SDL_SetJoystickVirtualAxis(stick, 2, 32767);
    wait_ms(100);
    CHECK(count == 1 && got[0] == MM_JOY1ZMOVE && LOWORD(at[0]) == 65535);
    SDL_SetJoystickVirtualButton(stick, 1, true);
    wait_ms(100);
    CHECK(count == 1 && got[0] == MM_JOY1BUTTONDOWN && with[0] == (JOY_BUTTON2 | JOY_BUTTON2CHG) && LOWORD(at[0]) == 49152);
    SDL_SetJoystickVirtualButton(stick, 1, false), SDL_SetJoystickVirtualButton(stick, 5, true); /* there are messages for four buttons */
    wait_ms(100);
    CHECK(count == 1 && got[0] == MM_JOY1BUTTONUP && with[0] == JOY_BUTTON2CHG);
    DWORD began = GetTickCount();
    for (int i = 0; i < 6; ++i) {
        SDL_SetJoystickVirtualButton(stick, 0, i % 2 == 0);
        CHECK(next_message() == (i % 2 ? MM_JOY1BUTTONUP : MM_JOY1BUTTONDOWN));
    }
    CHECK(GetTickCount() - began < 500);

    /* A window that is gone lets go of the joystick. */
    DestroyWindow(hwnd);
    wait_ms(20);
    hwnd = CreateWindowExA(0, "joysticks", "joysticks", WS_POPUP | WS_VISIBLE, 0, 0, 320, 240, NULL, NULL, NULL, NULL);
    CHECK(joySetCapture(hwnd, 0, 10, TRUE) == JOYERR_NOERROR && joyReleaseCapture(0) == JOYERR_NOERROR);
    DestroyWindow(hwnd);
    SDL_CloseJoystick(stick), SDL_DetachVirtualJoystick(id);
    return true;
}

int main(void)
{
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK);
    WNDCLASSA kind = {.lpfnWndProc = keep, .lpszClassName = "joysticks"};
    RegisterClassA(&kind);
    bool good = asked() && playstation() && told();
    SDL_Quit();
    return !good;
}
