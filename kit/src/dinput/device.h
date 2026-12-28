/* What a DirectInput device is made of: its axes, buttons and hats, and where their values come from. */
#ifndef KIT_DINPUT_DEVICE_H
#define KIT_DINPUT_DEVICE_H

#include "controller.h"

#include <dinput.h>

#include <SDL3/SDL.h>
#include <string>
#include <vector>

struct InputObject {
    std::string name;
    GUID guid;
    DWORD type;   /* DIDFT_* with the instance number */
    DWORD offset; /* in the device's own data format */
    WORD usage_page, usage;
    int source;   /* the number the value arrives under: a KIT_AXIS_, SDL's button or hat, or a DIK_ or DIMOFS_ code */
};

enum class InputKind { mouse, keyboard, joystick };

struct InputDescription {
    InputKind kind;
    GUID instance, product;
    std::string name;
    DWORD type;
    WORD usage_page, usage;
    SDL_JoystickID joystick;
    bool shakes; /* it has motors, so it can play effects */
    int place;   /* which controller it is, from 0, for the old joystick calls too */
    int pushes;  /* on how many axes it pushes, once it is open; 0: it only shakes */
};

std::vector<InputDescription> input_devices(void);
std::vector<InputObject> input_objects(const InputDescription &device, const KitController &controller);

#endif
