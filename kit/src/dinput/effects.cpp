/* DirectInput's effects, and how they play on a controller's two motors: slow shaking on the heavy one, fast on the light one. */
#include "effects.h"

#include "../window/clock.h"
#include "../window/kit.h"

#include <algorithm>
#include <atomic>
#include <math.h>
#include <mutex>
#include <string.h>

enum : DWORD { ENVELOPES = DIEFT_FFATTACK | DIEFT_FFFADE, CHANGEABLE = DIEP_ALLPARAMS };

static const struct Kind { const GUID *guid; DWORD type, size; const char *name; } kinds[] = {
    {&GUID_ConstantForce, DIEFT_CONSTANTFORCE | ENVELOPES, sizeof(DICONSTANTFORCE), "Constant Force"},
    {&GUID_RampForce, DIEFT_RAMPFORCE | ENVELOPES, sizeof(DIRAMPFORCE), "Ramp Force"},
    {&GUID_Square, DIEFT_PERIODIC | ENVELOPES, sizeof(DIPERIODIC), "Square Wave"},
    {&GUID_Sine, DIEFT_PERIODIC | ENVELOPES, sizeof(DIPERIODIC), "Sine Wave"},
    {&GUID_Triangle, DIEFT_PERIODIC | ENVELOPES, sizeof(DIPERIODIC), "Triangle Wave"},
    {&GUID_SawtoothUp, DIEFT_PERIODIC | ENVELOPES, sizeof(DIPERIODIC), "Sawtooth Up Wave"},
    {&GUID_SawtoothDown, DIEFT_PERIODIC | ENVELOPES, sizeof(DIPERIODIC), "Sawtooth Down Wave"},
    /* These push back when the stick moves. Where there is nothing to push with they play without being felt. */
    {&GUID_Spring, DIEFT_CONDITION, sizeof(DICONDITION), "Spring"},
    {&GUID_Damper, DIEFT_CONDITION, sizeof(DICONDITION), "Damper"},
    {&GUID_Inertia, DIEFT_CONDITION, sizeof(DICONDITION), "Inertia"},
    {&GUID_Friction, DIEFT_CONDITION, sizeof(DICONDITION), "Friction"}};

/* A push that changes with time goes on between the program's calls, from SDL's timer thread, so everything here takes turns.
 * Neither is ever destroyed: the timer may still run while the program exits. */
static std::recursive_mutex &turns = *new std::recursive_mutex;
static std::vector<EffectSet *> &pushed = *new std::vector<EffectSet *>;
using Turn = std::lock_guard<std::recursive_mutex>;

static const Kind *kind_of(REFGUID guid)
{
    for (const Kind &kind : kinds) {
        if (*kind.guid == guid) return &kind;
    }
    return NULL;
}

class Effect final : public IDirectInputEffect {
  public:
    Effect(std::shared_ptr<EffectSet> set, const Kind &kind) : set_(std::move(set)), kind_(kind)
    {
        Turn turn(turns);
        n_.type = kind.type;
        set_->effects.push_back(this);
    }

    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return DIERR_INVALIDPARAM;
        *out = iid == IID_IDirectInputEffect || iid == IID_IUnknown ? this : NULL;
        return *out ? (AddRef(), DI_OK) : DIERR_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return ++references_; }
    STDMETHODIMP_(ULONG) Release() override
    {
        ULONG left = --references_;
        if (!left) delete this;
        return left;
    }
    STDMETHODIMP Initialize(HINSTANCE, DWORD, REFGUID guid) override { return guid == *kind_.guid ? DI_OK : DIERR_UNSUPPORTED; }
    STDMETHODIMP GetEffectGuid(LPGUID guid) override { return guid ? (*guid = *kind_.guid, DI_OK) : DIERR_INVALIDPARAM; }

    STDMETHODIMP SetParameters(LPCDIEFFECT from, DWORD flags) override
    {
        Turn turn(turns);
        if (!from || from->dwSize < FIELD_OFFSET(DIEFFECT, dwStartDelay)) return DIERR_INVALIDPARAM;
        if (flags & DIEP_AXES && (!n_.axes.empty() || !from->cAxes || !from->rgdwAxes)) return n_.axes.empty() ? DIERR_INVALIDPARAM : DIERR_ALREADYINITIALIZED;
        if (flags & DIEP_DIRECTION && (!from->rglDirection || (!n_.axes.empty() && from->cAxes != n_.axes.size()))) return DIERR_INVALIDPARAM;
        if (flags & DIEP_ENVELOPE && from->lpEnvelope && from->lpEnvelope->dwSize != sizeof(DIENVELOPE)) return DIERR_INVALIDPARAM;
        if (flags & DIEP_TYPESPECIFICPARAMS) {
            DWORD size = from->cbTypeSpecificParams;
            bool fits = DIEFT_GETTYPE(kind_.type) == DIEFT_CONDITION ? size && size % kind_.size == 0 : size == kind_.size;
            if (!fits || !from->lpvTypeSpecificParams) return DIERR_INVALIDPARAM;
            n_.own.assign((const LONG *)from->lpvTypeSpecificParams, (const LONG *)from->lpvTypeSpecificParams + size / sizeof(LONG));
        }
        if (flags & DIEP_DURATION) n_.duration = from->dwDuration;
        if (flags & DIEP_SAMPLEPERIOD) n_.sample = from->dwSamplePeriod;
        if (flags & DIEP_GAIN) n_.gain = std::min(from->dwGain, (DWORD)DI_FFNOMINALMAX);
        if (flags & DIEP_TRIGGERBUTTON) n_.trigger = from->dwTriggerButton;
        if (flags & DIEP_TRIGGERREPEATINTERVAL) n_.repeat = from->dwTriggerRepeatInterval;
        if (flags & DIEP_AXES) n_.axes.assign(from->rgdwAxes, from->rgdwAxes + from->cAxes), n_.how = (n_.how & ~3u) | (from->dwFlags & 3);
        if (flags & DIEP_DIRECTION) n_.direction.assign(from->rglDirection, from->rglDirection + from->cAxes), n_.how = (n_.how & 3u) | (from->dwFlags & 0x70);
        if (flags & DIEP_ENVELOPE) n_.envelope = from->lpEnvelope ? *from->lpEnvelope : DIENVELOPE{};
        if (flags & DIEP_STARTDELAY && from->dwSize >= sizeof *from) n_.delay = from->dwStartDelay;
        changed_ = true;
        if (flags & DIEP_START) return Start(1, 0);
        set_->update();
        return DI_OK;
    }

    STDMETHODIMP GetParameters(LPDIEFFECT to, DWORD flags) override
    {
        if (!to || to->dwSize < FIELD_OFFSET(DIEFFECT, dwStartDelay)) return DIERR_INVALIDPARAM;
        HRESULT result = DI_OK;
        if (flags & DIEP_DURATION) to->dwDuration = n_.duration;
        if (flags & DIEP_SAMPLEPERIOD) to->dwSamplePeriod = n_.sample;
        if (flags & DIEP_GAIN) to->dwGain = n_.gain;
        if (flags & DIEP_TRIGGERBUTTON) to->dwTriggerButton = n_.trigger;
        if (flags & DIEP_TRIGGERREPEATINTERVAL) to->dwTriggerRepeatInterval = n_.repeat;
        if (flags & (DIEP_AXES | DIEP_DIRECTION)) {
            bool room = to->cAxes >= n_.axes.size();
            to->cAxes = (DWORD)n_.axes.size();
            to->dwFlags = n_.how;
            if (!room) result = DIERR_MOREDATA;
            if (room && flags & DIEP_AXES && to->rgdwAxes) std::copy(n_.axes.begin(), n_.axes.end(), to->rgdwAxes);
            if (room && flags & DIEP_DIRECTION && to->rglDirection) std::copy(n_.direction.begin(), n_.direction.end(), to->rglDirection);
        }
        if (flags & DIEP_ENVELOPE && to->lpEnvelope) {
            *to->lpEnvelope = n_.envelope;
            to->lpEnvelope->dwSize = sizeof(DIENVELOPE);
        }
        if (flags & DIEP_TYPESPECIFICPARAMS) {
            DWORD size = (DWORD)(n_.own.size() * sizeof(LONG));
            bool room = to->cbTypeSpecificParams >= size;
            to->cbTypeSpecificParams = size;
            if (!room) result = DIERR_MOREDATA;
            else if (size) memcpy(to->lpvTypeSpecificParams, n_.own.data(), size);
        }
        if (flags & DIEP_STARTDELAY && to->dwSize >= sizeof *to) to->dwStartDelay = n_.delay;
        return result;
    }

    STDMETHODIMP Start(DWORD iterations, DWORD flags) override
    {
        Turn turn(turns);
        if (!complete()) return DIERR_INCOMPLETEEFFECT;
        if (!set_->joystick || !set_->exclusive) return DIERR_NOTEXCLUSIVEACQUIRED;
        if (flags & DIES_SOLO) set_->stop_all();
        if (!iterations) return Stop();
        playing_ = true, began_ = set_->now(), times_ = iterations, held_down_ = false;
        set_->update();
        return DI_OK;
    }
    /* The button that it is tied to. While that is held it comes again and again, unless the pause between is endless. When it is let go the
     * play that has begun goes on to its end; one that has none ends there, as nothing else would stop it. */
    void button(DWORD offset, DWORD object, bool down)
    {
        if (n_.trigger == DIEB_NOTRIGGER || n_.trigger != (n_.how & DIEFF_OBJECTIDS ? object : offset) || !complete() || !set_->exclusive) return;
        if (down) {
            playing_ = true, began_ = set_->now(), times_ = 1, held_down_ = true;
        } else if (held_down_) {
            const uint64_t since = set_->now() - began_;
            held_down_ = false;
            if (n_.duration == INFINITE) playing_ = false;
            else if (n_.repeat != INFINITE) began_ += since / cycle() * cycle();
        }
        set_->update();
    }
    STDMETHODIMP Stop() override
    {
        Turn turn(turns);
        if (!set_->joystick || !set_->exclusive) return DIERR_NOTEXCLUSIVEACQUIRED;
        playing_ = false;
        set_->update();
        return DI_OK;
    }
    STDMETHODIMP GetEffectStatus(LPDWORD flags) override
    {
        Turn turn(turns);
        if (!flags) return DIERR_INVALIDPARAM;
        *flags = playing() ? DIEGES_PLAYING : 0;
        return DI_OK;
    }
    STDMETHODIMP Download() override { return !complete() ? DIERR_INCOMPLETEEFFECT : set_->exclusive ? DI_OK : DIERR_NOTEXCLUSIVEACQUIRED; }
    STDMETHODIMP Unload() override
    {
        Turn turn(turns);
        playing_ = false;
        set_->update();
        return DI_OK;
    }
    STDMETHODIMP Escape(LPDIEFFESCAPE) override { return DIERR_UNSUPPORTED; }

    void halt() { playing_ = held_down_ = false; }
    void resumed(uint64_t pause) { began_ += pause; }

    /* Milliseconds until it ends, from 0. UINT64_MAX: it goes on until it is stopped. */
    uint64_t left() const
    {
        if (!playing_) return 0;
        if (held_down_ && n_.repeat != INFINITE) return UINT64_MAX;
        if (n_.duration == INFINITE || times_ == INFINITE) return UINT64_MAX;
        uint64_t end = began_ + n_.delay / 1000 + (uint64_t)n_.duration * times_ / 1000, now = set_->now();
        return end > now ? end - now : 0;
    }
    bool playing() { return playing_ = left() != 0; }

    /* Adds how strongly it shakes now, 1 being all that the motors can do. */
    void add(double &low, double &high)
    {
        if (!playing()) return;
        double at = (double)(set_->now() - began_) * 1000 - n_.delay; /* microseconds */
        if (at < 0) return;
        bool endless = n_.duration == INFINITE;
        if (rests(at)) return;
        if (!endless && n_.duration) at = fmod(at, n_.duration);
        double level = 0, period = 1e6;
        switch (DIEFT_GETTYPE(kind_.type)) {
        case DIEFT_CONSTANTFORCE: level = abs(n_.own[0]); break;
        case DIEFT_RAMPFORCE: level = fabs(n_.own[0] + (endless || !n_.duration ? 0 : (n_.own[1] - n_.own[0]) * at / n_.duration)); break;
        case DIEFT_PERIODIC: level = abs(n_.own[0]) + abs(n_.own[1]), period = n_.own[3]; break;
        default: return;
        }
        level = std::min(effect_envelope(n_, level, at), (double)DI_FFNOMINALMAX) / DI_FFNOMINALMAX * n_.gain / DI_FFNOMINALMAX;
        (period < 50000 ? high : low) += level;
    }

    /* The same for a device that pushes: which way, and how hard. A spring and its kind are handed to the device. */
    void push(double &x, double &y, double device_gain, bool quiet)
    {
        bool condition = DIEFT_GETTYPE(kind_.type) == DIEFT_CONDITION;
        double at = (double)(set_->now() - began_) * 1000 - n_.delay, gain = (double)n_.gain / DI_FFNOMINALMAX * device_gain;
        if (!playing() || quiet || at < 0 || rests(at)) return set_->pusher.drop(held_);
        if (condition) {
            if (held_ < 0 || changed_ || gain != held_gain_) set_->pusher.hold(held_, kind_.guid, n_, gain);
            held_gain_ = gain, changed_ = false;
            return;
        }
        double along_x, along_y, force = effect_force(kind_.guid, n_, n_.duration == INFINITE || !n_.duration ? at : fmod(at, n_.duration)) * gain;
        set_->pusher.aim(n_, along_x, along_y);
        x += along_x * force, y += along_y * force;
    }
    /* Whether its force will be another one a moment from now, even if the program does nothing. */
    bool moves() const
    {
        if (!playing_) return false;
        int type = DIEFT_GETTYPE(kind_.type);
        return held_down_ || n_.duration != INFINITE || n_.delay || n_.envelope.dwAttackTime || (type != DIEFT_CONSTANTFORCE && type != DIEFT_CONDITION);
    }

  private:
    ~Effect()
    {
        Turn turn(turns);
        set_->effects.erase(std::find(set_->effects.begin(), set_->effects.end(), this));
        set_->pusher.drop(held_);
        if (playing_) set_->update();
    }
    /* Milliseconds from one play to the next while the button is held. */
    uint64_t cycle() const { return std::max<uint64_t>(((uint64_t)n_.delay + n_.duration + n_.repeat) / 1000, 1); }
    /* Between two of those. `at` is moved into the play that it is in. */
    bool rests(double &at) const
    {
        if (!held_down_ || n_.repeat == INFINITE || n_.duration == INFINITE) return false;
        at = fmod(at + n_.delay, (double)cycle() * 1000) - n_.delay;
        return at < 0 || at >= n_.duration;
    }
    bool complete() const { return !n_.own.empty() && !n_.axes.empty() && !n_.direction.empty(); }

    std::atomic<ULONG> references_{1};
    std::shared_ptr<EffectSet> set_;
    const Kind &kind_;
    EffectNumbers n_;
    SDL_HapticEffectID held_ = -1; /* what a wheel plays by itself */
    DWORD times_ = 1;
    double held_gain_ = 0;
    uint64_t began_ = 0;
    bool playing_ = false, changed_ = false, held_down_ = false;
};

/* A wheel goes on pushing after the program that asked for it has gone, unless it is told to stop. */
static void let_go_of_all(void)
{
    Turn turn(turns);
    for (EffectSet *set : std::vector<EffectSet *>(pushed)) set->close();
}

void EffectSet::open(SDL_Joystick *from)
{
    Turn turn(turns);
    joystick = from;
    if (!pusher.open(from)) return;
    if (!kit_let_go_of_wheels) atexit(let_go_of_all);
    kit_let_go_of_wheels = let_go_of_all;
    pushed.push_back(this);
}

void EffectSet::close(void)
{
    Turn turn(turns);
    pushed.erase(std::remove(pushed.begin(), pushed.end(), this), pushed.end());
    joystick = NULL;
    pusher.close();
}

uint64_t EffectSet::now(void) const { return paused ? paused_at : kit_ticks(); }

void EffectSet::set_gain(DWORD value)
{
    Turn turn(turns);
    gain = value;
    update();
}
void EffectSet::center(bool on)
{
    Turn turn(turns);
    pusher.center(on);
}
void EffectSet::set_places(const ForceAxes &places)
{
    Turn turn(turns);
    pusher.where = places;
}
void EffectSet::acquire(bool as_exclusive)
{
    Turn turn(turns);
    exclusive = as_exclusive;
}
void EffectSet::button(DWORD offset, DWORD object, bool down)
{
    Turn turn(turns);
    for (Effect *effect : effects) effect->button(offset, object, down);
}
void EffectSet::unacquire(void)
{
    Turn turn(turns);
    stop_all();
    exclusive = false;
}

/* Keeps a push going that changes with time. With a virtual clock time only moves when the program does, and so do the pushes. */
static bool ticking;
static bool any_moves(void)
{
    for (const EffectSet *set : pushed) {
        for (const Effect *effect : set->effects) {
            if (!set->paused && effect->moves()) return true;
        }
    }
    return false;
}
static Uint32 SDLCALL tick(void *, SDL_TimerID, Uint32 interval)
{
    Turn turn(turns);
    for (EffectSet *set : pushed) set->update();
    ticking = any_moves();
    return ticking ? interval : 0;
}
static void keep_ticking(void)
{
    enum { EVERY = 4 };
    if (!ticking && !kit_clock_is_virtual() && any_moves()) ticking = SDL_AddTimer(EVERY, tick, NULL) != 0;
}

void EffectSet::update(void)
{
    Turn turn(turns);
    if (!joystick) return;
    if (pusher.is_open()) push();
    else shake();
}

void EffectSet::push(void)
{
    double x = 0, y = 0;
    bool quiet = paused || off || !exclusive, any = false;
    for (Effect *effect : effects) {
        effect->push(x, y, (double)gain / DI_FFNOMINALMAX, quiet);
        any |= effect->playing();
    }
    if (any && !quiet) pusher.push(x, y), keep_ticking();
    else pusher.let_go();
}

void EffectSet::shake(void)
{
    double heavy = 0, light = 0;
    uint64_t longest = 0;
    for (Effect *effect : effects) {
        effect->add(heavy, light);
        longest = std::max(longest, effect->left());
    }
    bool quiet = paused || off || !exclusive || !longest;
    auto strength = [&](double sum) { return quiet ? (Uint16)0 : (Uint16)(std::min(sum, 1.0) * gain / DI_FFNOMINALMAX * 65535); };
    Uint16 new_low = strength(heavy), new_high = strength(light);
    /* SDL stops the motors after the time it is told, so an effect ends on time even if the program never looks again. */
    enum { LONGEST = 60000, CLOSE = 16 };
    Uint32 length = (Uint32)std::clamp<uint64_t>(longest, 1, LONGEST);
    Uint64 end = SDL_GetTicks() + length;
    bool on_time = end <= until + (length == LONGEST ? LONGEST / 2 : CLOSE) && until <= end + CLOSE;
    if (new_low == low && new_high == high && (on_time || (!low && !high))) return;
    low = new_low, high = new_high, until = end;
    SDL_RumbleJoystick(joystick, low, high, length);
}

void EffectSet::stop_all(void)
{
    Turn turn(turns);
    for (Effect *effect : effects) effect->halt();
    update();
}

HRESULT EffectSet::command(DWORD what)
{
    Turn turn(turns);
    if (!exclusive) return DIERR_NOTEXCLUSIVEACQUIRED;
    auto go_on = [&] {
        if (!paused) return;
        for (Effect *effect : effects) effect->resumed(kit_ticks() - paused_at);
        paused = false;
    };
    switch (what) {
    case DISFFC_RESET: go_on(), stop_all(); return DI_OK;
    case DISFFC_STOPALL: stop_all(), go_on(); return DI_OK;
    case DISFFC_PAUSE:
        if (!paused) paused_at = kit_ticks();
        paused = true;
        break;
    case DISFFC_CONTINUE: go_on(); break;
    case DISFFC_SETACTUATORSON: off = false; break;
    case DISFFC_SETACTUATORSOFF: off = true; break;
    default: return DIERR_INVALIDPARAM;
    }
    update();
    return DI_OK;
}

DWORD EffectSet::state(void) const
{
    Turn turn(turns);
    bool any = false;
    for (Effect *effect : effects) any |= effect->playing();
    return (effects.empty() ? DIGFFS_EMPTY : 0u) | (any ? 0u : DIGFFS_STOPPED) | (paused ? DIGFFS_PAUSED : 0u) | (off ? DIGFFS_ACTUATORSOFF : DIGFFS_ACTUATORSON) | DIGFFS_POWERON;
}

HRESULT create_effect(const std::shared_ptr<EffectSet> &set, REFGUID guid, LPCDIEFFECT parameters, LPDIRECTINPUTEFFECT *out)
{
    const Kind *kind = kind_of(guid);
    if (!kind) return DIERR_DEVICENOTREG;
    Effect *effect = new Effect(set, *kind);
    if (parameters) {
        DWORD all = DIEP_ALLPARAMS;
        if (!parameters->rglDirection) all &= ~(DWORD)DIEP_DIRECTION;
        if (!parameters->cAxes || !parameters->rgdwAxes) all &= ~(DWORD)(DIEP_AXES | DIEP_DIRECTION);
        if (!parameters->lpvTypeSpecificParams) all &= ~(DWORD)DIEP_TYPESPECIFICPARAMS;
        HRESULT result = effect->SetParameters(parameters, all);
        if (FAILED(result)) return effect->Release(), result;
    }
    *out = effect;
    return DI_OK;
}

static DIEFFECTINFOA describe(const Kind &kind, bool pushes)
{
    enum : DWORD { SIDES = 0x800 | 0x1000 | 0x2000 | 0x4000 /* DIEFT_SATURATION, POSNEGCOEFFICIENTS, POSNEGSATURATION, DEADBAND */ };
    DIEFFECTINFOA info = {};
    info.dwSize = sizeof info, info.guid = *kind.guid, info.dwEffType = kind.type | (pushes && DIEFT_GETTYPE(kind.type) == DIEFT_CONDITION ? (DWORD)SIDES : 0);
    info.dwStaticParams = DIEP_ALLPARAMS, info.dwDynamicParams = CHANGEABLE;
    SDL_strlcpy(info.tszName, kind.name, sizeof info.tszName);
    return info;
}
HRESULT enum_effects(LPDIENUMEFFECTSCALLBACKA callback, LPVOID context, DWORD type, bool pushes)
{
    if (!callback) return DIERR_INVALIDPARAM;
    for (const Kind &kind : kinds) {
        if (DIEFT_GETTYPE(type) != DIEFT_ALL && DIEFT_GETTYPE(type) != DIEFT_GETTYPE(kind.type)) continue;
        DIEFFECTINFOA info = describe(kind, pushes);
        if (callback(&info, context) == DIENUM_STOP) break;
    }
    return DI_OK;
}
HRESULT effect_info(LPDIEFFECTINFOA info, REFGUID guid, bool pushes)
{
    const Kind *kind = kind_of(guid);
    if (!info || info->dwSize != sizeof *info) return DIERR_INVALIDPARAM;
    if (!kind) return DIERR_DEVICENOTREG;
    *info = describe(*kind, pushes);
    return DI_OK;
}
HRESULT enum_created(const EffectSet &set, LPDIENUMCREATEDEFFECTOBJECTSCALLBACK callback, LPVOID context)
{
    if (!callback) return DIERR_INVALIDPARAM;
    for (Effect *effect : std::vector<Effect *>(set.effects)) { /* the callback may let go of them */
        if (callback(effect, context) == DIENUM_STOP) break;
    }
    return DI_OK;
}
