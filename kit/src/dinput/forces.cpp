#include "forces.h"

#include <algorithm>
#include <math.h>
#include <string.h>

static double whole(LONG value) { return std::clamp((double)value / DI_FFNOMINALMAX, -1.0, 1.0); }

/* The envelope's level at the start and the end, for a force that is `level` strong in between. The sign stays. */
double effect_envelope(const EffectNumbers &numbers, double level, double at)
{
    const DIENVELOPE &envelope = numbers.envelope;
    double size = fabs(level), before_end = numbers.duration == INFINITE ? INFINITY : numbers.duration - at;
    if (envelope.dwAttackTime && at < envelope.dwAttackTime) size = envelope.dwAttackLevel + (size - envelope.dwAttackLevel) * at / envelope.dwAttackTime;
    if (envelope.dwFadeTime && before_end < envelope.dwFadeTime) size = envelope.dwFadeLevel + (size - envelope.dwFadeLevel) * before_end / envelope.dwFadeTime;
    return level < 0 ? -size : size;
}

static double wave(const GUID *kind, double turn) /* turn: 0 to 1 */
{
    if (*kind == GUID_Sine) return sin(turn * 2 * M_PI);
    if (*kind == GUID_Square) return turn < 0.5 ? 1 : -1;
    if (*kind == GUID_Triangle) return fabs(turn * 4 - 2) - 1;
    return *kind == GUID_SawtoothUp ? turn * 2 - 1 : 1 - turn * 2;
}

double effect_force(const GUID *kind, const EffectNumbers &numbers, double at)
{
    const std::vector<LONG> &own = numbers.own;
    double level = 0;
    switch (DIEFT_GETTYPE(numbers.type)) {
    case DIEFT_CONSTANTFORCE: level = effect_envelope(numbers, own[0], at); break;
    case DIEFT_RAMPFORCE: {
        bool endless = numbers.duration == INFINITE || !numbers.duration;
        level = effect_envelope(numbers, own[0] + (endless ? 0 : ((double)own[1] - own[0]) * at / numbers.duration), at);
        break;
    }
    case DIEFT_PERIODIC: { /* magnitude, offset, phase in hundredths of a degree, period in microseconds */
        double turn = (own[3] > 0 ? at / own[3] : 0) + own[2] / 36000.0;
        level = own[1] + effect_envelope(numbers, own[0], at) * wave(kind, turn - floor(turn));
        break;
    }
    }
    return std::clamp(level / DI_FFNOMINALMAX, -1.0, 1.0);
}

bool Pusher::open(SDL_Joystick *joystick)
{
    if (!SDL_IsJoystickHaptic(joystick) || !SDL_InitSubSystem(SDL_INIT_HAPTIC)) return false;
    haptic_ = SDL_OpenHapticFromJoystick(joystick);
    if (haptic_ && !(SDL_GetHapticFeatures(haptic_) & SDL_HAPTIC_CONSTANT)) SDL_CloseHaptic(haptic_), haptic_ = NULL;
    if (!haptic_) return false;
    axes_ = std::max(SDL_GetNumHapticAxes(haptic_), 1);
    center(true); /* until the program says otherwise, as on Windows; SDL has just let the wheel go loose */
    return true;
}

void Pusher::close(void)
{
    if (!haptic_) return;
    let_go();
    if (push_ >= 0) SDL_DestroyHapticEffect(haptic_, push_);
    push_ = -1;
    SDL_CloseHaptic(haptic_);
    haptic_ = NULL, axes_ = 0;
}

void Pusher::center(bool on)
{
    /* DirectInput only knows on and off. Half of what the wheel can do holds it straight and still lets it turn. */
    enum { STRENGTH = 50 };
    centers_ = on;
    if (haptic_ && SDL_GetHapticFeatures(haptic_) & SDL_HAPTIC_AUTOCENTER) SDL_SetHapticAutocenter(haptic_, on ? STRENGTH : 0);
}

static Sint16 level_of(double force) { return (Sint16)lround(std::clamp(force, -1.0, 1.0) * SDL_MAX_SINT16); }

void Pusher::push(double x, double y)
{
    if (!haptic_) return;
    SDL_HapticEffect effect;
    SDL_zero(effect);
    effect.type = SDL_HAPTIC_CONSTANT;
    effect.constant.length = SDL_HAPTIC_INFINITY;
    if (axes_ == 1) {
        effect.constant.direction.type = SDL_HAPTIC_STEERING_AXIS;
        effect.constant.level = level_of(x);
    } else {
        double force = hypot(x, y);
        effect.constant.direction.type = SDL_HAPTIC_CARTESIAN;
        effect.constant.direction.dir[0] = force > 0 ? (Sint32)lround(x / force * DI_FFNOMINALMAX) : 1;
        effect.constant.direction.dir[1] = force > 0 ? (Sint32)lround(y / force * DI_FFNOMINALMAX) : 0;
        effect.constant.level = level_of(force);
    }
    bool same = push_ >= 0 && !memcmp(&effect.constant, &sent_, sizeof sent_);
    if (push_ < 0) push_ = SDL_CreateHapticEffect(haptic_, &effect);
    else if (!same) SDL_UpdateHapticEffect(haptic_, push_, &effect);
    if (push_ < 0) return;
    sent_ = effect.constant;
    if (!pushing_) pushing_ = SDL_RunHapticEffect(haptic_, push_, 1);
}

void Pusher::let_go(void)
{
    if (haptic_ && pushing_) SDL_StopHapticEffect(haptic_, push_);
    pushing_ = false;
}

/* 0: the stick's X axis or the steering, 1: Y, -1: another. */
int Pusher::number_of_axis(const EffectNumbers &numbers, size_t i) const
{
    enum : DWORD { OBJECT = 0xffffff };
    for (int axis = 0; axis < 2; ++axis) {
        if (numbers.how & DIEFF_OBJECTIDS ? (numbers.axes[i] & OBJECT) == (where.object[axis] & OBJECT) : numbers.axes[i] == where.offset[axis]) return axis;
    }
    return numbers.axes.size() == 1 ? 0 : -1; /* the only one it names must be the one it means */
}

void Pusher::aim(const EffectNumbers &numbers, double &x, double &y) const
{
    x = y = 0;
    std::vector<double> parts(numbers.axes.size(), 0);
    const std::vector<LONG> &direction = numbers.direction;
    if (parts.empty() || direction.size() != parts.size()) return;
    double angle = direction[0] * M_PI / 18000; /* hundredths of a degree */
    if (parts.size() == 1) parts[0] = numbers.how & DIEFF_CARTESIAN && direction[0] < 0 ? -1 : 1;
    else if (numbers.how & DIEFF_POLAR) parts[0] = sin(angle), parts[1] = -cos(angle); /* clockwise from north */
    else if (numbers.how & DIEFF_SPHERICAL) {
        /* From the first axis towards the second, then from there towards the third. */
        parts[0] = cos(angle), parts[1] = sin(angle);
        for (size_t i = 2; i < parts.size(); ++i) {
            double next = direction[i - 1] * M_PI / 18000;
            for (size_t before = 0; before < i; ++before) parts[before] *= cos(next);
            parts[i] = sin(next);
        }
    } else {
        double length = 0;
        for (LONG part : direction) length = hypot(length, part);
        for (size_t i = 0; i < parts.size(); ++i) parts[i] = length > 0 ? direction[i] / length : i == 0;
    }
    for (size_t i = 0; i < parts.size(); ++i) {
        int axis = number_of_axis(numbers, i);
        if (axis == 0) x = parts[i];
        if (axis == 1) y = parts[i];
    }
}

void Pusher::hold(SDL_HapticEffectID &id, const GUID *kind, const EffectNumbers &numbers, double gain)
{
    SDL_HapticEffect effect;
    SDL_zero(effect);
    effect.type = *kind == GUID_Spring ? SDL_HAPTIC_SPRING : *kind == GUID_Damper ? SDL_HAPTIC_DAMPER : *kind == GUID_Friction ? SDL_HAPTIC_FRICTION : SDL_HAPTIC_INERTIA;
    if (!haptic_ || !(SDL_GetHapticFeatures(haptic_) & effect.type)) return;
    SDL_HapticCondition &out = effect.condition;
    out.length = SDL_HAPTIC_INFINITY;
    out.direction.type = axes_ == 1 ? SDL_HAPTIC_STEERING_AXIS : SDL_HAPTIC_CARTESIAN;
    out.direction.dir[0] = axes_ == 1 ? 0 : 1;
    size_t count = numbers.own.size() * sizeof(LONG) / sizeof(DICONDITION);
    for (size_t i = 0; i < std::max(count, numbers.axes.size()); ++i) {
        int axis = i < numbers.axes.size() ? number_of_axis(numbers, i) : -1;
        if (axis < 0) continue;
        DICONDITION in;
        memcpy(&in, (const char *)numbers.own.data() + std::min(i, count - 1) * sizeof in, sizeof in); /* one for all, or one for each axis */
        /* No strength at all on either side can only mean that the program did not think of it. */
        if (!in.dwPositiveSaturation && !in.dwNegativeSaturation) in.dwPositiveSaturation = in.dwNegativeSaturation = DI_FFNOMINALMAX;
        auto part = [&](DWORD value, double by) { return (Uint16)lround(std::min((double)value / DI_FFNOMINALMAX, 1.0) * by * SDL_MAX_UINT16); };
        out.right_sat[axis] = part(in.dwPositiveSaturation, gain), out.left_sat[axis] = part(in.dwNegativeSaturation, gain);
        out.right_coeff[axis] = level_of(whole(in.lPositiveCoefficient) * gain), out.left_coeff[axis] = level_of(whole(in.lNegativeCoefficient) * gain);
        out.deadband[axis] = part((DWORD)std::max(in.lDeadBand, 0), 1), out.center[axis] = level_of(whole(in.lOffset));
    }
    if (id >= 0) SDL_UpdateHapticEffect(haptic_, id, &effect);
    else if ((id = SDL_CreateHapticEffect(haptic_, &effect)) >= 0) SDL_RunHapticEffect(haptic_, id, 1);
}

void Pusher::drop(SDL_HapticEffectID &id)
{
    if (haptic_ && id >= 0) SDL_DestroyHapticEffect(haptic_, id);
    id = -1;
}
