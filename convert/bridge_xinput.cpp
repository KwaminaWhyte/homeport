// XInput. Every version has the same functions with the same numbers, and the last two only by number.
#include "bridge.h"

#include <xinput.h>

SAME_LAYOUT(XINPUT_STATE, 16);
SAME_LAYOUT(XINPUT_VIBRATION, 4);
SAME_LAYOUT(XINPUT_CAPABILITIES, 20);
SAME_LAYOUT(XINPUT_BATTERY_INFORMATION, 2);
SAME_LAYOUT(XINPUT_KEYSTROKE, 8);

static void bridge_XInputGetKeystroke(Cpu *c) { finish(c, XInputGetKeystroke(argument(c, 0), argument(c, 1), pointer<XINPUT_KEYSTROKE>(argument(c, 2))), 3); }
static void bridge_XInputWaitForGuideButton(Cpu *c) { finish(c, ERROR_DEVICE_NOT_CONNECTED, 3); }
static void bridge_XInputPowerOffController(Cpu *c) { finish(c, ERROR_SUCCESS, 1); }

#define NUMBERED(version) \
    {"XINPUT1_" version "#2", automatic<XInputGetState>}, {"XINPUT1_" version "#3", automatic<XInputSetState>}, \
    {"XINPUT1_" version "#4", automatic<XInputGetCapabilities>}, {"XINPUT1_" version "#5", automatic<XInputEnable>}, \
    {"XINPUT1_" version "#7", automatic<XInputGetBatteryInformation>}, {"XINPUT1_" version "#8", bridge_XInputGetKeystroke}, \
    {"XINPUT1_" version "#100", automatic<XInputGetState>}, {"XINPUT1_" version "#101", bridge_XInputWaitForGuideButton}, \
    {"XINPUT1_" version "#103", bridge_XInputPowerOffController}

BRIDGE_TABLE(guest_bridge_xinput) {
    CALL(XInputGetState), CALL(XInputSetState), CALL(XInputGetCapabilities), CALL(XInputEnable), CALL(XInputGetBatteryInformation), OWN(XInputGetKeystroke),
    CALL(XInputGetDSoundAudioDeviceGuids), CALL(XInputGetAudioDeviceIds), NUMBERED("1"), NUMBERED("2"), NUMBERED("3"), NUMBERED("4"), {nullptr, nullptr},
};
