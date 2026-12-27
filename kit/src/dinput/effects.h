/* Force feedback. Mac controllers shake with two motors and nothing more, so every effect becomes a strength for each. */
#ifndef KIT_DINPUT_EFFECTS_H
#define KIT_DINPUT_EFFECTS_H

#include "device.h"

#include <memory>

class Effect;

/* What the effects of one device share. It outlives the device while an effect is still held. */
struct EffectSet {
    SDL_Joystick *joystick = NULL; /* NULL: the device has gone */
    bool exclusive = false;        /* acquired in a way that lets it use the motors */
    bool paused = false, off = false;
    DWORD gain = DI_FFNOMINALMAX;
    std::vector<Effect *> effects;
    Uint16 low = 0, high = 0; /* what SDL was last told */
    Uint64 until = 0; /* and when it will stop them by itself */

    void update(void); /* the motors, as they should be now */
    void stop_all(void);
    HRESULT command(DWORD what);
    DWORD state(void) const;
};

HRESULT create_effect(const std::shared_ptr<EffectSet> &set, REFGUID guid, LPCDIEFFECT parameters, LPDIRECTINPUTEFFECT *effect);
HRESULT enum_effects(LPDIENUMEFFECTSCALLBACKA callback, LPVOID context, DWORD type);
HRESULT effect_info(LPDIEFFECTINFOA info, REFGUID guid);
HRESULT enum_created(const EffectSet &set, LPDIENUMCREATEDEFFECTOBJECTSCALLBACK callback, LPVOID context);

#endif
