/* Controllers as Windows numbers and names them, for DirectInput and the old joystick calls. SDL 3.4 already does most of the work
 * for Logitech's older wheels (its HIDAPI driver lg4ff, on by default): it switches a G25, G27, G29, Driving Force GT or Pro to
 * its own mode, asks for 900 degrees, and reads each pedal by itself. What is left is which of SDL's axes is which on Windows,
 * a pedal at rest before the wheel has sent anything, and the second in which a switched wheel is gone. */
#include "controller.h"
#include "old_pedals.h"
#include "wheel_hid.h"

#include <algorithm>
#include <map>
#include <set>
#include <vector>

enum : uint16_t { LOGITECH = 0x046d, DRIVING_FORCE = 0xc294, DRIVING_FORCE_PRO = 0xc298, G25 = 0xc299, DRIVING_FORCE_GT = 0xc29a, G27 = 0xc29b, G29 = 0xc24f };
enum : uint32_t { DESKTOP = 1u << 16, SIMULATION = 2u << 16 };

static const OldPedals *old_pedals_of(uint16_t vendor, uint16_t product)
{
    for (const OldPedals &pedals : old_pedals) {
        if (vendor == LOGITECH && product == pedals.product) return &pedals;
    }
    return NULL;
}

/* Where Windows puts an axis with this usage. Gas, brake and clutch go where Logitech's Windows driver has them. */
static int axis_of_usage(uint32_t usage)
{
    if (usage >= (DESKTOP | 0x30) && usage <= (DESKTOP | 0x35)) return KIT_AXIS_X + (int)(usage - (DESKTOP | 0x30));
    if (usage == (SIMULATION | 0xc4)) return KIT_AXIS_Y; /* accelerator */
    if (usage == (SIMULATION | 0xc5) || usage == (SIMULATION | 0xba)) return KIT_AXIS_RZ; /* brake, rudder */
    return KIT_AXIS_SLIDER; /* slider, dial, wheel, throttle */
}

static void place(KitAxisPlan &plan, int source, int axis)
{
    for (int other : {axis, (int)KIT_AXIS_SLIDER, (int)KIT_AXIS_SLIDER2, (int)KIT_AXIS_Z, (int)KIT_AXIS_RX, (int)KIT_AXIS_RY}) {
        if (plan.source[other] == KIT_AXIS_NONE) return (void)(plan.source[other] = source);
    }
}

KitAxisPlan kit_plan_axes(const KitAxisFacts *facts)
{
    KitAxisPlan plan = {};
    std::fill(plan.source, plan.source + KIT_AXES, (int)KIT_AXIS_NONE);
    const OldPedals *old = old_pedals_of(facts->vendor, facts->product);
    plan.wheel = old || facts->type == SDL_JOYSTICK_TYPE_WHEEL;
    /* SDL's lg4ff driver numbers the steering first, then clutch, gas and brake, or gas and brake when there is no clutch. */
    static const int three_pedals[] = {KIT_AXIS_X, KIT_AXIS_SLIDER, KIT_AXIS_Y, KIT_AXIS_RZ}, two_pedals[] = {KIT_AXIS_X, KIT_AXIS_Y, KIT_AXIS_RZ};
    /* A wheel that nothing is known of has gas, brake and clutch in this order most often. */
    static const int wheel[] = {KIT_AXIS_X, KIT_AXIS_Y, KIT_AXIS_RZ, KIT_AXIS_SLIDER, KIT_AXIS_Z, KIT_AXIS_RX, KIT_AXIS_RY, KIT_AXIS_SLIDER2};
    static const int stick[] = {KIT_AXIS_X, KIT_AXIS_Y, KIT_AXIS_Z, KIT_AXIS_RZ, KIT_AXIS_RX, KIT_AXIS_RY, KIT_AXIS_SLIDER, KIT_AXIS_SLIDER2};
    uint16_t product = facts->vendor == LOGITECH ? facts->product : 0;
    bool three = product == G25 || product == G27 || product == G29 || product == DRIVING_FORCE, two = product == DRIVING_FORCE_GT || product == DRIVING_FORCE_PRO;
    if (facts->usages && facts->usages == facts->axes) {
        for (int i = 0; i < facts->axes; ++i) place(plan, i, axis_of_usage(facts->usage[i]));
    } else if ((three && facts->axes == 4) || (two && facts->axes == 3)) {
        for (int i = 0; i < facts->axes; ++i) plan.source[three ? three_pedals[i] : two_pedals[i]] = i;
        plan.named = true;
    } else {
        for (int i = 0; i < std::min(facts->axes, (int)KIT_AXES); ++i) plan.source[plan.wheel ? wheel[i] : stick[i]] = i;
    }
    if (old) plan.source[KIT_AXIS_Y] = KIT_AXIS_GAS, plan.source[KIT_AXIS_RZ] = KIT_AXIS_BRAKE, plan.named = true;
    if (plan.wheel) plan.pedals = (int)std::count_if(plan.source + 1, plan.source + KIT_AXES, [](int source) { return source != KIT_AXIS_NONE; });
    return plan;
}

/* SDL's drivers put every pad's buttons in the order of an Xbox pad. Windows counts them as they stand in the pad's own report,
 * which for Sony's is: square, cross, circle, triangle, L1, R1, L2, R2, Share or Create, Options, L3, R3, PS, touchpad, microphone. */
const KitButtons *kit_plan_buttons(uint16_t vendor, uint16_t product)
{
    enum : uint16_t { SONY = 0x054c, DUALSHOCK4 = 0x05c4, DUALSHOCK4_SLIM = 0x09cc, DUALSHOCK4_ADAPTER = 0x0ba0, DUALSENSE = 0x0ce6, DUALSENSE_EDGE = 0x0df2 };
    enum : signed char { TOUCHPAD = 11, MICROPHONE = 12 }; /* from SDL_hidapi_ps4.c and SDL_hidapi_ps5.c (zlib licence) */
#define PLAYSTATION SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_NORTH, \
        SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, KIT_BUTTON_LEFT_TRIGGER, KIT_BUTTON_RIGHT_TRIGGER, \
        SDL_GAMEPAD_BUTTON_BACK, SDL_GAMEPAD_BUTTON_START, SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_BUTTON_RIGHT_STICK, SDL_GAMEPAD_BUTTON_GUIDE, TOUCHPAD
    static const KitButtons dualshock4 = {14, {PLAYSTATION}}, dualsense = {15, {PLAYSTATION, MICROPHONE}};
#undef PLAYSTATION
    if (vendor != SONY) return NULL;
    if (product == DUALSENSE || product == DUALSENSE_EDGE) return &dualsense;
    return product == DUALSHOCK4 || product == DUALSHOCK4_SLIM || product == DUALSHOCK4_ADAPTER ? &dualshock4 : NULL;
}

/* A wheel's version says what it is, whichever model it plays. Numbers from SDL_hidapi_lg4ff.c (zlib licence). */
uint16_t kit_wheel_becomes(uint16_t vendor, uint16_t product, uint16_t version)
{
    uint16_t real = (version & 0xfff8) == 0x1350 || (version & 0xff00) == 0x8900 ? G29 : (version & 0xfff0) == 0x1230 ? G27 : (version & 0xff00) == 0x1200 ? G25
        : (version & 0xff00) == 0x1300 ? DRIVING_FORCE_GT : (version & 0xf000) == 0x1000 ? DRIVING_FORCE_PRO : 0;
    /* Oldest first. Not uint16_t: with the kit's 2 byte wchar_t, std::find looks for those with the Mac's wmemchr, which takes 4. */
    static const std::vector<int> models = {DRIVING_FORCE, DRIVING_FORCE_PRO, G25, DRIVING_FORCE_GT, G27, G29};
    auto now = std::find(models.begin(), models.end(), (int)product), then = std::find(models.begin(), models.end(), (int)real);
    if (vendor != LOGITECH || now == models.end() || then == models.end() || then <= now) return 0;
    return product == DRIVING_FORCE_GT && real != G29 ? 0 : product == G25 && real == DRIVING_FORCE_GT ? 0 : real;
}

static std::vector<SDL_JoystickID> joysticks(void)
{
    int count = 0;
    SDL_JoystickID *ids = SDL_GetJoysticks(&count);
    std::vector<SDL_JoystickID> all(ids, ids + (ids ? count : 0));
    SDL_free(ids);
    return all;
}

/* A wheel that SDL has just switched to its own mode unplugs itself and comes back after a second or so. A program that lists the
 * controllers once, as it starts, would miss it, so this waits for it. */
static void wait_for_wheels(void)
{
    enum { LONGEST = 5000 };
    static std::set<SDL_JoystickID> &waited = *new std::set<SDL_JoystickID>;
    uint16_t expected = 0;
    for (SDL_JoystickID id : joysticks()) {
        /* Only SDL's own driver switches wheels, not the Mac's. */
        if (!SDL_GetJoystickGUIDForID(id).data[14] || SDL_GetHintBoolean("SDL_HIDAPI_LG4FF_NO_MODE_SWITCH", false) || waited.count(id)) continue;
        uint16_t real = kit_wheel_becomes(SDL_GetJoystickVendorForID(id), SDL_GetJoystickProductForID(id), SDL_GetJoystickProductVersionForID(id));
        if (real) expected = real, waited.insert(id);
    }
    for (Uint64 end = SDL_GetTicks() + LONGEST; expected && SDL_GetTicks() < end; SDL_Delay(20)) {
        SDL_UpdateJoysticks();
        for (SDL_JoystickID id : joysticks()) {
            if (SDL_GetJoystickVendorForID(id) == LOGITECH && SDL_GetJoystickProductForID(id) == expected) return;
        }
    }
}

int kit_controllers(SDL_JoystickID places[KIT_CONTROLLERS])
{
    static SDL_JoystickID known[KIT_CONTROLLERS];
    std::fill(places, places + KIT_CONTROLLERS, 0u);
    if (!SDL_WasInit(SDL_INIT_JOYSTICK) && !SDL_InitSubSystem(SDL_INIT_JOYSTICK)) return 0;
    wait_for_wheels();
    SDL_LockJoysticks();
    std::vector<SDL_JoystickID> now = joysticks();
    for (SDL_JoystickID &id : known) {
        if (std::find(now.begin(), now.end(), id) == now.end()) id = 0;
    }
    /* A controller keeps its place when another one goes, and a new one takes the first that is free. */
    for (SDL_JoystickID id : now) {
        SDL_JoystickID *free = std::find(known, known + KIT_CONTROLLERS, id);
        if (free == known + KIT_CONTROLLERS) free = std::find(known, known + KIT_CONTROLLERS, 0u);
        if (free < known + KIT_CONTROLLERS) *free = id;
    }
    std::copy(known, known + KIT_CONTROLLERS, places);
    SDL_UnlockJoysticks();
    return (int)std::count_if(places, places + KIT_CONTROLLERS, [](SDL_JoystickID id) { return id != 0; });
}

bool kit_controller_open(KitController *controller, SDL_JoystickID id)
{
    *controller = {};
    controller->joystick = SDL_OpenJoystick(id);
    if (!controller->joystick) return false;
    SDL_LockJoysticks();
    KitAxisFacts facts = {SDL_GetJoystickVendor(controller->joystick), SDL_GetJoystickProduct(controller->joystick), SDL_GetJoystickType(controller->joystick),
                          std::max(SDL_GetNumJoystickAxes(controller->joystick), 0), 0, NULL};
    static std::map<uint32_t, std::vector<uint32_t>> &usages = *new std::map<uint32_t, std::vector<uint32_t>>;
    if (!SDL_GetJoystickGUID(controller->joystick).data[14]) { /* no driver of SDL's own: it reads the axes through the Mac's */
        auto [found, unknown] = usages.try_emplace((uint32_t)facts.vendor << 16 | facts.product, 32);
        if (unknown) found->second.resize((size_t)kit_hid_usages(facts.vendor, facts.product, found->second.data(), 32));
        facts.usage = found->second.data(), facts.usages = (int)found->second.size();
    }
    controller->plan = kit_plan_axes(&facts);
    Uint8 driver = SDL_GetJoystickGUID(controller->joystick).data[14]; /* h: SDL's own, v: a virtual one. Apple's has another order */
    if (driver == 'h' || driver == 'v') controller->buttons = kit_plan_buttons(facts.vendor, facts.product);
    /* SDL forgets where the axes of a wheel are when it is closed, and the wheel only says so again when they move. */
    static std::set<SDL_JoystickID> &kept = *new std::set<SDL_JoystickID>;
    if (controller->plan.wheel && kept.insert(id).second) SDL_OpenJoystick(id);
    SDL_UnlockJoysticks();
    return true;
}

void kit_controller_use(KitController *controller)
{
    if (controller->plan.source[KIT_AXIS_Y] != KIT_AXIS_GAS || controller->own_pedals) return;
    uint16_t vendor = SDL_GetJoystickVendor(controller->joystick), product = SDL_GetJoystickProduct(controller->joystick);
    const OldPedals *old = old_pedals_of(vendor, product);
    controller->own_pedals = old ? kit_pedals_open(vendor, product, old->gas, old->brake) : NULL;
    if (controller->own_pedals) return;
    /* The axis SDL has for both is better than none. */
    controller->plan.source[KIT_AXIS_Y] = SDL_GetNumJoystickAxes(controller->joystick) > 1 ? 1 : KIT_AXIS_NONE;
    controller->plan.source[KIT_AXIS_RZ] = KIT_AXIS_NONE;
    controller->plan.pedals = 1, controller->plan.named = false;
}

void kit_controller_close(KitController *controller)
{
    kit_pedals_close(controller->own_pedals);
    if (controller->joystick) SDL_CloseJoystick(controller->joystick);
    *controller = {};
}

/* Every pedal down and the wheel hard to the left, all at once: the Mac's driver has nothing yet but zeros. */
static bool nothing_sent(const KitController *controller)
{
    int count = 0;
    for (int source : controller->plan.source) {
        if (source < 0) continue;
        if (SDL_GetJoystickAxis(controller->joystick, source) != SDL_JOYSTICK_AXIS_MIN) return false;
        ++count;
    }
    return count > 1;
}

int kit_controller_axis(KitController *controller, int axis)
{
    int source = controller->plan.source[axis];
    if (source == KIT_AXIS_NONE) return 0;
    /* A pedal that is not pressed is at the far end of its axis, and that is where it is until the wheel says otherwise. */
    int rest = controller->plan.wheel && axis != KIT_AXIS_X && controller->plan.pedals > 1 ? SDL_JOYSTICK_AXIS_MAX : 0;
    if (source < 0) {
        int value = kit_pedals_read(controller->own_pedals, source == KIT_AXIS_BRAKE);
        return value < 0 ? rest : value * 257 - 32768;
    }
    if (controller->plan.wheel && (!SDL_GetJoystickAxisInitialState(controller->joystick, source, NULL) || nothing_sent(controller))) return rest;
    return SDL_GetJoystickAxis(controller->joystick, source);
}

int kit_controller_buttons(const KitController *controller)
{
    return controller->buttons ? controller->buttons->count : SDL_GetNumJoystickButtons(controller->joystick);
}

bool kit_controller_button(const KitController *controller, int button)
{
    if (!controller->buttons) return SDL_GetJoystickButton(controller->joystick, button);
    if (button < 0 || button >= controller->buttons->count) return false;
    int source = controller->buttons->source[button];
    if (source >= 0) return source < SDL_GetNumJoystickButtons(controller->joystick) && SDL_GetJoystickButton(controller->joystick, source);
    /* Until the pad has sent something, SDL has its triggers in the middle. The pad itself counts a light pull as pressed. */
    enum { LIGHT = SDL_JOYSTICK_AXIS_MIN + 3000 };
    int axis = source == KIT_BUTTON_LEFT_TRIGGER ? SDL_GAMEPAD_AXIS_LEFT_TRIGGER : SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
    return SDL_GetJoystickAxisInitialState(controller->joystick, axis, NULL) && SDL_GetJoystickAxis(controller->joystick, axis) > LIGHT;
}
