/* DirectInput: buffered and immediate mouse and keyboard, and what a program may not do. */
#include <windows.h>
#include <dinput.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include <string>

extern "C" {
extern const char kit_program_name[] = "directinput_test";
void kit_mouse_move(POINT at);
void kit_mouse_button(UINT button, bool down);
void kit_key(WPARAM code, bool down, bool repeat);
void kit_key_at(WPARAM code, BYTE scan, bool down, bool repeat);
void kit_test_pad(const char *what);
}

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "line %d: %s\n", __LINE__, #condition); return 1; } } while (0)

/* A game puts the cursor back in the middle and reads how far it has gone from there. No movement may be lost, come late or count
 * twice, neither from a hand (SDL's events) nor from a test's --mouse. */
static int around_the_middle(HWND hwnd, IDirectInputDevice8A *mouse)
{
    const POINT steps[] = {{7, -3}, {1, 0}, {-20, 11}, {0, 4}};
    for (int by_hand = 0; by_hand < 2; ++by_hand) {
        for (POINT step : steps) {
            MSG message;
            POINT at;
            int moves = 0;
            DIMOUSESTATE2 state;
            SetCursorPos(160, 120);
            while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&message);
            CHECK(mouse->GetDeviceState(sizeof state, &state) == DI_OK && GetCursorPos(&at) && at.x == 160 && at.y == 120);
            SDL_Event event = {};
            event.motion.type = SDL_EVENT_MOUSE_MOTION, event.motion.windowID = SDL_GetWindowID(SDL_GetWindows(NULL)[0]);
            event.motion.x = (float)(160 + step.x), event.motion.y = (float)(120 + step.y);
            event.motion.xrel = (float)step.x, event.motion.yrel = (float)step.y;
            if (by_hand) SDL_PushEvent(&event);
            else kit_mouse_move({160 + step.x, 120 + step.y});
            while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
                if (message.message != WM_MOUSEMOVE) continue;
                ++moves;
                CHECK(message.hwnd == hwnd && (SHORT)LOWORD(message.lParam) == 160 + step.x && (SHORT)HIWORD(message.lParam) == 120 + step.y);
            }
            CHECK(moves == 1 && GetCursorPos(&at) && at.x == 160 + step.x && at.y == 120 + step.y);
            CHECK(mouse->GetDeviceState(sizeof state, &state) == DI_OK && state.lX == step.x && state.lY == step.y);
        }
    }
    return 0;
}

/* A file as the Force Editor writes it: a sine that pushes along Y and then X, with an envelope, and an effect of a maker's own. */
static std::string effect_file(void)
{
    const DWORD sine[] = {0x5453494c /* LIST */, 228, 0x74636665 /* efct */}, own[] = {0x5453494c, 144, 0x74636665};
    const DWORD numbers[14] = {56, DIEFF_POLAR | DIEFF_OBJECTOFFSETS, 100000, 0, 10000, DIEB_NOTRIGGER, INFINITE, 2, 0x20, 0x40, 0x80, 16, 0x100, 0}, bare[14] = {56, 0x12, 5};
    const DWORD data[] = {1, 0x61746164 /* data */, 8, DIJOFS_Y, DIJOFS_X, 0x61746164, 8, 18000, 0, 0x61746164, 20, 20, 10000, 0, 10000, 0, 0x61746164, 16, 8000, 0, 0, 20000};
    const GUID forces = {0x197e775c, 0x34ba, 0x11d3, {0xab, 0xd5, 0x00, 0xc0, 0x4f, 0x8e, 0xc6, 0x27}}, maker = {1, 2, 3, {4}};
    const DWORD one = 1;
    std::string file("RIFF\0\0\0\0FORC", 12);
    auto add = [&](const void *from, size_t size) { file.append((const char *)from, size); };
    char name[64] = "Shake";
    add(&forces, 16), add(sine, 12), add(name, 64), add(numbers, 56), add(&GUID_Sine, 16), add(data, sizeof data);
    strcpy(name, "Own");
    add(own, 12), add(name, 64), add(bare, 56), add(&maker, 16), add(&one, 4);
    return file;
}
static void put_file(const char *name, const std::string &all)
{
    FILE *file = fopen(name, "wb");
    if (file) fwrite(all.data(), 1, all.size(), file), fclose(file);
}
static std::string get_file(const char *name)
{
    char all[2000];
    FILE *file = fopen(name, "rb");
    const size_t size = file ? fread(all, 1, sizeof all, file) : 0;
    if (file) fclose(file);
    return std::string(all, size);
}
static int effect_files(IDirectInputDevice8A *shaker)
{
    struct Read { IDirectInputDevice8A *device; std::string names; bool good; IDirectInputEffect *made; BOOL more; HRESULT written; } read = {shaker, "", false, NULL, DIENUM_CONTINUE, 1};
    auto see = [](LPCDIFILEEFFECT found, LPVOID out) -> BOOL {
        Read &to = *(Read *)out;
        const DIEFFECT &e = *found->lpDiEffect;
        to.names += found->szFriendlyName;
        if (found->GuidEffect == GUID_Sine) {
            to.good = found->dwSize == sizeof *found && e.dwSize == sizeof e && e.dwDuration == 100000 && e.cAxes == 2 && e.rgdwAxes[0] == DIJOFS_Y && e.rglDirection[0] == 18000
                && e.lpEnvelope->dwAttackLevel == 10000 && ((const DIPERIODIC *)e.lpvTypeSpecificParams)->dwPeriod == 20000 && e.dwTriggerRepeatInterval == INFINITE;
            to.device->CreateEffect(found->GuidEffect, found->lpDiEffect, &to.made, NULL);
            to.written = to.device->WriteEffectToFile("written.ffe", 1, const_cast<LPDIFILEEFFECT>(found), DIFEF_DEFAULT);
        }
        return to.more;
    };
    const std::string whole = effect_file();
    put_file("effects.ffe", whole);
    CHECK(shaker->EnumEffectsInFile("effects.ffe", see, &read, DIFEF_MODIFYIFNEEDED) == DI_OK && read.good && read.names == "Shake" && read.made);
    CHECK(read.written == DI_OK && get_file("written.ffe") == whole.substr(0, 28 + 8 + 228)); /* byte for byte what was read */
    CHECK(read.made->Start(1, 0) == DI_OK && read.made->Stop() == DI_OK && read.made->Release() == 0);
    read.names = "";
    CHECK(shaker->EnumEffectsInFile("effects.ffe", see, &read, DIFEF_INCLUDENONSTANDARD) == DI_OK && read.names == "ShakeOwn" && read.made->Release() == 0);
    read.names = "", read.more = DIENUM_STOP;
    CHECK(shaker->EnumEffectsInFile("effects.ffe", see, &read, DIFEF_INCLUDENONSTANDARD) == DI_OK && read.names == "Shake" && read.made->Release() == 0);
    read.names = "";
    CHECK(FAILED(shaker->EnumEffectsInFile("no such file.ffe", see, &read, 0)) && shaker->EnumEffectsInFile("effects.ffe", NULL, NULL, 0) == DIERR_INVALIDPARAM);
    for (size_t size = 0; size < 264; ++size) { /* cut off anywhere but before the first effect */
        put_file("effects.ffe", whole.substr(0, size));
        CHECK(size >= 28 && size < 36 ? true : shaker->EnumEffectsInFile("effects.ffe", see, &read, 0) == DIERR_INVALIDPARAM);
    }
    CHECK(read.names == "");
    for (size_t at = 36; at < 264; ++at) { /* no wrong number may lead it out of the file: the sanitizers would see that */
        std::string wrong = whole;
        wrong[at] = (char)0xff;
        put_file("effects.ffe", wrong);
        read.made = NULL;
        shaker->EnumEffectsInFile("effects.ffe", [](LPCDIFILEEFFECT, LPVOID) -> BOOL { return DIENUM_CONTINUE; }, NULL, DIFEF_INCLUDENONSTANDARD | DIFEF_MODIFYIFNEEDED);
    }
    DeleteFileA("effects.ffe"), DeleteFileA("written.ffe");
    return 0;
}

int main(void)
{
    SDL_Init(SDL_INIT_VIDEO);
    WNDCLASSA type = {};
    type.lpfnWndProc = DefWindowProcA, type.lpszClassName = "input";
    RegisterClassA(&type);
    HWND hwnd = CreateWindowExA(0, "input", "input", WS_POPUP | WS_VISIBLE, 0, 0, 320, 240, NULL, NULL, NULL, NULL);
    CHECK(hwnd && GetFocus() == hwnd);

    IDirectInput8A *input = NULL;
    IDirectInputDevice8A *mouse = NULL, *keyboard = NULL;
    CHECK(DirectInput8Create(GetModuleHandleA(NULL), DIRECTINPUT_VERSION, IID_IDirectInput8A, (void **)&input, NULL) == DI_OK);
    CHECK(input->CreateDevice(GUID_SysMouse, &mouse, NULL) == DI_OK && input->CreateDevice(GUID_SysKeyboard, &keyboard, NULL) == DI_OK);

    CHECK(mouse->Acquire() == DIERR_INVALIDPARAM); /* no data format yet */
    CHECK(mouse->SetDataFormat(&c_dfDIMouse2) == DI_OK);
    CHECK(mouse->SetCooperativeLevel(hwnd, DISCL_EXCLUSIVE) == DIERR_INVALIDPARAM);
    CHECK(mouse->SetCooperativeLevel(hwnd, DISCL_EXCLUSIVE | DISCL_FOREGROUND) == DI_OK);
    DIPROPDWORD room = {{sizeof room, sizeof room.diph, 0, DIPH_DEVICE}, 4};
    DIDEVICEOBJECTDATA data[8];
    DWORD count = 8;
    CHECK(mouse->Acquire() == DI_OK && mouse->GetDeviceData(sizeof data[0], data, &count, 0) == DIERR_NOTBUFFERED);
    CHECK(mouse->SetProperty(DIPROP_BUFFERSIZE, &room.diph) == DIERR_ACQUIRED);
    mouse->Unacquire();
    CHECK(mouse->SetProperty(DIPROP_BUFFERSIZE, &room.diph) == DI_OK);
    room.dwData = 0;
    CHECK(mouse->GetProperty(DIPROP_BUFFERSIZE, &room.diph) == DI_OK && room.dwData == 4);
    CHECK(mouse->Acquire() == DI_OK && mouse->Acquire() == S_FALSE);

    kit_mouse_move((POINT){10, 20});
    kit_mouse_button(0, true);
    count = 8;
    CHECK(mouse->GetDeviceData(sizeof data[0], data, &count, DIGDD_PEEK) == DI_OK && count == 3);
    count = 1;
    CHECK(mouse->GetDeviceData(sizeof data[0], data, &count, 0) == DI_OK && count == 1 && data[0].dwOfs == DIMOFS_X && (LONG)data[0].dwData == 10);
    count = 8;
    CHECK(mouse->GetDeviceData(sizeof data[0], data, &count, 0) == DI_OK && count == 2);
    CHECK(data[0].dwOfs == DIMOFS_Y && data[0].dwData == 20 && data[1].dwOfs == DIMOFS_BUTTON0 && data[1].dwData & 0x80);
    CHECK(data[1].dwSequence > data[0].dwSequence);
    DIMOUSESTATE2 state;
    CHECK(mouse->GetDeviceState(sizeof state, &state) == DI_OK && state.lX == 10 && state.lY == 20 && state.rgbButtons[0] & 0x80);
    CHECK(mouse->GetDeviceState(sizeof state, &state) == DI_OK && !state.lX && state.rgbButtons[0] & 0x80); /* movement counts once */
    /* Raw input beside it: both read the movement. */
    RAWINPUTDEVICE raw = {1, 2, 0, NULL};
    MSG message;
    CHECK(RegisterRawInputDevices(&raw, 1, sizeof raw));
    kit_mouse_move((POINT){13, 20});
    RAWINPUT both;
    UINT size = sizeof both;
    CHECK(PeekMessageA(&message, NULL, WM_INPUT, WM_INPUT, PM_REMOVE) && GetRawInputData((HRAWINPUT)message.lParam, RID_INPUT, &both, &size, sizeof(RAWINPUTHEADER)) == 48);
    CHECK(both.data.mouse.lLastX == 3 && mouse->GetDeviceState(sizeof state, &state) == DI_OK && state.lX == 3);
    raw.dwFlags = RIDEV_REMOVE;
    CHECK(RegisterRawInputDevices(&raw, 1, sizeof raw));
    for (int i = 0; i < 6; ++i) kit_mouse_button(1, !(i & 1));
    count = 8;
    CHECK(mouse->GetDeviceData(sizeof data[0], data, &count, 0) == DI_BUFFEROVERFLOW && count == 4);

    mouse->Unacquire();
    CHECK(mouse->SetCooperativeLevel(hwnd, DISCL_NONEXCLUSIVE | DISCL_FOREGROUND) == DI_OK && mouse->Acquire() == DI_OK);
    if (around_the_middle(hwnd, mouse)) return 1;
    mouse->Unacquire();
    CHECK(mouse->SetCooperativeLevel(hwnd, DISCL_EXCLUSIVE | DISCL_FOREGROUND) == DI_OK && mouse->Acquire() == DI_OK);

    CHECK(keyboard->SetDataFormat(&c_dfDIKeyboard) == DI_OK && keyboard->Acquire() == DI_OK);
    kit_key(VK_LEFT, true, false);
    BYTE keys[256];
    CHECK(keyboard->GetDeviceState(sizeof keys, keys) == DI_OK && keys[DIK_LEFT] & 0x80 && !keys[DIK_RIGHT]);
    kit_key(VK_LEFT, false, false);
    CHECK(keyboard->GetDeviceState(sizeof keys, keys) == DI_OK && !keys[DIK_LEFT]); /* it was seen, so letting go counts at once */
    /* A tap that is over before the program looks is there for one look, and in the program's list as it happened. */
    kit_key(VK_RIGHT, true, false), kit_key(VK_RIGHT, false, false);
    CHECK(keyboard->GetDeviceState(sizeof keys, keys) == DI_OK && keys[DIK_RIGHT] & 0x80);
    CHECK(keyboard->GetDeviceState(sizeof keys, keys) == DI_OK && !keys[DIK_RIGHT]);
    CHECK((GetAsyncKeyState(VK_RIGHT) & 0xffff) == 0x8001 && !GetAsyncKeyState(VK_RIGHT));
    kit_key_at(VK_RETURN, DIK_NUMPADENTER, true, false);
    CHECK(keyboard->GetDeviceState(sizeof keys, keys) == DI_OK && keys[DIK_NUMPADENTER] & 0x80 && !keys[DIK_RETURN]);
    kit_key_at(VK_RETURN, DIK_NUMPADENTER, false, false);
    kit_key('A', true, false);
    CHECK((GetAsyncKeyState('A') & 0xffff) == 0x8001 && (GetAsyncKeyState('A') & 0xffff) == 0x8000);
    kit_key('A', false, false);
    CHECK(!GetAsyncKeyState('A') && GetKeyState('A') == 1); /* only GetKeyState knows of keys that are switched on */
    kit_key('B', true, false), kit_key('B', false, false);
    SDL_Delay(300);
    CHECK(GetAsyncKeyState('B') == 1); /* long ago */

    keyboard->Release(), mouse->Release(), input->Release();

    /* The older DirectInput: a controller found by listing, asked for its second interface, and read in the older format. */
    SDL_VirtualJoystickDesc pad;
    SDL_INIT_INTERFACE(&pad);
    pad.type = SDL_JOYSTICK_TYPE_GAMEPAD, pad.naxes = 2, pad.nbuttons = 4, pad.name = "Test pad";
    CHECK(SDL_InitSubSystem(SDL_INIT_JOYSTICK));
    SDL_JoystickID id = SDL_AttachVirtualJoystick(&pad);
    SDL_Joystick *held = SDL_OpenJoystick(id);
    CHECK(id && held);
    IDirectInputA *old = NULL;
    CHECK(DirectInputCreateA(GetModuleHandleA(NULL), 0x0800, &old, NULL) == DIERR_OLDDIRECTINPUTVERSION && !old);
    CHECK(DirectInputCreateA(GetModuleHandleA(NULL), 0x0500, &old, NULL) == DI_OK);
    DIDEVICEINSTANCEA found = {};
    auto keep = [](LPCDIDEVICEINSTANCEA device, LPVOID out) -> BOOL { return *(DIDEVICEINSTANCEA *)out = *device, DIENUM_STOP; };
    CHECK(old->EnumDevices(4 /* DIDEVTYPE_JOYSTICK */, keep, &found, DIEDFL_ATTACHEDONLY) == DI_OK && !strcmp(found.tszProductName, "Test pad"));
    CHECK((found.dwDevType & 0xff) == 4); /* not version 8's number for a gamepad */
    IDirectInputDeviceA *first = NULL;
    IDirectInputDevice2A *second = NULL;
    CHECK(old->CreateDevice(found.guidInstance, &first, NULL) == DI_OK && first->QueryInterface(IID_IDirectInputDevice2A, (void **)&second) == S_OK);
    first->Release();
    DIDEVICEINSTANCEA about = {};
    about.dwSize = 572; /* DirectInput 3 */
    about.wUsage = 0x1234;
    CHECK(second->GetDeviceInfo(&about) == DI_OK && about.dwSize == 572 && about.wUsage == 0x1234 && !strcmp(about.tszProductName, "Test pad"));
    CHECK(second->SetDataFormat(&c_dfDIJoystick) == DI_OK && second->SetCooperativeLevel(hwnd, DISCL_EXCLUSIVE | DISCL_BACKGROUND) == DI_OK);
    CHECK(second->Acquire() == DI_OK);
    SDL_SetJoystickVirtualAxis(held, 0, -32768);
    SDL_SetJoystickVirtualButton(held, 2, true);
    DIJOYSTATE sticks;
    CHECK(second->Poll() == DI_OK && second->GetDeviceState(sizeof sticks, &sticks) == DI_OK);
    CHECK(sticks.lX == 0 && sticks.lY > 32000 && sticks.lY < 33000 && sticks.rgbButtons[2] & 0x80 && !sticks.rgbButtons[1]);
    second->Release(), old->Release();
    SDL_CloseJoystick(held);
    SDL_DetachVirtualJoystick(id);

    /* Force feedback, on a controller whose triggers show how strongly each motor turns. */
    kit_test_pad("echo");
    struct Seen { DIDEVICEINSTANCEA device; int count; } seen = {};
    auto count_them = [](LPCDIDEVICEINSTANCEA device, LPVOID out) -> BOOL { return ((Seen *)out)->device = *device, ++((Seen *)out)->count, DIENUM_CONTINUE; };
    CHECK(DirectInput8Create(GetModuleHandleA(NULL), DIRECTINPUT_VERSION, IID_IDirectInput8A, (void **)&input, NULL) == DI_OK);
    CHECK(input->EnumDevices(DI8DEVCLASS_GAMECTRL, count_them, &seen, DIEDFL_FORCEFEEDBACK) == DI_OK && seen.count >= 1 && !strcmp(seen.device.tszProductName, "Test pad"));
    CHECK((seen.device.dwDevType & 0xffff) == (DI8DEVTYPE_GAMEPAD | DI8DEVTYPEGAMEPAD_STANDARD << 8));
    GUID same = {};
    CHECK(input->FindDevice(seen.device.guidProduct, NULL, &same) == DI_OK && same == seen.device.guidInstance);
    IDirectInputDevice8A *shaker = NULL;
    CHECK(input->CreateDevice(seen.device.guidInstance, &shaker, NULL) == DI_OK && shaker->SetDataFormat(&c_dfDIJoystick) == DI_OK);
    DIPROPSTRING name = {{sizeof name, sizeof name.diph, 0, DIPH_DEVICE}, {}};
    CHECK(shaker->GetProperty(DIPROP_PRODUCTNAME, &name.diph) == DI_OK && name.wsz[0] == 'T' && name.wsz[8] == 0);
    DIDEVCAPS caps = {};
    caps.dwSize = sizeof caps;
    CHECK(shaker->GetCapabilities(&caps) == DI_OK && caps.dwFlags & DIDC_FORCEFEEDBACK);
    int actuators = 0, kinds = 0;
    auto one_more = [](LPCDIDEVICEOBJECTINSTANCEA object, LPVOID out) -> BOOL { return *(int *)out += object->dwFlags & DIDOI_FFACTUATOR ? 1 : 100, DIENUM_CONTINUE; };
    CHECK(shaker->EnumObjects(one_more, &actuators, DIDFT_AXIS | DIDFT_FFACTUATOR) == DI_OK && actuators == 2);
    auto a_kind = [](LPCDIEFFECTINFOA, LPVOID out) -> BOOL { return ++*(int *)out, DIENUM_CONTINUE; };
    CHECK(shaker->EnumEffects(a_kind, &kinds, DIEFT_PERIODIC) == DI_OK && kinds == 5);

    DWORD axes[2] = {DIJOFS_X, DIJOFS_Y};
    LONG direction[2] = {1, 0};
    DICONSTANTFORCE push = {-5000};
    DIEFFECT effect = {};
    effect.dwSize = sizeof effect, effect.dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS, effect.dwDuration = INFINITE, effect.dwGain = DI_FFNOMINALMAX;
    effect.dwTriggerButton = DIEB_NOTRIGGER, effect.cAxes = 2, effect.rgdwAxes = axes, effect.rglDirection = direction;
    effect.cbTypeSpecificParams = sizeof push, effect.lpvTypeSpecificParams = &push;
    IDirectInputEffect *constant = NULL, *wave = NULL;
    CHECK(shaker->CreateEffect(GUID_ConstantForce, &effect, &constant, NULL) == DI_OK);
    CHECK(constant->Start(1, 0) == DIERR_NOTEXCLUSIVEACQUIRED);
    CHECK(shaker->SetCooperativeLevel(hwnd, DISCL_EXCLUSIVE | DISCL_BACKGROUND) == DI_OK && shaker->Acquire() == DI_OK);
    auto motors = [&](LONG &low, LONG &high) { return shaker->Poll() == DI_OK && shaker->GetDeviceState(sizeof sticks, &sticks) == DI_OK && (low = sticks.lRx, high = sticks.lRy, true); };
    LONG low, high;
    CHECK(constant->Start(1, 0) == DI_OK && motors(low, high) && abs(low - 32767) < 3 && high == 0); /* half strength, whichever way it pushes */
    DWORD status = 0;
    CHECK(constant->GetEffectStatus(&status) == DI_OK && status == DIEGES_PLAYING);
    push.lMagnitude = 10000;
    CHECK(constant->SetParameters(&effect, DIEP_TYPESPECIFICPARAMS) == DI_OK && motors(low, high) && low == 65535);
    DIPROPDWORD gain = {{sizeof gain, sizeof gain.diph, 0, DIPH_DEVICE}, 2500};
    CHECK(shaker->SetProperty(DIPROP_FFGAIN, &gain.diph) == DI_OK && motors(low, high) && abs(low - 16383) < 3);
    gain.dwData = 10000;
    CHECK(shaker->SetProperty(DIPROP_FFGAIN, &gain.diph) == DI_OK);
    CHECK(shaker->SendForceFeedbackCommand(DISFFC_PAUSE) == DI_OK && motors(low, high) && low == 0);
    CHECK(shaker->SendForceFeedbackCommand(DISFFC_CONTINUE) == DI_OK && motors(low, high) && low == 65535);

    DIPERIODIC fast = {8000, 0, 0, 20000};
    effect.dwDuration = 150000, effect.cbTypeSpecificParams = sizeof fast, effect.lpvTypeSpecificParams = &fast;
    CHECK(shaker->CreateEffect(GUID_Sine, &effect, &wave, NULL) == DI_OK && wave->Start(1, DIES_SOLO) == DI_OK);
    CHECK(motors(low, high) && low == 0 && abs(high - 52428) < 3); /* fast shaking is for the light motor, and the other one stopped */
    CHECK(constant->GetEffectStatus(&status) == DI_OK && status == 0);
    Sleep(200);
    CHECK(motors(low, high) && high == 0 && wave->GetEffectStatus(&status) == DI_OK && status == 0);

    LONG back_direction[2] = {};
    DWORD back_axes[2] = {};
    DIPERIODIC back_fast = {};
    DIEFFECT back = {};
    back.dwSize = sizeof back, back.cAxes = 1, back.rgdwAxes = back_axes, back.rglDirection = back_direction;
    CHECK(wave->GetParameters(&back, DIEP_AXES | DIEP_DIRECTION) == DIERR_MOREDATA && back.cAxes == 2);
    back.cbTypeSpecificParams = sizeof back_fast, back.lpvTypeSpecificParams = &back_fast;
    CHECK(wave->GetParameters(&back, DIEP_ALLPARAMS & ~DIEP_ENVELOPE) == DI_OK && back_axes[1] == DIJOFS_Y && back_direction[0] == 1 && back_fast.dwPeriod == 20000 && back.dwDuration == 150000);
    CHECK(constant->Start(1, 0) == DI_OK && shaker->Unacquire() == DI_OK && shaker->Acquire() == DI_OK && motors(low, high) && low == 0); /* letting go stops it */

    /* An effect that a button plays: once for each press, or again and again with a pause between while it is held. */
    IDirectInputEffect *tied = NULL;
    effect.dwDuration = 100000, effect.dwTriggerButton = DIJOFS_BUTTON(0), effect.dwTriggerRepeatInterval = INFINITE;
    CHECK(shaker->CreateEffect(GUID_Sine, &effect, &tied, NULL) == DI_OK && motors(low, high) && high == 0);
    kit_test_pad("a=1");
    CHECK(motors(low, high) && motors(low, high) && sticks.rgbButtons[0] & 0x80 && abs(high - 52428) < 3 && tied->GetEffectStatus(&status) == DI_OK && status == DIEGES_PLAYING);
    Sleep(150);
    CHECK(motors(low, high) && motors(low, high) && high == 0); /* still held, and over */
    kit_test_pad("a=0"), motors(low, high);
    effect.dwTriggerRepeatInterval = 100000;
    CHECK(tied->SetParameters(&effect, DIEP_TRIGGERREPEATINTERVAL) == DI_OK);
    kit_test_pad("a=1");
    int turns = 0, was = 0;
    for (DWORD start = GetTickCount(); GetTickCount() - start < 500; Sleep(5)) {
        CHECK(motors(low, high));
        turns += high && !was, was = high != 0;
    }
    CHECK(turns == 3); /* at 0, 200 and 400 milliseconds */
    kit_test_pad("a=0");
    CHECK(motors(low, high));
    Sleep(120);
    CHECK(motors(low, high) && motors(low, high) && high == 0 && tied->GetEffectStatus(&status) == DI_OK && status == 0);
    effect.dwDuration = INFINITE;
    CHECK(tied->SetParameters(&effect, DIEP_DURATION) == DI_OK);
    kit_test_pad("a=1");
    Sleep(50);
    CHECK(motors(low, high) && motors(low, high) && high > 0);
    kit_test_pad("a=0");
    CHECK(motors(low, high) && motors(low, high) && high == 0);
    tied->Release();
    if (effect_files(shaker)) return 1;

    shaker->Release();
    wave->Release(), constant->Release(); /* after their device */
    input->Release();
    kit_test_pad("out");
    DestroyWindow(hwnd);
    SDL_Quit();
    return 0;
}
