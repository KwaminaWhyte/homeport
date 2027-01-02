/* The old joystick calls of winmm, over the same controllers as DirectInput. */
#include "internal.h"

#include "../../dinput/controller.h"
#include "../../window/clock.h"
#include "../../window/kit.h"

#include <mmsystem.h>
#include <stdlib.h>
#include <string.h>

enum { AXES = 6 /* X, Y, Z, R, U, V */, MIDDLE = 32768, END = 65535, PERIOD_MIN = 10, PERIOD_MAX = 1000, BUTTONS = 32 };

typedef struct Stick {
    SDL_JoystickID id;
    KitController controller;
    int axis[AXES]; /* a KIT_AXIS_, or KIT_AXIS_NONE */
    UINT threshold;
} Stick;
static Stick sticks[KIT_CONTROLLERS];

typedef struct Reading { DWORD axis[AXES], buttons, hat; } Reading;

/* R is the rudder, which is the turn around Z. A slider, such as a throttle or a clutch, is Z when there is no other. */
static void name_axes(Stick *stick)
{
    static const int same[AXES] = {KIT_AXIS_X, KIT_AXIS_Y, KIT_AXIS_Z, KIT_AXIS_RZ, KIT_AXIS_RX, KIT_AXIS_RY}, sliders[] = {KIT_AXIS_SLIDER, KIT_AXIS_SLIDER2},
        spare[] = {2, 4, 5};
    const int *source = stick->controller.plan.source;
    for (int i = 0; i < AXES; ++i) stick->axis[i] = source[same[i]] == KIT_AXIS_NONE ? KIT_AXIS_NONE : same[i];
    for (int i = 0; i < 2; ++i) {
        for (int n = 0; n < 3 && source[sliders[i]] != KIT_AXIS_NONE; ++n) {
            if (stick->axis[spare[n]] != KIT_AXIS_NONE) continue;
            stick->axis[spare[n]] = sliders[i];
            break;
        }
    }
}

/* The joystick with this number, with its newest state, or NULL. */
static Stick *take(UINT_PTR number)
{
    SDL_JoystickID places[KIT_CONTROLLERS];
    if (number >= KIT_CONTROLLERS) return NULL;
    kit_controllers(places);
    Stick *stick = &sticks[number];
    if (stick->id != places[number]) {
        kit_controller_close(&stick->controller);
        stick->id = 0;
        if (places[number] && kit_controller_open(&stick->controller, places[number])) {
            stick->id = places[number];
            kit_controller_use(&stick->controller);
            name_axes(stick);
        }
    }
    if (!stick->id) return NULL;
    SDL_UpdateJoysticks();
    return SDL_JoystickConnected(stick->controller.joystick) ? stick : NULL;
}

static Reading newest(Stick *stick)
{
    static const WORD angles[16] = {END, 0, 9000, 4500, 18000, END, 13500, END, 27000, 31500, END, END, 22500, END, END, END};
    Reading now = {.hat = END};
    SDL_Joystick *joystick = stick->controller.joystick;
    for (int i = 0; i < AXES; ++i)
        now.axis[i] = stick->axis[i] == KIT_AXIS_NONE ? 0 : (DWORD)(kit_controller_axis(&stick->controller, stick->axis[i]) + MIDDLE);
    for (int i = 0; i < min(kit_controller_buttons(&stick->controller), BUTTONS); ++i) now.buttons |= kit_controller_button(&stick->controller, i) ? 1u << i : 0;
    if (SDL_GetNumJoystickHats(joystick) > 0) now.hat = angles[SDL_GetJoystickHat(joystick, 0) & 15];
    return now;
}

static MMRESULT missing(UINT_PTR number) { return number < KIT_CONTROLLERS ? JOYERR_UNPLUGGED : JOYERR_PARMS; }

UINT WINAPI joyGetNumDevs(void) { return KIT_CONTROLLERS; } /* how many there may be, as on Windows */

/* What both kinds of letters share: the numbers. */
#define FILL(caps, stick, joystick) do { \
        (caps)->wMid = SDL_GetJoystickVendor(joystick), (caps)->wPid = SDL_GetJoystickProduct(joystick); \
        (caps)->wPeriodMin = PERIOD_MIN, (caps)->wPeriodMax = PERIOD_MAX, (caps)->wMaxAxes = AXES, (caps)->wMaxButtons = BUTTONS; \
        (caps)->wNumButtons = (UINT)min(kit_controller_buttons(&(stick)->controller), BUTTONS); \
        (caps)->wXmax = (caps)->wYmax = (caps)->wZmax = (caps)->wRmax = (caps)->wUmax = (caps)->wVmax = END; \
        for (int i = 0; i < AXES; ++i) (caps)->wNumAxes += (stick)->axis[i] != KIT_AXIS_NONE; \
        for (int i = 2; i < AXES; ++i) (caps)->wCaps |= (stick)->axis[i] != KIT_AXIS_NONE ? JOYCAPS_HASZ << (i - 2) : 0; \
        if (SDL_GetNumJoystickHats(joystick) > 0) (caps)->wCaps |= JOYCAPS_HASPOV | JOYCAPS_POV4DIR | JOYCAPS_POVCTS; \
    } while (0)

RR95_WEAK MMRESULT WINAPI joyGetDevCapsA(UINT_PTR number, LPJOYCAPSA out, UINT size)
{
    JOYCAPSA caps = {.szRegKey = "DINPUT.DLL"};
    if (!out || !size) return MMSYSERR_INVALPARAM;
    if ((UINT)number != (UINT)-1) { /* that asks for the name in the registry only */
        Stick *stick = take(number);
        if (!stick) return missing(number);
        SDL_Joystick *joystick = stick->controller.joystick;
        const char *name = SDL_GetJoystickName(joystick);
        FILL(&caps, stick, joystick);
        SDL_strlcpy(caps.szPname, name ? name : "Controller", sizeof caps.szPname);
    }
    memcpy(out, &caps, min(size, sizeof caps));
    return JOYERR_NOERROR;
}

MMRESULT WINAPI joyGetDevCapsW(UINT_PTR number, LPJOYCAPSW out, UINT size)
{
    JOYCAPSW caps = {0};
    if (!out || !size) return MMSYSERR_INVALPARAM;
    if ((UINT)number != (UINT)-1) {
        Stick *stick = take(number);
        if (!stick) return missing(number);
        SDL_Joystick *joystick = stick->controller.joystick;
        const char *name = SDL_GetJoystickName(joystick);
        WCHAR whole[MAX_PATH] = {0};
        FILL(&caps, stick, joystick);
        MultiByteToWideChar(CP_UTF8, 0, name ? name : "Controller", -1, whole, MAX_PATH - 1);
        memcpy(caps.szPname, whole, sizeof caps.szPname - sizeof(WCHAR));
    }
    MultiByteToWideChar(CP_UTF8, 0, "DINPUT.DLL", -1, caps.szRegKey, MAXPNAMELEN);
    memcpy(out, &caps, min(size, sizeof caps));
    return JOYERR_NOERROR;
}

MMRESULT WINAPI joyGetPos(UINT number, LPJOYINFO info)
{
    if (!info) return MMSYSERR_INVALPARAM;
    Stick *stick = take(number);
    if (!stick) return missing(number);
    Reading now = newest(stick);
    *info = (JOYINFO){now.axis[0], now.axis[1], now.axis[2], now.buttons};
    return JOYERR_NOERROR;
}

RR95_WEAK MMRESULT WINAPI joyGetPosEx(UINT number, LPJOYINFOEX info)
{
    if (!info) return MMSYSERR_INVALPARAM;
    if (info->dwSize < sizeof *info) return JOYERR_PARMS;
    Stick *stick = take(number);
    if (!stick) return missing(number);
    Reading now = newest(stick);
    DWORD wanted = info->dwFlags, *axes[AXES] = {&info->dwXpos, &info->dwYpos, &info->dwZpos, &info->dwRpos, &info->dwUpos, &info->dwVpos};
    for (int i = 0; i < AXES; ++i) {
        enum { NEUTRAL = END / 20 }; /* what JOY_USEDEADZONE calls the middle */
        if (wanted & JOY_USEDEADZONE && abs((int)now.axis[i] - MIDDLE) < NEUTRAL && stick->axis[i] != KIT_AXIS_NONE) now.axis[i] = MIDDLE;
        if (wanted & (DWORD)JOY_RETURNX << i) *axes[i] = now.axis[i];
    }
    if (wanted & JOY_RETURNBUTTONS) {
        info->dwButtons = now.buttons, info->dwButtonNumber = 0;
        for (int i = 0; i < BUTTONS; ++i) info->dwButtonNumber += now.buttons >> i & 1;
    }
    if (wanted & (JOY_RETURNPOV | JOY_RETURNPOVCTS)) info->dwPOV = now.hat;
    return JOYERR_NOERROR;
}

MMRESULT WINAPI joyGetThreshold(UINT number, LPUINT threshold)
{
    if (!threshold) return MMSYSERR_INVALPARAM;
    if (!take(number)) return missing(number);
    *threshold = sticks[number].threshold;
    return JOYERR_NOERROR;
}

MMRESULT WINAPI joySetThreshold(UINT number, UINT threshold)
{
    if (threshold > END) return MMSYSERR_INVALPARAM;
    if (!take(number)) return missing(number);
    sticks[number].threshold = threshold;
    return JOYERR_NOERROR;
}

/* A window that is told of the first or second joystick with messages. */
static struct Capture { HWND hwnd; uint64_t due; UINT period; bool only_changes, told; Reading last; } captures[2];

static bool moved(const struct Capture *capture, const Reading *now, UINT threshold, int first, int last)
{
    if (!capture->only_changes || !capture->told) return true;
    for (int i = first; i <= last; ++i) {
        DWORD before = capture->last.axis[i], after = now->axis[i];
        if (before != after && (before > after ? before - after : after - before) >= threshold) return true;
    }
    return false;
}

static void tell(UINT number, struct Capture *capture)
{
    Stick *stick = take(number);
    if (!stick) return;
    Reading now = newest(stick);
    WPARAM held = now.buttons & (JOY_BUTTON1 | JOY_BUTTON2 | JOY_BUTTON3 | JOY_BUTTON4);
    LPARAM at = MAKELPARAM(now.axis[0], now.axis[1]);
    for (int i = 0; i < 4; ++i) {
        if (!((now.buttons ^ capture->last.buttons) >> i & 1)) continue;
        PostMessageA(capture->hwnd, (now.buttons >> i & 1 ? MM_JOY1BUTTONDOWN : MM_JOY1BUTTONUP) + number, held | (WPARAM)JOY_BUTTON1CHG << i, at);
    }
    capture->last.buttons = now.buttons;
    if (moved(capture, &now, stick->threshold, 0, 1)) {
        PostMessageA(capture->hwnd, MM_JOY1MOVE + number, held, at);
        capture->last.axis[0] = now.axis[0], capture->last.axis[1] = now.axis[1];
    }
    if (stick->axis[2] != KIT_AXIS_NONE && moved(capture, &now, stick->threshold, 2, 2)) {
        PostMessageA(capture->hwnd, MM_JOY1ZMOVE + number, held, MAKELPARAM(now.axis[2], 0));
        capture->last.axis[2] = now.axis[2];
    }
    capture->told = true;
}

static Uint64 step(void)
{
    Uint64 now = kit_ticks(), next = PERIOD_MAX;
    for (UINT i = 0; i < 2; ++i) {
        struct Capture *capture = &captures[i];
        if (capture->hwnd && !IsWindow(capture->hwnd)) *capture = (struct Capture){0};
        if (!capture->hwnd) continue;
        if (now >= capture->due) {
            capture->due = now + capture->period;
            tell(i, capture);
        }
        next = min(next, capture->due - now);
    }
    if (!captures[0].hwnd && !captures[1].hwnd) kit_joystick_step = NULL;
    return next;
}

RR95_WEAK MMRESULT WINAPI joySetCapture(HWND hwnd, UINT number, UINT period, BOOL changed)
{
    if (number > JOYSTICKID2 || !IsWindow(hwnd)) return JOYERR_PARMS;
    Stick *stick = take(number);
    if (!stick) return missing(number);
    if (captures[number].hwnd && IsWindow(captures[number].hwnd)) return JOYERR_NOCANDO;
    period = SDL_clamp(period, PERIOD_MIN, PERIOD_MAX);
    captures[number] = (struct Capture){.hwnd = hwnd, .due = kit_ticks() + period, .period = period, .only_changes = changed};
    captures[number].last.buttons = newest(stick).buttons;
    kit_joystick_step = step;
    return JOYERR_NOERROR;
}

RR95_WEAK MMRESULT WINAPI joyReleaseCapture(UINT number)
{
    if (number >= KIT_CONTROLLERS) return JOYERR_PARMS;
    if (number <= JOYSTICKID2) captures[number] = (struct Capture){0};
    return JOYERR_NOERROR;
}
