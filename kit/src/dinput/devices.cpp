/* The devices DirectInput lists: the system mouse and keyboard, and the joysticks SDL finds. */
#include "device.h"

#include <algorithm>
#include <stdio.h>

std::vector<InputDescription> input_devices(void)
{
    std::vector<InputDescription> devices = {
        {InputKind::mouse, GUID_SysMouse, GUID_SysMouse, "Mouse", DI8DEVTYPE_MOUSE | DI8DEVTYPEMOUSE_UNKNOWN << 8, 1, 2, 0, false, 0, 0},
        {InputKind::keyboard, GUID_SysKeyboard, GUID_SysKeyboard, "Keyboard", DI8DEVTYPE_KEYBOARD | DI8DEVTYPEKEYBOARD_PCENH << 8, 1, 6, 0, false, 0, 0}};
    SDL_JoystickID ids[KIT_CONTROLLERS];
    kit_controllers(ids);
    for (int i = 0; i < KIT_CONTROLLERS; ++i) {
        if (!ids[i]) continue;
        const char *name = SDL_GetJoystickNameForID(ids[i]);
        SDL_GUID made = SDL_GetJoystickGUIDForID(ids[i]);
        InputDescription device = {InputKind::joystick, {}, {}, name ? name : "Controller", 0, 1, 4, ids[i], false, i, 0};
        /* A product's number is its USB maker and model, then "PIDVID", as Windows makes it. */
        device.product = {(DWORD)SDL_GetJoystickVendorForID(ids[i]) | (DWORD)SDL_GetJoystickProductForID(ids[i]) << 16, 0, 0, {0, 0, 'P', 'I', 'D', 'V', 'I', 'D'}};
        memcpy(&device.instance, &made, sizeof device.instance);
        device.instance.Data4[7] = (BYTE)(device.instance.Data4[7] + i); /* two of the same model */
        switch (SDL_GetJoystickTypeForID(ids[i])) {
        case SDL_JOYSTICK_TYPE_GAMEPAD: device.type = DI8DEVTYPE_GAMEPAD | DI8DEVTYPEGAMEPAD_STANDARD << 8, device.usage = 5; break;
        case SDL_JOYSTICK_TYPE_FLIGHT_STICK: device.type = DI8DEVTYPE_FLIGHT | 2 /* DI8DEVTYPEFLIGHT_STICK */ << 8; break;
        default: device.type = DI8DEVTYPE_JOYSTICK | DI8DEVTYPEJOYSTICK_STANDARD << 8;
        }
        KitController controller;
        if (kit_controller_open(&controller, ids[i])) {
            enum { COMBINED_PEDALS = 2, DUAL_PEDALS, THREE_PEDALS }; /* DI8DEVTYPEDRIVING_ */
            if (controller.plan.wheel) device.type = DI8DEVTYPE_DRIVING | (DWORD)std::clamp(controller.plan.pedals + 1, (int)COMBINED_PEDALS, (int)THREE_PEDALS) << 8;
            device.shakes = SDL_GetBooleanProperty(SDL_GetJoystickProperties(controller.joystick), SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN, false)
                || SDL_IsJoystickHaptic(controller.joystick);
            kit_controller_close(&controller);
        }
        device.type |= DIDEVTYPE_HID;
        devices.push_back(device);
    }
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

static void joystick_objects(std::vector<InputObject> &objects, const InputDescription &device, const KitController &controller)
{
    static const struct { const GUID *guid; const char *name, *on_wheel; WORD usage; } axes[KIT_AXES] = {
        {&GUID_XAxis, "X Axis", "Wheel axis", 0x30}, {&GUID_YAxis, "Y Axis", "Accelerator", 0x31}, {&GUID_ZAxis, "Z Axis", NULL, 0x32},
        {&GUID_RxAxis, "X Rotation", NULL, 0x33}, {&GUID_RyAxis, "Y Rotation", NULL, 0x34}, {&GUID_RzAxis, "Z Rotation", "Brake", 0x35},
        {&GUID_Slider, "Slider", "Clutch", 0x36}, {&GUID_Slider, "Slider", NULL, 0x36}};
    const KitAxisPlan &plan = controller.plan;
    /* A wheel's axes have the same numbers on every model. Other controllers' axes are counted in SDL's order. */
    std::vector<int> order;
    for (int i = 0; i < KIT_AXES; ++i) {
        if (plan.source[i] != KIT_AXIS_NONE) order.push_back(i);
    }
    if (!plan.wheel) std::sort(order.begin(), order.end(), [&](int one, int other) { return plan.source[one] < plan.source[other]; });
    for (size_t i = 0; i < order.size(); ++i) {
        int axis = order[i], motors = device.pushes ? device.pushes : 2;
        const char *name = plan.named && axes[axis].on_wheel ? axes[axis].on_wheel : axes[axis].name;
        objects.push_back({name, *axes[axis].guid, (device.shakes && (plan.wheel ? axis : (int)i) < motors ? DIDFT_FFACTUATOR : 0u) | DIDFT_ABSAXIS
                           | (DWORD)DIDFT_MAKEINSTANCE(plan.wheel ? axis : (int)i), (DWORD)(FIELD_OFFSET(DIJOYSTATE, lX) + 4 * axis), 1, axes[axis].usage, axis});
    }
    for (int i = 0; i < std::min(SDL_GetNumJoystickHats(controller.joystick), 4); ++i)
        objects.push_back({"Hat Switch", GUID_POV, DIDFT_POV | (DWORD)DIDFT_MAKEINSTANCE(i), (DWORD)(FIELD_OFFSET(DIJOYSTATE, rgdwPOV) + 4 * i), 1, 0x39, i});
    for (int i = 0; i < std::min(SDL_GetNumJoystickButtons(controller.joystick), 128); ++i)
        objects.push_back({"Button " + std::to_string(i), GUID_Button, DIDFT_PSHBUTTON | (DWORD)DIDFT_MAKEINSTANCE(i),
                           (DWORD)(FIELD_OFFSET(DIJOYSTATE, rgbButtons) + i), 9, (WORD)(i + 1), i});
}

std::vector<InputObject> input_objects(const InputDescription &device, const KitController &controller)
{
    std::vector<InputObject> objects;
    if (device.kind == InputKind::mouse) mouse_objects(objects);
    else if (device.kind == InputKind::joystick) joystick_objects(objects, device, controller);
    else {
        for (int code = 1; code < 256; ++code) {
            char name[16];
            snprintf(name, sizeof name, "Key %d", code);
            objects.push_back({name, GUID_Key, (DWORD)(DIDFT_PSHBUTTON | (DWORD)DIDFT_MAKEINSTANCE(code)), (DWORD)code, 7, 0, code});
        }
    }
    return objects;
}
