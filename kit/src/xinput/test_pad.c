/* A controller made of numbers, for the --pad test option: what a program does with one can be tested without having one. */
#include "../window/kit.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

static SDL_JoystickID id;
static SDL_Joystick *pad;
static bool echo; /* its triggers show how strongly it shakes */
static bool wheel; /* a wheel in place of the pad, with its parts where SDL puts those of a Logitech G29 */

static bool SDLCALL shaken(void *user, Uint16 low, Uint16 high)
{
    (void)user;
    if (!echo) return true;
    SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, (Sint16)(low - 32768));
    return SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, (Sint16)(high - 32768));
}

static bool plug_in_wheel(void)
{
    SDL_VirtualJoystickDesc about;
    SDL_INIT_INTERFACE(&about);
    about.type = SDL_JOYSTICK_TYPE_WHEEL, about.naxes = 4, about.nbuttons = 25, about.nhats = 1;
    about.name = "Test wheel", about.vendor_id = 0x046d, about.product_id = 0xc24f;
    if (!SDL_InitSubSystem(SDL_INIT_JOYSTICK)) return false;
    id = SDL_AttachVirtualJoystick(&about);
    pad = id ? SDL_OpenJoystick(id) : NULL;
    for (int pedal = 1; pad && pedal < 4; ++pedal) SDL_SetJoystickVirtualAxis(pad, pedal, SDL_JOYSTICK_AXIS_MAX);
    return wheel = pad != NULL;
}

/* The pedals go from 32767, not pressed, to -32768. */
static bool turn_wheel(const char *name, int value)
{
    static const char *const axes[] = {"steering", "clutch", "gas", "brake"};
    int button = 0;
    for (int i = 0; i < 4; ++i) {
        if (!strcmp(name, axes[i])) return SDL_SetJoystickVirtualAxis(pad, i, (Sint16)value);
    }
    if (!strcmp(name, "hat")) return SDL_SetJoystickVirtualHat(pad, 0, (Uint8)value);
    return sscanf(name, "button%d", &button) == 1 && SDL_SetJoystickVirtualButton(pad, button, value != 0);
}

static bool plug_in(void)
{
    SDL_VirtualJoystickDesc about;
    SDL_INIT_INTERFACE(&about);
    about.type = SDL_JOYSTICK_TYPE_GAMEPAD, about.naxes = SDL_GAMEPAD_AXIS_COUNT, about.nbuttons = SDL_GAMEPAD_BUTTON_DPAD_RIGHT + 1;
    about.name = "Test pad", about.vendor_id = 0x1209, about.product_id = 1, about.Rumble = shaken;
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) return false;
    id = SDL_AttachVirtualJoystick(&about);
    pad = id ? SDL_OpenJoystick(id) : NULL;
    if (!pad) return false;
    SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -32768); /* not pulled */
    return SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, -32768);
}

void kit_test_pad(const char *what)
{
    char name[32] = "";
    int value = 0;
    if (!strcmp(what, "out")) {
        SDL_CloseJoystick(pad);
        SDL_DetachVirtualJoystick(id);
        pad = NULL, id = 0, echo = false, wheel = false;
        return;
    }
    bool ready = pad || (strcmp(what, "wheel") ? plug_in() : plug_in_wheel());
    if (ready && wheel && !strcmp(what, "wheel")) return;
    if (ready && !strcmp(what, "in")) return;
    if (ready && !strcmp(what, "echo")) {
        echo = true;
        return;
    }
    if (ready && sscanf(what, "%31[^=]=%d", name, &value) == 2) {
        if (wheel && turn_wheel(name, value)) return;
        SDL_GamepadButton button = SDL_GetGamepadButtonFromString(name);
        SDL_GamepadAxis axis = SDL_GetGamepadAxisFromString(name);
        if (button != SDL_GAMEPAD_BUTTON_INVALID && SDL_SetJoystickVirtualButton(pad, button, value != 0)) return;
        if (axis != SDL_GAMEPAD_AXIS_INVALID && SDL_SetJoystickVirtualAxis(pad, axis, (Sint16)value)) return;
    }
    fprintf(stderr, "--pad %s: %s\n", what, ready ? "not one of its parts" : SDL_GetError());
}
