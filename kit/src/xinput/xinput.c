/* XInput over SDL's gamepads. Up to four are given a place in the order they arrive, and keep it until they leave. */
#include <xinput.h>

#include "../window/clock.h"
#include "../window/kit.h"
#include "../window/raw_input.h"

#include <SDL3/SDL.h>

typedef struct Pad {
    SDL_JoystickID id; /* 0: nobody has this place */
    SDL_Gamepad *gamepad;
    XINPUT_STATE state;
    XINPUT_VIBRATION shaking;
    Uint64 shaken; /* when SDL was last told: it stops by itself after a minute */
    unsigned keys; /* for XInputGetKeystroke: which are down, and when each repeats */
    Uint64 repeats[24];
} Pad;

static Pad pads[XUSER_MAX_COUNT];
static bool silent; /* XInputEnable(FALSE) */
static SDL_Mutex *lock;

static void shake(Pad *pad)
{
    XINPUT_VIBRATION as = silent ? (XINPUT_VIBRATION){0} : pad->shaking;
    SDL_RumbleGamepad(pad->gamepad, as.wLeftMotorSpeed, as.wRightMotorSpeed, 60000);
    pad->shaken = SDL_GetTicks();
}

static void arrivals(void)
{
    for (int i = 0; i < XUSER_MAX_COUNT; ++i) {
        if (!pads[i].id || SDL_GamepadConnected(pads[i].gamepad)) continue;
        SDL_CloseGamepad(pads[i].gamepad);
        pads[i] = (Pad){0};
    }
    int count = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    for (int n = 0; ids && n < count; ++n) {
        Pad *free = NULL;
        bool known = false;
        for (int i = XUSER_MAX_COUNT; i--;) {
            if (pads[i].id == ids[n]) known = true;
            if (!pads[i].id) free = &pads[i];
        }
        if (known || !free) continue;
        SDL_Gamepad *gamepad = SDL_OpenGamepad(ids[n]);
        if (gamepad) *free = (Pad){.id = ids[n], .gamepad = gamepad};
    }
    SDL_free(ids);
}

static XINPUT_GAMEPAD read_pad(SDL_Gamepad *g)
{
    static const struct { SDL_GamepadButton button; WORD bit; } buttons[] = {
        {SDL_GAMEPAD_BUTTON_DPAD_UP, XINPUT_GAMEPAD_DPAD_UP}, {SDL_GAMEPAD_BUTTON_DPAD_DOWN, XINPUT_GAMEPAD_DPAD_DOWN},
        {SDL_GAMEPAD_BUTTON_DPAD_LEFT, XINPUT_GAMEPAD_DPAD_LEFT}, {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, XINPUT_GAMEPAD_DPAD_RIGHT},
        {SDL_GAMEPAD_BUTTON_START, XINPUT_GAMEPAD_START}, {SDL_GAMEPAD_BUTTON_BACK, XINPUT_GAMEPAD_BACK},
        {SDL_GAMEPAD_BUTTON_LEFT_STICK, XINPUT_GAMEPAD_LEFT_THUMB}, {SDL_GAMEPAD_BUTTON_RIGHT_STICK, XINPUT_GAMEPAD_RIGHT_THUMB},
        {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, XINPUT_GAMEPAD_LEFT_SHOULDER}, {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER},
        {SDL_GAMEPAD_BUTTON_SOUTH, XINPUT_GAMEPAD_A}, {SDL_GAMEPAD_BUTTON_EAST, XINPUT_GAMEPAD_B},
        {SDL_GAMEPAD_BUTTON_WEST, XINPUT_GAMEPAD_X}, {SDL_GAMEPAD_BUTTON_NORTH, XINPUT_GAMEPAD_Y}};
    XINPUT_GAMEPAD out = {0};
    for (size_t i = 0; i < SDL_arraysize(buttons); ++i) {
        if (SDL_GetGamepadButton(g, buttons[i].button)) out.wButtons |= buttons[i].bit;
    }
    out.bLeftTrigger = (BYTE)(SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) >> 7);
    out.bRightTrigger = (BYTE)(SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) >> 7);
    out.sThumbLX = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTX), out.sThumbRX = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_RIGHTX);
    out.sThumbLY = (SHORT)~SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTY), out.sThumbRY = (SHORT)~SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_RIGHTY); /* up is positive */
    return out;
}

/* The pad at a place, with its newest state, or NULL. Call unlock after it, whatever it says. */
static Pad *take(DWORD user)
{
    static SDL_InitState once;
    if (SDL_ShouldInit(&once)) {
        lock = SDL_CreateMutex();
        SDL_SetInitialized(&once, SDL_InitSubSystem(SDL_INIT_GAMEPAD));
    }
    SDL_LockMutex(lock);
    if (user >= XUSER_MAX_COUNT) return NULL;
    SDL_UpdateGamepads();
    arrivals();
    Pad *pad = &pads[user];
    if (!pad->id) return NULL;
    if ((pad->shaking.wLeftMotorSpeed || pad->shaking.wRightMotorSpeed) && SDL_GetTicks() - pad->shaken > 30000) shake(pad);
    XINPUT_GAMEPAD now = silent ? (XINPUT_GAMEPAD){0} : read_pad(pad->gamepad);
    if (memcmp(&now, &pad->state.Gamepad, sizeof now)) pad->state.Gamepad = now, ++pad->state.dwPacketNumber;
    return pad;
}
static DWORD leave(DWORD user, DWORD result)
{
    SDL_UnlockMutex(lock);
    return user >= XUSER_MAX_COUNT ? ERROR_BAD_ARGUMENTS : result;
}

DWORD WINAPI XInputGetState(DWORD user, XINPUT_STATE *state)
{
    Pad *pad = take(user);
    if (pad && state) *state = pad->state;
    return leave(user, pad ? ERROR_SUCCESS : ERROR_DEVICE_NOT_CONNECTED);
}

bool kit_xinput_ids(DWORD user, WORD ids[3])
{
    Pad *pad = take(user);
    if (pad) {
        ids[0] = SDL_GetGamepadVendor(pad->gamepad), ids[1] = SDL_GetGamepadProduct(pad->gamepad), ids[2] = SDL_GetGamepadProductVersion(pad->gamepad);
        if (!ids[0]) ids[0] = 0x045e, ids[1] = 0x028e; /* one that does not say: as an Xbox 360 controller */
    }
    return leave(user, pad ? ERROR_SUCCESS : ERROR_DEVICE_NOT_CONNECTED) == ERROR_SUCCESS;
}

DWORD WINAPI XInputSetState(DWORD user, XINPUT_VIBRATION *vibration)
{
    Pad *pad = take(user);
    if (pad && vibration) {
        bool same = !memcmp(&pad->shaking, vibration, sizeof *vibration);
        pad->shaking = *vibration;
        if (!same) shake(pad);
    }
    return leave(user, pad ? ERROR_SUCCESS : ERROR_DEVICE_NOT_CONNECTED);
}

DWORD WINAPI XInputGetCapabilities(DWORD user, DWORD flags, XINPUT_CAPABILITIES *capabilities)
{
    Pad *pad = take(user);
    if (flags & ~(DWORD)XINPUT_FLAG_GAMEPAD) return leave(user, ERROR_BAD_ARGUMENTS);
    if (pad && capabilities) {
        SDL_Joystick *joystick = SDL_GetGamepadJoystick(pad->gamepad);
        bool shakes = SDL_GetBooleanProperty(SDL_GetGamepadProperties(pad->gamepad), SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN, false);
        SDL_JoystickType type = SDL_GetJoystickType(joystick);
        BYTE kind = type == SDL_JOYSTICK_TYPE_WHEEL ? XINPUT_DEVSUBTYPE_WHEEL : type == SDL_JOYSTICK_TYPE_ARCADE_STICK ? XINPUT_DEVSUBTYPE_ARCADE_STICK
            : type == SDL_JOYSTICK_TYPE_FLIGHT_STICK ? XINPUT_DEVSUBTYPE_FLIGHT_STICK : XINPUT_DEVSUBTYPE_GAMEPAD;
        *capabilities = (XINPUT_CAPABILITIES){.Type = XINPUT_DEVTYPE_GAMEPAD, .SubType = kind};
        if (SDL_GetGamepadConnectionState(pad->gamepad) == SDL_JOYSTICK_CONNECTION_WIRELESS) capabilities->Flags |= XINPUT_CAPS_WIRELESS;
        /* The parts it has: every bit of their values that can change. */
        capabilities->Gamepad = (XINPUT_GAMEPAD){0xf3ff, 0xff, 0xff, (SHORT)0xffc0, (SHORT)0xffc0, (SHORT)0xffc0, (SHORT)0xffc0};
        if (shakes) capabilities->Vibration = (XINPUT_VIBRATION){0xff, 0xff};
    }
    return leave(user, pad ? ERROR_SUCCESS : ERROR_DEVICE_NOT_CONNECTED);
}

void WINAPI XInputEnable(BOOL enable)
{
    take(0);
    if (silent != !enable) {
        silent = !enable;
        for (int i = 0; i < XUSER_MAX_COUNT; ++i) {
            if (pads[i].id) shake(&pads[i]);
        }
    }
    leave(0, 0);
}

DWORD WINAPI XInputGetBatteryInformation(DWORD user, BYTE type, XINPUT_BATTERY_INFORMATION *battery)
{
    Pad *pad = take(user);
    if (pad && battery) {
        int percent = -1;
        SDL_PowerState power = SDL_GetGamepadPowerInfo(pad->gamepad, &percent);
        *battery = (XINPUT_BATTERY_INFORMATION){BATTERY_TYPE_WIRED, BATTERY_LEVEL_FULL};
        if (type == BATTERY_DEVTYPE_HEADSET) *battery = (XINPUT_BATTERY_INFORMATION){BATTERY_TYPE_DISCONNECTED, BATTERY_LEVEL_EMPTY};
        else if (power != SDL_POWERSTATE_NO_BATTERY && percent >= 0)
            *battery = (XINPUT_BATTERY_INFORMATION){BATTERY_TYPE_NIMH, percent > 66 ? BATTERY_LEVEL_FULL : percent > 33 ? BATTERY_LEVEL_MEDIUM : percent > 5 ? BATTERY_LEVEL_LOW : BATTERY_LEVEL_EMPTY};
    }
    return leave(user, pad ? ERROR_SUCCESS : ERROR_DEVICE_NOT_CONNECTED);
}

/* The state as keys that go down, repeat and come up, one for each call. */
static const WORD key_codes[24] = {
    VK_PAD_DPAD_UP, VK_PAD_DPAD_DOWN, VK_PAD_DPAD_LEFT, VK_PAD_DPAD_RIGHT, VK_PAD_START, VK_PAD_BACK, VK_PAD_LTHUMB_PRESS, VK_PAD_RTHUMB_PRESS,
    VK_PAD_LSHOULDER, VK_PAD_RSHOULDER, VK_PAD_LTRIGGER, VK_PAD_RTRIGGER, VK_PAD_A, VK_PAD_B, VK_PAD_X, VK_PAD_Y,
    VK_PAD_LTHUMB_UP, VK_PAD_LTHUMB_DOWN, VK_PAD_LTHUMB_RIGHT, VK_PAD_LTHUMB_LEFT, VK_PAD_RTHUMB_UP, VK_PAD_RTHUMB_DOWN, VK_PAD_RTHUMB_RIGHT, VK_PAD_RTHUMB_LEFT};
static unsigned keys_down(const XINPUT_GAMEPAD *g)
{
    enum { L = XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE, R = XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE, T = XINPUT_GAMEPAD_TRIGGER_THRESHOLD };
    unsigned keys = g->wButtons; /* the same order, with the triggers in the two bits that no button has */
    const bool more[] = {g->sThumbLY > L, g->sThumbLY < -L, g->sThumbLX > L, g->sThumbLX < -L, g->sThumbRY > R, g->sThumbRY < -R, g->sThumbRX > R, g->sThumbRX < -R};
    keys |= (g->bLeftTrigger > T ? 1u << 10 : 0) | (g->bRightTrigger > T ? 1u << 11 : 0);
    for (int i = 0; i < 8; ++i) keys |= more[i] ? 1u << (16 + i) : 0;
    return keys;
}
DWORD WINAPI XInputGetKeystroke(DWORD user, DWORD reserved, PXINPUT_KEYSTROKE keystroke)
{
    (void)reserved;
    DWORD first = user == XUSER_INDEX_ANY ? 0 : user, last = user == XUSER_INDEX_ANY ? XUSER_MAX_COUNT - 1 : user;
    bool connected = false;
    for (DWORD i = first; i <= last; ++i) {
        Pad *pad = take(i);
        connected |= pad != NULL;
        unsigned now = pad ? keys_down(&pad->state.Gamepad) : 0;
        for (int k = 0; pad && keystroke && k < 24; ++k) {
            bool down = now >> k & 1, was = pad->keys >> k & 1;
            bool again = down && was && kit_ticks() >= pad->repeats[k];
            if (down == was && !again) continue;
            pad->keys = down ? pad->keys | 1u << k : pad->keys & ~(1u << k);
            pad->repeats[k] = kit_ticks() + (again ? 100 : 400);
            WORD flags = !down ? XINPUT_KEYSTROKE_KEYUP : again ? XINPUT_KEYSTROKE_KEYDOWN | XINPUT_KEYSTROKE_REPEAT : XINPUT_KEYSTROKE_KEYDOWN;
            *keystroke = (XINPUT_KEYSTROKE){key_codes[k], 0, flags, (BYTE)i, 0};
            return leave(i, ERROR_SUCCESS);
        }
        leave(i, 0);
    }
    if (user != XUSER_INDEX_ANY && user >= XUSER_MAX_COUNT) return ERROR_BAD_ARGUMENTS;
    return connected ? ERROR_EMPTY : ERROR_DEVICE_NOT_CONNECTED;
}

/* A headset in the controller: there is none to find. */
DWORD WINAPI XInputGetDSoundAudioDeviceGuids(DWORD user, GUID *render, GUID *capture)
{
    Pad *pad = take(user);
    if (render) *render = (GUID){0};
    if (capture) *capture = (GUID){0};
    return leave(user, pad ? ERROR_SUCCESS : ERROR_DEVICE_NOT_CONNECTED);
}
DWORD WINAPI XInputGetAudioDeviceIds(DWORD user, LPWSTR render, UINT *render_size, LPWSTR capture, UINT *capture_size)
{
    Pad *pad = take(user);
    if (render && render_size && *render_size) *render = 0;
    if (capture && capture_size && *capture_size) *capture = 0;
    if (render_size) *render_size = 0;
    if (capture_size) *capture_size = 0;
    return leave(user, pad ? ERROR_SUCCESS : ERROR_DEVICE_NOT_CONNECTED);
}
