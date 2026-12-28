/* Force feedback that pushes: DirectInput's effects as SDL's haptic calls play them on a wheel or a stick with motors on its axes. */
#ifndef KIT_DINPUT_FORCES_H
#define KIT_DINPUT_FORCES_H

#include "device.h"

/* What a program sets with SetParameters. */
struct EffectNumbers {
    DWORD type = 0;
    std::vector<DWORD> axes;
    std::vector<LONG> direction, own; /* own: the numbers that only this kind of effect has */
    DIENVELOPE envelope = {};
    DWORD duration = INFINITE, sample = 0, gain = DI_FFNOMINALMAX, trigger = DIEB_NOTRIGGER, repeat = 0, delay = 0, how = 0;
};

double effect_envelope(const EffectNumbers &numbers, double level, double at);

/* Where a program's data format has the axes that push, and their numbers as objects. */
struct ForceAxes { DWORD offset[2] = {DIJOFS_X, DIJOFS_Y}, object[2] = {DIDFT_ABSAXIS, DIDFT_ABSAXIS | (1u << 8)}; };

/* The motors of one device. A steady push is one SDL effect that is changed as time goes on, because SDL's driver for Logitech
 * wheels gets a wave wrong once it is changed while it plays, and because this way each kind of effect ends and fades as
 * DirectInput says. Springs, dampers and friction depend on how the wheel moves, so the wheel itself plays those. */
class Pusher {
  public:
    bool open(SDL_Joystick *joystick);
    int axes(void) const { return axes_; } /* how many of its axes can push, 0 for most controllers */
    void close(void);
    bool is_open(void) const { return haptic_ != NULL; }
    void center(bool on); /* the spring that holds the wheel straight by itself */
    bool centers(void) const { return centers_; }

    /* The force now, in both directions of the stick, 1 being all that the motors can do. */
    void push(double x, double y);
    void let_go(void);
    /* Plays, changes or, without numbers, ends one spring, damper or friction. id is -1 before the first time. */
    void hold(SDL_HapticEffectID &id, const GUID *kind, const EffectNumbers &numbers, double gain);
    void drop(SDL_HapticEffectID &id);

    /* How much of an effect's force goes along each axis. */
    void aim(const EffectNumbers &numbers, double &x, double &y) const;
    ForceAxes where;

  private:
    int number_of_axis(const EffectNumbers &numbers, size_t i) const;
    SDL_Haptic *haptic_ = NULL;
    int axes_ = 0;
    bool centers_ = false, pushing_ = false;
    SDL_HapticEffectID push_ = -1;
    SDL_HapticConstant sent_ = {};
};

double effect_force(const GUID *kind, const EffectNumbers &numbers, double at); /* -1 to 1, before its gain; at is in microseconds */

#endif
