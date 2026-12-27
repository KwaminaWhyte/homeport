/* The devices DirectInput lists: the system mouse and keyboard, and the joysticks SDL finds. */
#include "device.h"

#include <algorithm>
#include <stdio.h>

std::vector<InputDescription> input_devices(void)
{
    std::vector<InputDescription> devices = {
        {InputKind::mouse, GUID_SysMouse, GUID_SysMouse, "Mouse", DI8DEVTYPE_MOUSE | DI8DEVTYPEMOUSE_UNKNOWN << 8, 1, 2, 0, false, 0},
        {InputKind::keyboard, GUID_SysKeyboard, GUID_SysKeyboard, "Keyboard", DI8DEVTYPE_KEYBOARD | DI8DEVTYPEKEYBOARD_PCENH << 8, 1, 6, 0, false, 0}};
    if (!SDL_InitSubSystem(SDL_INIT_JOYSTICK)) return devices;
    int count = 0;
    SDL_JoystickID *ids = SDL_GetJoysticks(&count);
    for (int i = 0; ids && i < count; ++i) {
        const char *name = SDL_GetJoystickNameForID(ids[i]);
        SDL_GUID made = SDL_GetJoystickGUIDForID(ids[i]);
        InputDescription device = {InputKind::joystick, {}, {}, name ? name : "Controller", 0, 1, 4, ids[i], false, i};
        /* A product's number is its USB maker and model, then "PIDVID", as Windows makes it. */
        device.product = {(DWORD)SDL_GetJoystickVendorForID(ids[i]) | (DWORD)SDL_GetJoystickProductForID(ids[i]) << 16, 0, 0, {0, 0, 'P', 'I', 'D', 'V', 'I', 'D'}};
        memcpy(&device.instance, &made, sizeof device.instance);
        device.instance.Data4[7] = (BYTE)(device.instance.Data4[7] + i); /* two of the same model */
        switch (SDL_GetJoystickTypeForID(ids[i])) {
        case SDL_JOYSTICK_TYPE_GAMEPAD: device.type = DI8DEVTYPE_GAMEPAD | DI8DEVTYPEGAMEPAD_STANDARD << 8, device.usage = 5; break;
        case SDL_JOYSTICK_TYPE_WHEEL: device.type = DI8DEVTYPE_DRIVING | 2 /* DI8DEVTYPEDRIVING_COMBINEDPEDALS */ << 8; break;
        case SDL_JOYSTICK_TYPE_FLIGHT_STICK: device.type = DI8DEVTYPE_FLIGHT | 2 /* DI8DEVTYPEFLIGHT_STICK */ << 8; break;
        default: device.type = DI8DEVTYPE_JOYSTICK | DI8DEVTYPEJOYSTICK_STANDARD << 8;
        }
        device.type |= DIDEVTYPE_HID;
        if (SDL_Joystick *joystick = SDL_OpenJoystick(ids[i])) {
            device.shakes = SDL_GetBooleanProperty(SDL_GetJoystickProperties(joystick), SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN, false);
            SDL_CloseJoystick(joystick);
        }
        devices.push_back(device);
    }
    SDL_free(ids);
    return devices;
}

static void mouse_objects(std::vector<InputObject> &objects)
{
    objects = {{"X-axis", GUID_XAxis, DIDFT_RELAXIS | (DWORD)DIDFT_MAKEINSTANCE(0), DIMOFS_X, 1, 0x30, DIMOFS_X},
               {"Y-axis", GUID_YAxis, DIDFT_RELAXIS | (DWORD)DIDFT_MAKEINSTANCE(1), DIMOFS_Y, 1, 0x31, DIMOFS_Y},
               {"Wheel", GUID_ZAxis, DIDFT_RELAXIS | (DWORD)DIDFT_MAKEINSTANCE(2), DIMOFS_Z, 1, 0x38, DIMOFS_Z}};
    for (DWORD i = 0; i < 8; ++i) {
        objects.push_back({"Button " + std::to_string(i), GUID_Button, DIDFT_PSHBUTTON | (DWORD)DIDFT_MAKEINSTANCE(3 + i), DIMOFS_BUTTON0 + i, 9,
                           (WORD)(i + 1), (int)(DIMOFS_BUTTON0 + i)});
    }
}

static void joystick_objects(std::vector<InputObject> &objects, SDL_Joystick *joystick, bool shakes)
{
    static const struct { const GUID *guid; const char *name; WORD usage; } axes[] = {
        {&GUID_XAxis, "X Axis", 0x30}, {&GUID_YAxis, "Y Axis", 0x31}, {&GUID_ZAxis, "Z Axis", 0x32}, {&GUID_RzAxis, "Z Rotation", 0x35},
        {&GUID_RxAxis, "X Rotation", 0x33}, {&GUID_RyAxis, "Y Rotation", 0x34}, {&GUID_Slider, "Slider", 0x36}, {&GUID_Slider, "Slider", 0x36}};
    static const DWORD places[] = {FIELD_OFFSET(DIJOYSTATE, lX), FIELD_OFFSET(DIJOYSTATE, lY), FIELD_OFFSET(DIJOYSTATE, lZ), FIELD_OFFSET(DIJOYSTATE, lRz),
                                   FIELD_OFFSET(DIJOYSTATE, lRx), FIELD_OFFSET(DIJOYSTATE, lRy), FIELD_OFFSET(DIJOYSTATE, rglSlider),
                                   FIELD_OFFSET(DIJOYSTATE, rglSlider) + (DWORD)sizeof(LONG)};
    for (int i = 0; i < std::min(SDL_GetNumJoystickAxes(joystick), 8); ++i)
        objects.push_back({axes[i].name, *axes[i].guid, (shakes && i < 2 ? DIDFT_FFACTUATOR : 0u) | DIDFT_ABSAXIS | (DWORD)DIDFT_MAKEINSTANCE(i), places[i], 1, axes[i].usage, i});
    for (int i = 0; i < std::min(SDL_GetNumJoystickHats(joystick), 4); ++i)
        objects.push_back({"Hat Switch", GUID_POV, DIDFT_POV | (DWORD)DIDFT_MAKEINSTANCE(i), (DWORD)(FIELD_OFFSET(DIJOYSTATE, rgdwPOV) + 4 * i), 1, 0x39, i});
    for (int i = 0; i < std::min(SDL_GetNumJoystickButtons(joystick), 128); ++i)
        objects.push_back({"Button " + std::to_string(i), GUID_Button, DIDFT_PSHBUTTON | (DWORD)DIDFT_MAKEINSTANCE(i),
                           (DWORD)(FIELD_OFFSET(DIJOYSTATE, rgbButtons) + i), 9, (WORD)(i + 1), i});
}

std::vector<InputObject> input_objects(const InputDescription &device, SDL_Joystick *joystick)
{
    std::vector<InputObject> objects;
    if (device.kind == InputKind::mouse) mouse_objects(objects);
    else if (device.kind == InputKind::joystick) joystick_objects(objects, joystick, device.shakes);
    else {
        for (int code = 1; code < 256; ++code) {
            char name[16];
            snprintf(name, sizeof name, "Key %d", code);
            objects.push_back({name, GUID_Key, (DWORD)(DIDFT_PSHBUTTON | (DWORD)DIDFT_MAKEINSTANCE(code)), (DWORD)code, 7, 0, code});
        }
    }
    return objects;
}
