/* What DirectInput and the old joystick calls know of a controller: its place, and which of SDL's axes is which on Windows. */
#ifndef KIT_DINPUT_CONTROLLER_H
#define KIT_DINPUT_CONTROLLER_H

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The axes a Windows controller can have, in the order of DIJOYSTATE. */
enum { KIT_AXIS_X, KIT_AXIS_Y, KIT_AXIS_Z, KIT_AXIS_RX, KIT_AXIS_RY, KIT_AXIS_RZ, KIT_AXIS_SLIDER, KIT_AXIS_SLIDER2, KIT_AXES };
enum { KIT_CONTROLLERS = 16, KIT_AXIS_NONE = -1, KIT_AXIS_GAS = -2, KIT_AXIS_BRAKE = -3 /* read past SDL, see wheel_hid.h */ };

/* What there is to know before it is opened. Usages are the controller's own names for its axes, (page << 16 | usage),
 * in SDL's order, and only known for the controllers SDL reads through the Mac's own driver. */
typedef struct KitAxisFacts {
    uint16_t vendor, product;
    SDL_JoystickType type;
    int axes, usages;
    const uint32_t *usage;
} KitAxisFacts;

typedef struct KitAxisPlan {
    int source[KIT_AXES]; /* SDL's axis for each, or one of the numbers above */
    bool wheel, named;    /* named: it is known which pedal is which */
    int pedals;           /* 1: one axis for both */
} KitAxisPlan;

typedef struct KitController {
    SDL_Joystick *joystick;
    KitAxisPlan plan;
    struct KitPedals *own_pedals;
} KitController;

KitAxisPlan kit_plan_axes(const KitAxisFacts *facts);
/* The model a Logitech wheel turns into by itself, or 0: it starts as an older one, and SDL tells it to be what it is. */
uint16_t kit_wheel_becomes(uint16_t vendor, uint16_t product, uint16_t version);

/* Fills in the controllers that are there now, 0 for an empty place, and returns how many there are. */
int kit_controllers(SDL_JoystickID places[KIT_CONTROLLERS]);
bool kit_controller_open(KitController *controller, SDL_JoystickID id);
void kit_controller_use(KitController *controller); /* before its axes are read: also listens for pedals SDL does not read */
void kit_controller_close(KitController *controller);
int kit_controller_axis(KitController *controller, int axis); /* -32768 to 32767, after SDL_UpdateJoysticks */

#ifdef __cplusplus
}
#endif
#endif
