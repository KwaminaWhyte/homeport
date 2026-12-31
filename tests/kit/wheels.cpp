/* Steering wheels through DirectInput: which axis is which, pedals at rest, zones, forces and action mapping. SDL's virtual wheels
 * have no motors, so this program has haptic calls of its own under SDL's names, which write down what they are told. */
#include <windows.h>
#include <dinput.h>
#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <atomic>
#include <mutex>
#include <string>
#include <vector>

#include "../../kit/src/dinput/controller.h"
#include "../../kit/src/window/kit.h"

extern "C" const char kit_program_name[] = "wheels_test";

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "line %d: %s\n", __LINE__, #condition); return false; } } while (0)

/* A wheel's motors, made of numbers. */
struct Played { SDL_HapticEffect effect; bool used, running; };
static struct Motors {
    std::recursive_mutex lock;
    Played played[16];
    bool is_open;
    int center, axes = 1, updates;
    std::vector<int> levels; /* each new level of the steady push */
} motors;
static std::atomic<SDL_Joystick *> with_motors;
using Hold = std::lock_guard<std::recursive_mutex>;
static SDL_Haptic *const HAPTIC = (SDL_Haptic *)&motors;

/* Virtual wheels have no version either, and Logitech's wheels say with it which one they are. */
static std::atomic<Uint32> versioned, version;
extern "C" Uint16 SDLCALL SDL_GetJoystickProductVersionForID(SDL_JoystickID id) { return id && id == versioned ? (Uint16)version : 0; }

extern "C" {
bool SDLCALL SDL_IsJoystickHaptic(SDL_Joystick *joystick) { return with_motors && joystick == with_motors; }
SDL_Haptic *SDLCALL SDL_OpenHapticFromJoystick(SDL_Joystick *joystick) { return motors.is_open = SDL_IsJoystickHaptic(joystick), motors.center = 0, motors.is_open ? HAPTIC : NULL; }
void SDLCALL SDL_CloseHaptic(SDL_Haptic *) { motors.is_open = false; }
Uint32 SDLCALL SDL_GetHapticFeatures(SDL_Haptic *)
{
    return SDL_HAPTIC_CONSTANT | SDL_HAPTIC_SPRING | SDL_HAPTIC_DAMPER | SDL_HAPTIC_FRICTION | SDL_HAPTIC_AUTOCENTER | SDL_HAPTIC_GAIN; /* as SDL's driver for Logitech wheels */
}
int SDLCALL SDL_GetNumHapticAxes(SDL_Haptic *) { return motors.axes; }
bool SDLCALL SDL_SetHapticAutocenter(SDL_Haptic *, int strength) { return motors.center = strength, true; }
bool SDLCALL SDL_UpdateHapticEffect(SDL_Haptic *, SDL_HapticEffectID id, const SDL_HapticEffect *effect)
{
    Hold hold(motors.lock);
    if (id < 0 || !motors.played[id].used || motors.played[id].effect.type != effect->type) return false;
    motors.played[id].effect = *effect, ++motors.updates;
    if (effect->type == SDL_HAPTIC_CONSTANT) motors.levels.push_back(effect->constant.level);
    return true;
}
SDL_HapticEffectID SDLCALL SDL_CreateHapticEffect(SDL_Haptic *haptic, const SDL_HapticEffect *effect)
{
    Hold hold(motors.lock);
    for (int i = 0; i < 16; ++i) {
        if (motors.played[i].used) continue;
        motors.played[i] = {*effect, true, false};
        SDL_UpdateHapticEffect(haptic, i, effect);
        return i;
    }
    return -1;
}
bool SDLCALL SDL_RunHapticEffect(SDL_Haptic *, SDL_HapticEffectID id, Uint32 times) { Hold hold(motors.lock); return motors.played[id].running = times == 1; }
bool SDLCALL SDL_StopHapticEffect(SDL_Haptic *, SDL_HapticEffectID id) { Hold hold(motors.lock); return motors.played[id].running = false, true; }
void SDLCALL SDL_DestroyHapticEffect(SDL_Haptic *, SDL_HapticEffectID id) { Hold hold(motors.lock); motors.played[id] = {}; }
}

static bool playing(SDL_HapticEffectType type, SDL_HapticEffect *out = NULL)
{
    Hold hold(motors.lock);
    for (const Played &one : motors.played) {
        if (one.used && one.running && one.effect.type == type) return out ? *out = one.effect, true : true;
    }
    return false;
}
static double push(void) /* -1 to 1; 0 when nothing pushes */
{
    SDL_HapticEffect effect;
    return playing(SDL_HAPTIC_CONSTANT, &effect) ? effect.constant.level / 32767.0 : 0;
}
static bool close_to(double one, double other, double by = 0.001) { return fabs(one - other) <= by; }

static SDL_Joystick *attach(SDL_JoystickType type, int axes, Uint16 vendor, Uint16 product, SDL_JoystickID *id)
{
    SDL_VirtualJoystickDesc about;
    SDL_INIT_INTERFACE(&about);
    about.type = (Uint16)type, about.naxes = (Uint16)axes, about.nbuttons = 25, about.nhats = 1, about.name = "Test wheel", about.vendor_id = vendor, about.product_id = product;
    *id = SDL_AttachVirtualJoystick(&about);
    return SDL_OpenJoystick(*id);
}

/* The plan alone, for controllers nobody has here. */
static bool plans(void)
{
    KitAxisFacts facts = {0x046d, 0xc29b, SDL_JOYSTICK_TYPE_WHEEL, 4, 0, NULL};
    KitAxisPlan plan = kit_plan_axes(&facts);
    CHECK(plan.wheel && plan.named && plan.pedals == 3 && plan.source[KIT_AXIS_X] == 0 && plan.source[KIT_AXIS_SLIDER] == 1 && plan.source[KIT_AXIS_Y] == 2 && plan.source[KIT_AXIS_RZ] == 3);
    facts.product = 0xc298, facts.axes = 3;
    plan = kit_plan_axes(&facts);
    CHECK(plan.pedals == 2 && plan.source[KIT_AXIS_Y] == 1 && plan.source[KIT_AXIS_RZ] == 2 && plan.source[KIT_AXIS_SLIDER] == KIT_AXIS_NONE);
    /* The wheel's own names decide where the Mac's driver reads it: X, Y, Rz and a slider. */
    const uint32_t desktop[] = {0x10030, 0x10031, 0x10035, 0x10036}, simulation[] = {0x10030, 0x200bb, 0x200c4, 0x200c5};
    facts = {0x044f, 0xb66e, SDL_JOYSTICK_TYPE_WHEEL, 4, 4, desktop};
    plan = kit_plan_axes(&facts);
    CHECK(!plan.named && plan.source[KIT_AXIS_Y] == 1 && plan.source[KIT_AXIS_RZ] == 2 && plan.source[KIT_AXIS_SLIDER] == 3 && plan.source[KIT_AXIS_Z] == KIT_AXIS_NONE);
    facts.usage = simulation;
    plan = kit_plan_axes(&facts);
    CHECK(plan.source[KIT_AXIS_SLIDER] == 1 && plan.source[KIT_AXIS_Y] == 2 && plan.source[KIT_AXIS_RZ] == 3);
    /* A stick that twists has no Z. Without names the axes are taken in order. */
    facts.type = SDL_JOYSTICK_TYPE_FLIGHT_STICK, facts.usage = desktop;
    plan = kit_plan_axes(&facts);
    CHECK(!plan.wheel && !plan.pedals && plan.source[KIT_AXIS_RZ] == 2 && plan.source[KIT_AXIS_Z] == KIT_AXIS_NONE);
    facts.usages = 0;
    plan = kit_plan_axes(&facts);
    CHECK(plan.source[KIT_AXIS_Z] == 2 && plan.source[KIT_AXIS_RZ] == 3);
    /* A MOMO wheel has one axis for both pedals, and each by itself in bytes SDL does not read. */
    facts = {0x046d, 0xca03, SDL_JOYSTICK_TYPE_WHEEL, 2, 0, NULL};
    plan = kit_plan_axes(&facts);
    CHECK(plan.pedals == 2 && plan.source[KIT_AXIS_Y] == KIT_AXIS_GAS && plan.source[KIT_AXIS_RZ] == KIT_AXIS_BRAKE);
    facts = {0x1234, 0x5678, SDL_JOYSTICK_TYPE_WHEEL, 2, 0, NULL};
    CHECK(kit_plan_axes(&facts).pedals == 1);

    /* Which wheels SDL switches, and to what. */
    CHECK(kit_wheel_becomes(0x046d, 0xc294, 0x1350) == 0xc24f && kit_wheel_becomes(0x046d, 0xc294, 0x8900) == 0xc24f && kit_wheel_becomes(0x046d, 0xc294, 0x1238) == 0xc29b);
    CHECK(kit_wheel_becomes(0x046d, 0xc294, 0x1200) == 0xc299 && kit_wheel_becomes(0x046d, 0xc298, 0x1300) == 0xc29a && kit_wheel_becomes(0x046d, 0xc294, 0x1000) == 0xc298);
    CHECK(!kit_wheel_becomes(0x046d, 0xc24f, 0x8900) && !kit_wheel_becomes(0x046d, 0xc299, 0x1300) && !kit_wheel_becomes(0x046d, 0xc29a, 0x1238));
    CHECK(!kit_wheel_becomes(0x046d, 0xc294, 0x0100) && !kit_wheel_becomes(0x044f, 0xc294, 0x1350));
    return true;
}

static IDirectInput8A *input;
static HWND hwnd;
struct Found { DIDEVICEINSTANCEA device; int count; };

static bool find(Found *found, DWORD flags)
{
    *found = {};
    auto keep = [](LPCDIDEVICEINSTANCEA device, LPVOID out) -> BOOL { return ((Found *)out)->device = *device, ++((Found *)out)->count, DIENUM_CONTINUE; };
    return input->EnumDevices(DI8DEVTYPE_DRIVING, keep, found, flags) == DI_OK && found->count == 1;
}
static HRESULT set(IDirectInputDevice8A *device, REFGUID property, DWORD how, DWORD object, DWORD value)
{
    DIPROPDWORD number = {{sizeof number, sizeof number.diph, object, how}, value};
    return device->SetProperty(property, &number.diph);
}

static bool axes_and_pedals(void)
{
    SDL_JoystickID id;
    SDL_Joystick *held = attach(SDL_JOYSTICK_TYPE_WHEEL, 4, 0x046d, 0xc24f, &id);
    CHECK(held);
    Found found;
    CHECK(find(&found, DIEDFL_ATTACHEDONLY));
    CHECK((found.device.dwDevType & 0xffff) == (DI8DEVTYPE_DRIVING | 4 /* three pedals */ << 8) && !strcmp(found.device.tszProductName, "Test wheel"));
    CHECK(found.device.guidProduct.Data1 == 0xc24f046d && !memcmp(found.device.guidProduct.Data4 + 2, "PIDVID", 6));
    Found none;
    CHECK(!find(&none, DIEDFL_FORCEFEEDBACK) && !none.count);

    IDirectInputDevice8A *wheel = NULL;
    CHECK(input->CreateDevice(found.device.guidInstance, &wheel, NULL) == DI_OK && wheel->SetDataFormat(&c_dfDIJoystick2) == DI_OK);
    std::vector<std::string> names;
    auto name = [](LPCDIDEVICEOBJECTINSTANCEA object, LPVOID out) -> BOOL { return ((std::vector<std::string> *)out)->push_back(object->tszName), DIENUM_CONTINUE; };
    CHECK(wheel->EnumObjects(name, &names, DIDFT_AXIS) == DI_OK && names == std::vector<std::string>({"Wheel axis", "Accelerator", "Brake", "Clutch"}));
    DIDEVICEOBJECTINSTANCEA about = {};
    about.dwSize = sizeof about;
    CHECK(wheel->GetObjectInfo(&about, DIJOFS_RZ, DIPH_BYOFFSET) == DI_OK && about.guidType == GUID_RzAxis && about.wUsage == 0x35 && DIDFT_GETINSTANCE(about.dwType) == 5);

    CHECK(wheel->Acquire() == DI_OK);
    DIJOYSTATE2 state;
    auto look = [&] { return wheel->Poll() == DI_OK && wheel->GetDeviceState(sizeof state, &state) == DI_OK; };
    /* Nothing has come from the wheel yet: it is straight, and no pedal is pressed, not even half way. */
    CHECK(look() && abs(state.lX - 32767) <= 1 && state.lY == 65535 && state.lRz == 65535 && state.rglSlider[0] == 65535);
    CHECK(!state.lZ && !state.lRx && !state.rglSlider[1] && state.rgdwPOV[0] == (DWORD)-1);
    for (int i = 0; i < 4; ++i) SDL_SetJoystickVirtualAxis(held, i, -32768); /* what the Mac's driver has before the first report */
    CHECK(look() && abs(state.lX - 32767) <= 1 && state.lY == 65535);
    SDL_SetJoystickVirtualAxis(held, 0, 32767), SDL_SetJoystickVirtualAxis(held, 1, 32767), SDL_SetJoystickVirtualAxis(held, 2, -32768), SDL_SetJoystickVirtualAxis(held, 3, 0);
    SDL_SetJoystickVirtualButton(held, 24, true), SDL_SetJoystickVirtualHat(held, 0, SDL_HAT_RIGHTDOWN);
    CHECK(look() && state.lX == 65535 && state.lY == 0 && abs(state.lRz - 32767) <= 1 && state.rglSlider[0] == 65535 && state.rgbButtons[24] & 0x80 && state.rgdwPOV[0] == 13500);

    /* Zones: from the dead zone to the point of saturation the axis goes all the way, and each axis has its own. */
    DIPROPRANGE range = {{sizeof range, sizeof range.diph, DIJOFS_X, DIPH_BYOFFSET}, -1000, 1000};
    CHECK(wheel->SetProperty(DIPROP_RANGE, &range.diph) == DI_OK && set(wheel, DIPROP_DEADZONE, DIPH_BYOFFSET, DIJOFS_X, 2000) == DI_OK && set(wheel, DIPROP_SATURATION, DIPH_BYOFFSET, DIJOFS_X, 8000) == DI_OK);
    CHECK(set(wheel, DIPROP_DEADZONE, DIPH_BYOFFSET, DIJOFS_X, 10001) == DIERR_INVALIDPARAM);
    DIPROPDWORD zone = {{sizeof zone, sizeof zone.diph, DIJOFS_X, DIPH_BYOFFSET}, 0};
    CHECK(wheel->GetProperty(DIPROP_SATURATION, &zone.diph) == DI_OK && zone.dwData == 8000);
    zone.diph.dwObj = DIJOFS_Y;
    CHECK(wheel->GetProperty(DIPROP_DEADZONE, &zone.diph) == DI_OK && zone.dwData == 0);
    const struct { double turned; int seen; } turns[] = {{0.19, 0}, {-0.19, 0}, {0.5, 500}, {-0.5, -500}, {0.81, 1000}, {-0.81, -1000}, {1, 1000}, {0.35, 250}};
    for (auto turn : turns) {
        SDL_SetJoystickVirtualAxis(held, 0, (Sint16)(turn.turned * 32767));
        CHECK(look() && abs(state.lX - turn.seen) <= 1);
    }
    CHECK(look() && state.lY == 0); /* the pedals have kept theirs */
    wheel->Release();
    SDL_CloseJoystick(held);
    SDL_DetachVirtualJoystick(id);

    /* Two axes: one for both pedals, which rests in the middle. */
    held = attach(SDL_JOYSTICK_TYPE_WHEEL, 2, 0x1234, 0x5678, &id);
    CHECK(find(&found, 0) && (found.device.dwDevType & 0xffff) == (DI8DEVTYPE_DRIVING | 2 << 8));
    CHECK(input->CreateDevice(found.device.guidInstance, &wheel, NULL) == DI_OK && wheel->SetDataFormat(&c_dfDIJoystick2) == DI_OK && wheel->Acquire() == DI_OK);
    CHECK(look() && abs(state.lY - 32767) <= 1);
    wheel->Release();
    SDL_CloseJoystick(held);
    SDL_DetachVirtualJoystick(id);

    /* A wheel whose own pedals cannot be read, because the Mac does not list it: the axis for both will do. */
    held = attach(SDL_JOYSTICK_TYPE_WHEEL, 2, 0x046d, 0xca03, &id);
    CHECK(find(&found, 0) && input->CreateDevice(found.device.guidInstance, &wheel, NULL) == DI_OK && wheel->SetDataFormat(&c_dfDIJoystick2) == DI_OK && wheel->Acquire() == DI_OK);
    SDL_SetJoystickVirtualAxis(held, 1, -32768);
    CHECK(look() && state.lY == 0 && !state.lRz);
    wheel->Release();
    SDL_CloseJoystick(held);
    SDL_DetachVirtualJoystick(id);
    return true;
}

static DIEFFECT effect_of(DWORD *axes, LONG *direction, DWORD count, void *own, DWORD size)
{
    DIEFFECT effect = {};
    effect.dwSize = sizeof effect, effect.dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS, effect.dwDuration = INFINITE, effect.dwGain = DI_FFNOMINALMAX;
    effect.dwTriggerButton = DIEB_NOTRIGGER, effect.cAxes = count, effect.rgdwAxes = axes, effect.rglDirection = direction;
    effect.cbTypeSpecificParams = size, effect.lpvTypeSpecificParams = own;
    return effect;
}

static bool forces(void)
{
    SDL_JoystickID id;
    SDL_Joystick *held = attach(SDL_JOYSTICK_TYPE_WHEEL, 4, 0x046d, 0xc24f, &id);
    with_motors = held;
    Found found;
    CHECK(find(&found, DIEDFL_FORCEFEEDBACK) && !(found.device.guidFFDriver == GUID{}));
    IDirectInputDevice8A *wheel = NULL;
    CHECK(input->CreateDevice(found.device.guidInstance, &wheel, NULL) == DI_OK && wheel->SetDataFormat(&c_dfDIJoystick2) == DI_OK);
    int actuators = 0;
    auto one_more = [](LPCDIDEVICEOBJECTINSTANCEA object, LPVOID out) -> BOOL { return *(int *)out += object->guidType == GUID_XAxis ? 1 : 100, DIENUM_CONTINUE; };
    CHECK(wheel->EnumObjects(one_more, &actuators, DIDFT_AXIS | DIDFT_FFACTUATOR) == DI_OK && actuators == 1); /* the steering and nothing else */

    /* The spring of its own: there until the program does not want it. */
    DIPROPDWORD value = {{sizeof value, sizeof value.diph, 0, DIPH_DEVICE}, 9};
    CHECK(motors.is_open && motors.center > 0 && wheel->GetProperty(DIPROP_AUTOCENTER, &value.diph) == DI_OK && value.dwData == 1);
    CHECK(set(wheel, DIPROP_AUTOCENTER, DIPH_DEVICE, 0, 2) == DIERR_INVALIDPARAM && set(wheel, DIPROP_AUTOCENTER, DIPH_DEVICE, 0, 0) == DI_OK && motors.center == 0);
    CHECK(wheel->SetCooperativeLevel(hwnd, DISCL_EXCLUSIVE | DISCL_BACKGROUND) == DI_OK && wheel->Acquire() == DI_OK);

    /* An effect out of a file that was made for two axes, on a wheel that has one. */
    {
        DWORD both[2] = {DIJOFS_Y, DIJOFS_X};
        LONG way[2] = {4, -3}, east[2] = {9000, 0};
        DICONDITION sides[2] = {{1, 1, 1, 1, 1, 1}, {0, 7000, 7000, 10000, 10000, 0}};
        DIEFFECT first = effect_of(both, way, 2, sides, sizeof sides), second = effect_of(both, east, 2, sides, sizeof sides);
        second.dwFlags = DIEFF_POLAR | DIEFF_OBJECTOFFSETS;
        DIFILEEFFECT list[2] = {{sizeof list[0], GUID_Spring, &first, "first"}, {sizeof list[0], GUID_Spring, &second, "second"}};
        struct Got { DWORD axes, axis, size, how; LONG way, strength; };
        std::vector<Got> got;
        auto see = [](LPCDIFILEEFFECT found, LPVOID out) -> BOOL {
            const DIEFFECT &e = *found->lpDiEffect;
            ((std::vector<Got> *)out)->push_back({e.cAxes, e.rgdwAxes[0], e.cbTypeSpecificParams, e.dwFlags, e.rglDirection[0], ((const DICONDITION *)e.lpvTypeSpecificParams)->lPositiveCoefficient});
            return DIENUM_CONTINUE;
        };
        CHECK(wheel->WriteEffectToFile("wheel.ffe", 2, list, 0) == DI_OK && wheel->EnumEffectsInFile("wheel.ffe", see, &got, 0) == DI_OK && got.size() == 2);
        CHECK(got[0].axes == 2 && got[0].axis == DIJOFS_Y && got[0].size == 2 * sizeof(DICONDITION) && got[1].how == second.dwFlags); /* as it was made */
        got.clear();
        CHECK(wheel->EnumEffectsInFile("wheel.ffe", see, &got, DIFEF_MODIFYIFNEEDED) == DI_OK && got.size() == 2);
        CHECK(got[0].axes == 1 && got[0].axis == DIJOFS_X && got[0].size == sizeof(DICONDITION) && got[0].way == -3 && got[0].strength == 7000);
        CHECK(got[1].axes == 1 && got[1].axis == DIJOFS_X && got[1].how == (DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS) && got[1].way != 0);
        DeleteFileA("wheel.ffe");
    }

    /* A steady push, with one axis and with two, in every way to give a direction. */
    DWORD axes[2] = {DIJOFS_X, DIJOFS_Y}, swapped[2] = {DIJOFS_Y, DIJOFS_X}, status = 0;
    LONG straight[2] = {0, 0}, direction[2] = {3, 4};
    DICONSTANTFORCE steady = {-5000};
    DIEFFECT effect = effect_of(axes, straight, 1, &steady, sizeof steady);
    IDirectInputEffect *pushing = NULL, *other = NULL;
    CHECK(wheel->CreateEffect(GUID_ConstantForce, &effect, &pushing, NULL) == DI_OK && push() == 0);
    CHECK(pushing->Start(1, 0) == DI_OK && close_to(push(), -0.5) && pushing->GetEffectStatus(&status) == DI_OK && status == DIEGES_PLAYING);
    SDL_HapticEffect sent;
    CHECK(playing(SDL_HAPTIC_CONSTANT, &sent) && sent.constant.direction.type == SDL_HAPTIC_STEERING_AXIS && sent.constant.length == SDL_HAPTIC_INFINITY);
    steady.lMagnitude = 10000;
    CHECK(pushing->SetParameters(&effect, DIEP_TYPESPECIFICPARAMS) == DI_OK && close_to(push(), 1)); /* while it plays */
    effect.dwGain = 2500;
    CHECK(pushing->SetParameters(&effect, DIEP_GAIN) == DI_OK && close_to(push(), 0.25));
    CHECK(set(wheel, DIPROP_FFGAIN, DIPH_DEVICE, 0, 5000) == DI_OK && close_to(push(), 0.125));
    CHECK(wheel->SendForceFeedbackCommand(DISFFC_PAUSE) == DI_OK && push() == 0 && wheel->SendForceFeedbackCommand(DISFFC_CONTINUE) == DI_OK && close_to(push(), 0.125));
    CHECK(wheel->SendForceFeedbackCommand(DISFFC_SETACTUATORSOFF) == DI_OK && push() == 0 && wheel->SendForceFeedbackCommand(DISFFC_SETACTUATORSON) == DI_OK && close_to(push(), 0.125));
    CHECK(set(wheel, DIPROP_FFGAIN, DIPH_DEVICE, 0, 10000) == DI_OK && pushing->Stop() == DI_OK && push() == 0);
    pushing->Release();
    const struct { DWORD how, *axes; LONG direction[2]; double pushes; } ways[] = {
        {DIEFF_CARTESIAN, axes, {3, 4}, 0.6}, {DIEFF_CARTESIAN, axes, {-1, 0}, -1}, {DIEFF_CARTESIAN, swapped, {3, 4}, 0.8}, {DIEFF_CARTESIAN, axes, {0, 1}, 0},
        {DIEFF_POLAR, axes, {9000, 0}, 1}, {DIEFF_POLAR, axes, {27000, 0}, -1}, {DIEFF_POLAR, axes, {3000, 0}, 0.5}, {DIEFF_SPHERICAL, axes, {0, 0}, 1}, {DIEFF_SPHERICAL, axes, {12000, 0}, -0.5}};
    for (const auto &way : ways) {
        direction[0] = way.direction[0], direction[1] = way.direction[1];
        effect = effect_of(way.axes, direction, 2, &steady, sizeof steady);
        effect.dwFlags = way.how | DIEFF_OBJECTOFFSETS;
        CHECK(wheel->CreateEffect(GUID_ConstantForce, &effect, &pushing, NULL) == DI_OK && pushing->Start(1, 0) == DI_OK && close_to(push(), way.pushes));
        pushing->Release(); /* letting go of it ends it */
        CHECK(push() == 0);
    }

    /* The spring, damper and friction are the wheel's own, with the numbers in SDL's sizes. */
    DICONDITION spring[2] = {{1000, 10000, -5000, 10000, 5000, 2000}, {0, 0, 0, 0, 0, 0}};
    effect = effect_of(axes, straight, 2, spring, sizeof spring);
    CHECK(wheel->CreateEffect(GUID_Spring, &effect, &pushing, NULL) == DI_OK && pushing->Start(1, 0) == DI_OK && playing(SDL_HAPTIC_SPRING, &sent) && push() == 0);
    CHECK(sent.condition.center[0] == 3277 && sent.condition.right_coeff[0] == 32767 && sent.condition.left_coeff[0] == -16384 && sent.condition.right_sat[0] == 65535);
    CHECK(sent.condition.left_sat[0] == 32768 && sent.condition.deadband[0] == 13107 && sent.condition.length == SDL_HAPTIC_INFINITY);
    int updates = motors.updates;
    wheel->Poll(), wheel->Poll();
    CHECK(motors.updates == updates); /* the wheel hears only of changes */
    spring[0].lPositiveCoefficient = 5000;
    CHECK(pushing->SetParameters(&effect, DIEP_TYPESPECIFICPARAMS) == DI_OK && playing(SDL_HAPTIC_SPRING, &sent) && sent.condition.right_coeff[0] == 16384);
    CHECK(set(wheel, DIPROP_FFGAIN, DIPH_DEVICE, 0, 5000) == DI_OK && playing(SDL_HAPTIC_SPRING, &sent) && sent.condition.right_coeff[0] == 8192 && sent.condition.right_sat[0] == 32768);
    CHECK(set(wheel, DIPROP_FFGAIN, DIPH_DEVICE, 0, 10000) == DI_OK);
    DICONDITION slow = {0, 3000, 3000, 0, 0, 0}; /* no strength given */
    effect = effect_of(axes, straight, 1, &slow, sizeof slow);
    CHECK(wheel->CreateEffect(GUID_Damper, &effect, &other, NULL) == DI_OK && other->Start(1, 0) == DI_OK && playing(SDL_HAPTIC_DAMPER, &sent) && playing(SDL_HAPTIC_SPRING));
    CHECK(sent.condition.right_coeff[0] == 9830 && sent.condition.right_sat[0] == 65535);
    CHECK(pushing->Stop() == DI_OK && !playing(SDL_HAPTIC_SPRING) && playing(SDL_HAPTIC_DAMPER));
    other->Release(), pushing->Release();
    CHECK(!playing(SDL_HAPTIC_DAMPER));
    CHECK(wheel->CreateEffect(GUID_Friction, &effect, &other, NULL) == DI_OK && other->Start(1, 0) == DI_OK && playing(SDL_HAPTIC_FRICTION));
    CHECK(wheel->Unacquire() == DI_OK && !playing(SDL_HAPTIC_FRICTION) && other->Start(1, 0) == DIERR_NOTEXCLUSIVEACQUIRED);
    other->Release();
    wheel->Release();
    CHECK(!motors.is_open);
    SDL_CloseJoystick(held);
    SDL_DetachVirtualJoystick(id);
    with_motors = NULL;
    return true;
}

/* Pushes that change with time, while the program does nothing at all: nobody calls Poll here. */
static bool forces_in_time(void)
{
    SDL_JoystickID id;
    SDL_Joystick *held = attach(SDL_JOYSTICK_TYPE_WHEEL, 4, 0x046d, 0xc24f, &id);
    with_motors = held;
    Found found;
    IDirectInputDevice8A *wheel = NULL;
    CHECK(find(&found, DIEDFL_FORCEFEEDBACK) && input->CreateDevice(found.device.guidInstance, &wheel, NULL) == DI_OK && wheel->SetDataFormat(&c_dfDIJoystick2) == DI_OK);
    CHECK(wheel->SetCooperativeLevel(hwnd, DISCL_EXCLUSIVE | DISCL_BACKGROUND) == DI_OK && wheel->Acquire() == DI_OK);
    DWORD axis = DIJOFS_X, status = 1;
    LONG straight = 0;
    IDirectInputEffect *effect = NULL;
    auto run = [&](const GUID &kind, DIEFFECT about, DWORD ms) {
        if (wheel->CreateEffect(kind, &about, &effect, NULL) != DI_OK) return std::vector<int>();
        { Hold hold(motors.lock); motors.levels.clear(); }
        effect->Start(1, 0);
        SDL_Delay(ms);
        Hold hold(motors.lock);
        return motors.levels;
    };
    auto extremes = [](const std::vector<int> &levels, int *low, int *high) { *low = *high = levels.empty() ? 0 : levels[0]; for (int level : levels) *low = SDL_min(*low, level), *high = SDL_max(*high, level); };
    int low, high;

    DIPERIODIC wave = {6000, 2000, 0, 50000};
    std::vector<int> levels = run(GUID_Sine, effect_of(&axis, &straight, 1, &wave, sizeof wave), 200);
    extremes(levels, &low, &high);
    CHECK(levels.size() > 12 && high > 24000 && high <= 26215 && low < -11000 && low >= -13108); /* around its offset, as strong as it was told */
    CHECK(effect->Stop() == DI_OK && push() == 0);
    effect->Release();

    DIRAMPFORCE slope = {-10000, 10000};
    DIEFFECT about = effect_of(&axis, &straight, 1, &slope, sizeof slope);
    about.dwDuration = 200000;
    levels = run(GUID_RampForce, about, 400);
    for (size_t i = 1; i < levels.size(); ++i) CHECK(levels[i] >= levels[i - 1]);
    extremes(levels, &low, &high);
    CHECK(levels.size() > 12 && low < -29000 && high > 25000);
    CHECK(push() == 0 && effect->GetEffectStatus(&status) == DI_OK && status == 0); /* it has ended by itself */
    effect->Release();

    /* In after 100 ms, up from nothing, down again, and the sign stays. */
    DICONSTANTFORCE steady = {-8000};
    DIENVELOPE envelope = {sizeof envelope, 0, 100000, 0, 100000};
    about = effect_of(&axis, &straight, 1, &steady, sizeof steady);
    about.dwDuration = 200000, about.dwStartDelay = 100000, about.lpEnvelope = &envelope;
    levels = run(GUID_ConstantForce, about, 50);
    CHECK(levels.size() <= 1 && push() == 0 && effect->GetEffectStatus(&status) == DI_OK && status == DIEGES_PLAYING);
    SDL_Delay(400);
    { Hold hold(motors.lock); levels = motors.levels; }
    extremes(levels, &low, &high);
    CHECK(levels.size() > 12 && high == 0 && low < -22000 && low >= -26214 && push() == 0);
    effect->Release();

    /* The end of an effect waits for a pause. */
    about = effect_of(&axis, &straight, 1, &steady, sizeof steady);
    about.dwDuration = 100000;
    run(GUID_ConstantForce, about, 0);
    CHECK(close_to(push(), -0.8) && wheel->SendForceFeedbackCommand(DISFFC_PAUSE) == DI_OK && push() == 0);
    SDL_Delay(150);
    CHECK(effect->GetEffectStatus(&status) == DI_OK && status == DIEGES_PLAYING && wheel->SendForceFeedbackCommand(DISFFC_CONTINUE) == DI_OK && close_to(push(), -0.8));
    SDL_Delay(200);
    CHECK(push() == 0);

    /* A program that ends in the middle of a push does not leave the wheel pushing. */
    effect->Start(1, 0);
    CHECK(push() != 0 && kit_let_go_of_wheels);
    kit_let_go_of_wheels();
    CHECK(push() == 0 && !motors.is_open);
    effect->Release(), wheel->Release();
    SDL_CloseJoystick(held);
    SDL_DetachVirtualJoystick(id);
    with_motors = NULL;
    return true;
}

static bool action_mapping(void)
{
    SDL_JoystickID id;
    SDL_Joystick *held = attach(SDL_JOYSTICK_TYPE_WHEEL, 4, 0x046d, 0xc24f, &id);
    for (int i = 0; i < 4; ++i) SDL_SetJoystickVirtualAxis(held, i, 32767);
    enum { STEER = 100, GAS, BRAKE, BOTH, UP, DOWN, MENU, LOOK, KEY };
    DIACTIONA actions[] = {{STEER, DIAXIS_DRIVINGR_STEER, 0, {"Steer"}, {}, 0, 0}, {GAS, DIAXIS_DRIVINGR_ACCELERATE, 0, {"Gas"}, {}, 0, 0}, {BRAKE, DIAXIS_DRIVINGR_BRAKE, 0, {"Brake"}, {}, 0, 0},
                           {BOTH, DIAXIS_DRIVINGR_ACCEL_AND_BRAKE, 0, {"Both"}, {}, 0, 0}, {MENU, DIBUTTON_DRIVINGR_MENU, 0, {"Menu"}, {}, 0, 0}, {UP, DIBUTTON_DRIVINGR_SHIFTUP, 0, {"Up"}, {}, 0, 0},
                           {DOWN, DIBUTTON_DRIVINGR_SHIFTDOWN, 0, {"Down"}, {}, 0, 0}, {LOOK, DIHATSWITCH_DRIVINGR_GLANCE, 0, {"Look"}, {}, 0, 0}, {KEY, DIKEYBOARD_UP, 0, {"Gas key"}, {}, 0, 0}};
    DIACTIONFORMATA format = {};
    format.dwSize = sizeof format, format.dwActionSize = sizeof(DIACTIONA), format.dwNumActions = SDL_arraysize(actions), format.dwDataSize = sizeof(DWORD) * SDL_arraysize(actions);
    format.rgoAction = actions, format.dwGenre = DIVIRTUAL_DRIVING_RACE, format.dwBufferSize = 16, format.lAxisMin = -100, format.lAxisMax = 100;
    struct Listed { IDirectInputDevice8A *wheel, *keyboard; int count; DWORD last; } listed = {};
    auto list = [](LPCDIDEVICEINSTANCEA about, LPDIRECTINPUTDEVICE8A device, DWORD flags, DWORD left, LPVOID out) -> BOOL {
        auto to = (Listed *)out;
        ++to->count, to->last = left;
        if (!(flags & DIEDBS_MAPPEDPRI1)) return DIENUM_CONTINUE;
        if ((about->dwDevType & 0xff) == DI8DEVTYPE_DRIVING) device->AddRef(), to->wheel = device;
        if ((about->dwDevType & 0xff) == DI8DEVTYPE_KEYBOARD) device->AddRef(), to->keyboard = device;
        return DIENUM_CONTINUE;
    };
    CHECK(input->EnumDevicesBySemantics(NULL, &format, list, &listed, DIEDBSFL_ATTACHEDONLY) == DI_OK && listed.wheel && listed.keyboard && listed.last == 0);
    CHECK(actions[0].dwHow == DIAH_UNMAPPED); /* only looked at so far */
    IDirectInputDevice8A *wheel = listed.wheel;
    CHECK(wheel->BuildActionMap(&format, NULL, DIDBAM_DEFAULT) == DI_OK);
    for (DWORD i = 0; i < format.dwNumActions; ++i) CHECK((actions[i].dwHow == DIAH_HWDEFAULT) == (actions[i].uAppData != BOTH && actions[i].uAppData != KEY));
    CHECK(DIDFT_GETINSTANCE(actions[0].dwObjID) == 0 && DIDFT_GETINSTANCE(actions[1].dwObjID) == 1 && DIDFT_GETINSTANCE(actions[2].dwObjID) == 5);
    CHECK(DIDFT_GETINSTANCE(actions[5].dwObjID) == 0 && DIDFT_GETINSTANCE(actions[6].dwObjID) == 1 && DIDFT_GETINSTANCE(actions[4].dwObjID) == 2);
    CHECK(wheel->SetActionMap(&format, NULL, DIDSAM_DEFAULT) == DI_OK && wheel->SetCooperativeLevel(hwnd, DISCL_NONEXCLUSIVE | DISCL_BACKGROUND) == DI_OK && wheel->Acquire() == DI_OK);
    LONG state[SDL_arraysize(actions)];
    DIDEVICEOBJECTDATA events[16];
    DWORD count = 16;
    CHECK(wheel->GetDeviceData(sizeof events[0], events, &count, 0) == DI_OK);
    SDL_SetJoystickVirtualAxis(held, 0, -32768), SDL_SetJoystickVirtualButton(held, 1, true);
    count = 16;
    CHECK(wheel->Poll() == DI_OK && wheel->GetDeviceState(sizeof state, state) == DI_OK && state[0] == -100 && state[1] == 100 && state[6] & 0x80 && !state[5]);
    CHECK(wheel->GetDeviceData(sizeof events[0], events, &count, 0) == DI_OK && count == 2 && events[0].uAppData == STEER && events[0].dwOfs == 0 && events[1].uAppData == DOWN && events[1].dwOfs == 24);
    /* The keyboard takes what is left, and leaves the wheel's alone. */
    CHECK(listed.keyboard->BuildActionMap(&format, NULL, DIDBAM_PRESERVE) == DI_OK && actions[8].dwHow == DIAH_HWDEFAULT && actions[0].dwHow == DIAH_HWDEFAULT);
    CHECK(listed.keyboard->SetActionMap(&format, NULL, DIDSAM_DEFAULT) == DI_OK && listed.keyboard->Acquire() == DI_OK);
    wheel->Release(), listed.keyboard->Release();
    SDL_CloseJoystick(held);
    SDL_DetachVirtualJoystick(id);
    return true;
}

static bool late_wheel(void);

int main(void)
{
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK);
    WNDCLASSA type = {};
    type.lpfnWndProc = DefWindowProcA, type.lpszClassName = "wheels";
    RegisterClassA(&type);
    hwnd = CreateWindowExA(0, "wheels", "wheels", WS_POPUP | WS_VISIBLE, 0, 0, 320, 240, NULL, NULL, NULL, NULL);
    if (DirectInput8Create(GetModuleHandleA(NULL), DIRECTINPUT_VERSION, IID_IDirectInput8A, (void **)&input, NULL) != DI_OK) return 1;
    bool good = plans() && axes_and_pedals() && forces() && forces_in_time() && action_mapping() && late_wheel();
    input->Release();
    DestroyWindow(hwnd);
    SDL_Quit();
    return !good;
}

/* A wheel that SDL has told to be its real self is gone for a moment. Listing the controllers waits for it. */
static bool late_wheel(void)
{
    static SDL_JoystickID old_id, new_id;
    static SDL_Joystick *old_wheel, *new_wheel;
    old_wheel = attach(SDL_JOYSTICK_TYPE_WHEEL, 4, 0x046d, 0xc294, &old_id);
    version = 0x8900, versioned = old_id;
    auto become = [](void *) -> int {
        SDL_Delay(200);
        SDL_CloseJoystick(old_wheel), SDL_DetachVirtualJoystick(old_id);
        SDL_Delay(200);
        return new_wheel = attach(SDL_JOYSTICK_TYPE_WHEEL, 4, 0x046d, 0xc24f, &new_id), 0;
    };
    SDL_Thread *change = SDL_CreateThread(become, "change", NULL);
    Found found;
    bool there = find(&found, 0);
    SDL_WaitThread(change, NULL);
    CHECK(there && found.device.guidProduct.Data1 == 0xc24f046d);
    SDL_CloseJoystick(new_wheel);
    SDL_DetachVirtualJoystick(new_id);
    return true;
}
