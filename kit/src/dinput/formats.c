/* The ready-made data formats a program would link from dinput8.lib. */
#include <dinput.h>

#define AXIS(guid, place) {guid, place, DIDFT_OPTIONAL | DIDFT_AXIS | DIDFT_ANYINSTANCE, 0}
#define BUTTON(place) {NULL, place, DIDFT_OPTIONAL | DIDFT_BUTTON | DIDFT_ANYINSTANCE, 0}
#define BUTTONS4(place) BUTTON(place), BUTTON((place) + 1), BUTTON((place) + 2), BUTTON((place) + 3)
#define BUTTONS16(place) BUTTONS4(place), BUTTONS4((place) + 4), BUTTONS4((place) + 8), BUTTONS4((place) + 12)
#define BUTTONS64(place) BUTTONS16(place), BUTTONS16((place) + 16), BUTTONS16((place) + 32), BUTTONS16((place) + 48)
#define HAT(place) {&GUID_POV, place, DIDFT_OPTIONAL | DIDFT_POV | DIDFT_ANYINSTANCE, 0}
#define MOUSE_AXES AXIS(&GUID_XAxis, DIMOFS_X), AXIS(&GUID_YAxis, DIMOFS_Y), AXIS(&GUID_ZAxis, DIMOFS_Z)
#define STICK_AXES(x) AXIS(&GUID_XAxis, x), AXIS(&GUID_YAxis, (x) + 4), AXIS(&GUID_ZAxis, (x) + 8), AXIS(&GUID_RxAxis, (x) + 12), \
    AXIS(&GUID_RyAxis, (x) + 16), AXIS(&GUID_RzAxis, (x) + 20), AXIS(&GUID_Slider, (x) + 24), AXIS(&GUID_Slider, (x) + 28)
#define HATS(place) HAT(place), HAT((place) + 4), HAT((place) + 8), HAT((place) + 12)

#define KEY(code) {&GUID_Key, code, DIDFT_OPTIONAL | DIDFT_BUTTON | DIDFT_MAKEINSTANCE(code), 0}
#define KEYS4(code) KEY(code), KEY((code) + 1), KEY((code) + 2), KEY((code) + 3)
#define KEYS16(code) KEYS4(code), KEYS4((code) + 4), KEYS4((code) + 8), KEYS4((code) + 12)
#define KEYS64(code) KEYS16(code), KEYS16((code) + 16), KEYS16((code) + 32), KEYS16((code) + 48)

static DIOBJECTDATAFORMAT mouse[] = {MOUSE_AXES, BUTTONS4(DIMOFS_BUTTON0)};
static DIOBJECTDATAFORMAT mouse2[] = {MOUSE_AXES, BUTTONS4(DIMOFS_BUTTON0), BUTTONS4(DIMOFS_BUTTON4)};
static DIOBJECTDATAFORMAT keyboard[] = {KEYS64(0), KEYS64(64), KEYS64(128), KEYS64(192)};
static DIOBJECTDATAFORMAT joystick[] = {STICK_AXES(0), HATS(32), BUTTONS16(48), BUTTONS16(64)};
static DIOBJECTDATAFORMAT joystick2[] = {STICK_AXES(0), HATS(32), BUTTONS64(48), BUTTONS64(112)};

#define FORMAT(flags, size, objects) {sizeof(DIDATAFORMAT), sizeof(DIOBJECTDATAFORMAT), flags, size, sizeof(objects) / sizeof((objects)[0]), objects}
const DIDATAFORMAT c_dfDIMouse = FORMAT(DIDF_RELAXIS, sizeof(DIMOUSESTATE), mouse);
const DIDATAFORMAT c_dfDIMouse2 = FORMAT(DIDF_RELAXIS, sizeof(DIMOUSESTATE2), mouse2);
const DIDATAFORMAT c_dfDIKeyboard = FORMAT(DIDF_RELAXIS, 256, keyboard);
const DIDATAFORMAT c_dfDIJoystick = FORMAT(DIDF_ABSAXIS, sizeof(DIJOYSTATE), joystick);
const DIDATAFORMAT c_dfDIJoystick2 = FORMAT(DIDF_ABSAXIS, sizeof(DIJOYSTATE2), joystick2);
