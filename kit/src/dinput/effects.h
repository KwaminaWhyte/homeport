/* Force feedback. A wheel is pushed (see forces.h). Most controllers shake with two motors and nothing more, and there every effect
 * becomes a strength for each. */
#ifndef KIT_DINPUT_EFFECTS_H
#define KIT_DINPUT_EFFECTS_H

#include "device.h"
#include "forces.h"

#include <memory>

class Effect;

/* What the effects of one device share. It outlives the device while an effect is still held. */
struct EffectSet {
    SDL_Joystick *joystick = NULL; /* NULL: the device has gone */
    Pusher pusher; /* open: it pushes, and the motors below are not used */
    bool exclusive = false;        /* acquired in a way that lets it use the motors */
    bool paused = false, off = false;
    DWORD gain = DI_FFNOMINALMAX;
    std::vector<Effect *> effects;
    Uint16 low = 0, high = 0; /* what SDL was last told */
    Uint64 until = 0; /* and when it will stop them by itself */
    uint64_t paused_at = 0;

    ~EffectSet() { close(); }
    void open(SDL_Joystick *joystick);
    void close(void);
    uint64_t now(void) const; /* time stands still for the effects during a pause */
    void set_gain(DWORD value);
    void center(bool on);
    void set_places(const ForceAxes &places);
    void acquire(bool as_exclusive);
    void unacquire(void);
    void update(void); /* the motors, as they should be now */
    void stop_all(void);
    HRESULT command(DWORD what);
    DWORD state(void) const;

  private:
    void push(void);
    void shake(void);
};

HRESULT create_effect(const std::shared_ptr<EffectSet> &set, REFGUID guid, LPCDIEFFECT parameters, LPDIRECTINPUTEFFECT *effect);
/* pushes: for a device that can do more than shake */
HRESULT enum_effects(LPDIENUMEFFECTSCALLBACKA callback, LPVOID context, DWORD type, bool pushes);
HRESULT effect_info(LPDIEFFECTINFOA info, REFGUID guid, bool pushes);
HRESULT enum_created(const EffectSet &set, LPDIENUMCREATEDEFFECTOBJECTSCALLBACK callback, LPVOID context);

#endif
