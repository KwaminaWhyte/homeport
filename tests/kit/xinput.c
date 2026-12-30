/* XInput with a controller made of numbers: its buttons, sticks, motors and keys, and that it comes and goes. */
#include <xinput.h>
#include <SDL3/SDL.h>
#include <stdio.h>

#include "../../kit/src/window/kit.h"

const char kit_program_name[] = "xinput_test";

#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main(void)
{
    XINPUT_STATE state = {0};
    XINPUT_CAPABILITIES about;
    XINPUT_KEYSTROKE key;
    XINPUT_BATTERY_INFORMATION battery;
    SDL_Init(SDL_INIT_VIDEO);
    /* Real controllers may be here too, so the test pad has the first free place. */
    DWORD me = 0;
    while (me < 4 && XInputGetState(me, &state) == ERROR_SUCCESS) ++me;
    CHECK(me < 4 && XInputGetState(me, &state) == ERROR_DEVICE_NOT_CONNECTED && XInputGetState(4, &state) == ERROR_BAD_ARGUMENTS);
    kit_test_pad("in");
    CHECK(XInputGetState(me, &state) == ERROR_SUCCESS && !state.Gamepad.wButtons && !state.Gamepad.bLeftTrigger && !state.Gamepad.sThumbLX);
    DWORD before = state.dwPacketNumber;
    CHECK(XInputGetState(me, &state) == ERROR_SUCCESS && state.dwPacketNumber == before);

    kit_test_pad("a=1"), kit_test_pad("dpup=1"), kit_test_pad("leftshoulder=1"), kit_test_pad("leftx=-32768"), kit_test_pad("lefty=-32768"), kit_test_pad("righttrigger=32767");
    CHECK(XInputGetState(me, &state) == ERROR_SUCCESS && state.dwPacketNumber != before);
    CHECK(state.Gamepad.wButtons == (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_LEFT_SHOULDER));
    CHECK(state.Gamepad.sThumbLX == -32768 && state.Gamepad.sThumbLY == 32767 && state.Gamepad.bRightTrigger == 255 && !state.Gamepad.bLeftTrigger); /* up is positive */
    CHECK(XInputGetCapabilities(me, XINPUT_FLAG_GAMEPAD, &about) == ERROR_SUCCESS && about.Type == XINPUT_DEVTYPE_GAMEPAD && about.SubType == XINPUT_DEVSUBTYPE_GAMEPAD);
    CHECK(about.Vibration.wLeftMotorSpeed && XInputGetBatteryInformation(me, BATTERY_DEVTYPE_GAMEPAD, &battery) == ERROR_SUCCESS);

    int downs = 0, ups = 0;
    while (XInputGetKeystroke(me, 0, &key) == ERROR_SUCCESS) downs += key.Flags == XINPUT_KEYSTROKE_KEYDOWN && key.UserIndex == me;
    CHECK(downs == 6);
    kit_test_pad("a=0");
    CHECK(XInputGetKeystroke(XUSER_INDEX_ANY, 0, &key) == ERROR_SUCCESS && key.VirtualKey == VK_PAD_A && key.Flags == XINPUT_KEYSTROKE_KEYUP);
    while (XInputGetKeystroke(me, 0, &key) == ERROR_SUCCESS) ++ups;
    CHECK(ups == 0);

    kit_test_pad("echo");
    XINPUT_VIBRATION shake = {65535, 32768};
    CHECK(XInputSetState(me, &shake) == ERROR_SUCCESS && XInputGetState(me, &state) == ERROR_SUCCESS);
    CHECK(state.Gamepad.bLeftTrigger == 255 && state.Gamepad.bRightTrigger >= 127 && state.Gamepad.bRightTrigger <= 128);
    XInputEnable(FALSE);
    CHECK(XInputGetState(me, &state) == ERROR_SUCCESS && !state.Gamepad.wButtons && !state.Gamepad.bLeftTrigger);
    XInputEnable(TRUE);
    CHECK(XInputGetState(me, &state) == ERROR_SUCCESS && state.Gamepad.wButtons && state.Gamepad.bLeftTrigger == 255);
    shake = (XINPUT_VIBRATION){0, 0};
    CHECK(XInputSetState(me, &shake) == ERROR_SUCCESS && XInputGetState(me, &state) == ERROR_SUCCESS && !state.Gamepad.bLeftTrigger);

    kit_test_pad("out");
    CHECK(XInputGetState(me, &state) == ERROR_DEVICE_NOT_CONNECTED && XInputSetState(me, &shake) == ERROR_DEVICE_NOT_CONNECTED);
    kit_test_pad("in");
    CHECK(XInputGetState(me, &state) == ERROR_SUCCESS && !state.Gamepad.wButtons);
    SDL_Quit();
    return 0;
}
