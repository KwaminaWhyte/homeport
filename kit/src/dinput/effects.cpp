/* DirectInput's effects, played on a controller's two motors: slow shaking on the heavy one, fast on the light one. */
#include "effects.h"

#include "../window/clock.h"

#include <algorithm>
#include <atomic>
#include <math.h>
#include <string.h>

enum : DWORD { ENVELOPES = DIEFT_FFATTACK | DIEFT_FFFADE, CHANGEABLE = DIEP_ALLPARAMS & ~(DWORD)(DIEP_TRIGGERBUTTON | DIEP_TRIGGERREPEATINTERVAL) };

static const struct Kind { const GUID *guid; DWORD type, size; const char *name; } kinds[] = {
    {&GUID_ConstantForce, DIEFT_CONSTANTFORCE | ENVELOPES, sizeof(DICONSTANTFORCE), "Constant Force"},
    {&GUID_RampForce, DIEFT_RAMPFORCE | ENVELOPES, sizeof(DIRAMPFORCE), "Ramp Force"},
    {&GUID_Square, DIEFT_PERIODIC | ENVELOPES, sizeof(DIPERIODIC), "Square Wave"},
    {&GUID_Sine, DIEFT_PERIODIC | ENVELOPES, sizeof(DIPERIODIC), "Sine Wave"},
    {&GUID_Triangle, DIEFT_PERIODIC | ENVELOPES, sizeof(DIPERIODIC), "Triangle Wave"},
    {&GUID_SawtoothUp, DIEFT_PERIODIC | ENVELOPES, sizeof(DIPERIODIC), "Sawtooth Up Wave"},
    {&GUID_SawtoothDown, DIEFT_PERIODIC | ENVELOPES, sizeof(DIPERIODIC), "Sawtooth Down Wave"},
    /* These push back when the stick moves. There is nothing to push with, so they play without being felt. */
    {&GUID_Spring, DIEFT_CONDITION, sizeof(DICONDITION), "Spring"},
    {&GUID_Damper, DIEFT_CONDITION, sizeof(DICONDITION), "Damper"},
    {&GUID_Inertia, DIEFT_CONDITION, sizeof(DICONDITION), "Inertia"},
    {&GUID_Friction, DIEFT_CONDITION, sizeof(DICONDITION), "Friction"}};

static const Kind *kind_of(REFGUID guid)
{
    for (const Kind &kind : kinds) {
        if (*kind.guid == guid) return &kind;
    }
    return NULL;
}

class Effect final : public IDirectInputEffect {
  public:
    Effect(std::shared_ptr<EffectSet> set, const Kind &kind) : set_(std::move(set)), kind_(kind) { set_->effects.push_back(this); }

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
        if (!from || from->dwSize < FIELD_OFFSET(DIEFFECT, dwStartDelay)) return DIERR_INVALIDPARAM;
        if (flags & DIEP_AXES && (!axes_.empty() || !from->cAxes || !from->rgdwAxes)) return axes_.empty() ? DIERR_INVALIDPARAM : DIERR_ALREADYINITIALIZED;
        if (flags & DIEP_DIRECTION && (!from->rglDirection || (!axes_.empty() && from->cAxes != axes_.size()))) return DIERR_INVALIDPARAM;
        if (flags & DIEP_ENVELOPE && from->lpEnvelope && from->lpEnvelope->dwSize != sizeof(DIENVELOPE)) return DIERR_INVALIDPARAM;
        if (flags & DIEP_TYPESPECIFICPARAMS) {
            DWORD size = from->cbTypeSpecificParams;
            bool fits = DIEFT_GETTYPE(kind_.type) == DIEFT_CONDITION ? size && size % kind_.size == 0 : size == kind_.size;
            if (!fits || !from->lpvTypeSpecificParams) return DIERR_INVALIDPARAM;
            own_.assign((const LONG *)from->lpvTypeSpecificParams, (const LONG *)from->lpvTypeSpecificParams + size / sizeof(LONG));
        }
        if (flags & DIEP_DURATION) duration_ = from->dwDuration;
        if (flags & DIEP_SAMPLEPERIOD) sample_ = from->dwSamplePeriod;
        if (flags & DIEP_GAIN) gain_ = std::min(from->dwGain, (DWORD)DI_FFNOMINALMAX);
        if (flags & DIEP_TRIGGERBUTTON) trigger_ = from->dwTriggerButton;
        if (flags & DIEP_TRIGGERREPEATINTERVAL) repeat_ = from->dwTriggerRepeatInterval;
        if (flags & DIEP_AXES) axes_.assign(from->rgdwAxes, from->rgdwAxes + from->cAxes), how_ = (how_ & ~3u) | (from->dwFlags & 3);
        if (flags & DIEP_DIRECTION) direction_.assign(from->rglDirection, from->rglDirection + from->cAxes), how_ = (how_ & 3u) | (from->dwFlags & 0x70);
        if (flags & DIEP_ENVELOPE) envelope_ = from->lpEnvelope ? *from->lpEnvelope : DIENVELOPE{};
        if (flags & DIEP_STARTDELAY && from->dwSize >= sizeof *from) delay_ = from->dwStartDelay;
        if (flags & DIEP_START) return Start(1, 0);
        set_->update();
        return DI_OK;
    }

    STDMETHODIMP GetParameters(LPDIEFFECT to, DWORD flags) override
    {
        if (!to || to->dwSize < FIELD_OFFSET(DIEFFECT, dwStartDelay)) return DIERR_INVALIDPARAM;
        HRESULT result = DI_OK;
        if (flags & DIEP_DURATION) to->dwDuration = duration_;
        if (flags & DIEP_SAMPLEPERIOD) to->dwSamplePeriod = sample_;
        if (flags & DIEP_GAIN) to->dwGain = gain_;
        if (flags & DIEP_TRIGGERBUTTON) to->dwTriggerButton = trigger_;
        if (flags & DIEP_TRIGGERREPEATINTERVAL) to->dwTriggerRepeatInterval = repeat_;
        if (flags & (DIEP_AXES | DIEP_DIRECTION)) {
            bool room = to->cAxes >= axes_.size();
            to->cAxes = (DWORD)axes_.size();
            to->dwFlags = how_;
            if (!room) result = DIERR_MOREDATA;
            if (room && flags & DIEP_AXES && to->rgdwAxes) std::copy(axes_.begin(), axes_.end(), to->rgdwAxes);
            if (room && flags & DIEP_DIRECTION && to->rglDirection) std::copy(direction_.begin(), direction_.end(), to->rglDirection);
        }
        if (flags & DIEP_ENVELOPE && to->lpEnvelope) {
            *to->lpEnvelope = envelope_;
            to->lpEnvelope->dwSize = sizeof(DIENVELOPE);
        }
        if (flags & DIEP_TYPESPECIFICPARAMS) {
            DWORD size = (DWORD)(own_.size() * sizeof(LONG));
            bool room = to->cbTypeSpecificParams >= size;
            to->cbTypeSpecificParams = size;
            if (!room) result = DIERR_MOREDATA;
            else if (size) memcpy(to->lpvTypeSpecificParams, own_.data(), size);
        }
        if (flags & DIEP_STARTDELAY && to->dwSize >= sizeof *to) to->dwStartDelay = delay_;
        return result;
    }

    STDMETHODIMP Start(DWORD iterations, DWORD flags) override
    {
        if (!complete()) return DIERR_INCOMPLETEEFFECT;
        if (!set_->joystick || !set_->exclusive) return DIERR_NOTEXCLUSIVEACQUIRED;
        if (flags & DIES_SOLO) set_->stop_all();
        if (!iterations) return Stop();
        playing_ = true, began_ = kit_ticks(), times_ = iterations;
        set_->update();
        return DI_OK;
    }
    STDMETHODIMP Stop() override
    {
        if (!set_->joystick || !set_->exclusive) return DIERR_NOTEXCLUSIVEACQUIRED;
        playing_ = false;
        set_->update();
        return DI_OK;
    }
    STDMETHODIMP GetEffectStatus(LPDWORD flags) override
    {
        if (!flags) return DIERR_INVALIDPARAM;
        *flags = playing() ? DIEGES_PLAYING : 0;
        return DI_OK;
    }
    STDMETHODIMP Download() override { return !complete() ? DIERR_INCOMPLETEEFFECT : set_->exclusive ? DI_OK : DIERR_NOTEXCLUSIVEACQUIRED; }
    STDMETHODIMP Unload() override
    {
        playing_ = false;
        set_->update();
        return DI_OK;
    }
    STDMETHODIMP Escape(LPDIEFFESCAPE) override { return DIERR_UNSUPPORTED; }

    void halt() { playing_ = false; }

    /* Milliseconds until it ends, from 0. UINT64_MAX: it goes on until it is stopped. */
    uint64_t left() const
    {
        if (!playing_) return 0;
        if (duration_ == INFINITE || times_ == INFINITE) return UINT64_MAX;
        uint64_t end = began_ + delay_ / 1000 + (uint64_t)duration_ * times_ / 1000, now = kit_ticks();
        return end > now ? end - now : 0;
    }
    bool playing() { return playing_ = left() != 0; }

    /* Adds how strongly it shakes now, 1 being all that the motors can do. */
    void add(double &low, double &high)
    {
        if (!playing()) return;
        double at = (double)(kit_ticks() - began_) * 1000 - delay_; /* microseconds */
        if (at < 0) return;
        bool endless = duration_ == INFINITE;
        if (!endless && duration_) at = fmod(at, duration_);
        double level = 0, period = 1e6;
        switch (DIEFT_GETTYPE(kind_.type)) {
        case DIEFT_CONSTANTFORCE: level = abs(own_[0]); break;
        case DIEFT_RAMPFORCE: level = fabs(own_[0] + (endless || !duration_ ? 0 : (own_[1] - own_[0]) * at / duration_)); break;
        case DIEFT_PERIODIC: level = abs(own_[0]) + abs(own_[1]), period = own_[3]; break;
        default: return;
        }
        if (envelope_.dwAttackTime && at < envelope_.dwAttackTime) level = envelope_.dwAttackLevel + (level - envelope_.dwAttackLevel) * at / envelope_.dwAttackTime;
        double before_end = endless ? INFINITY : duration_ - at;
        if (envelope_.dwFadeTime && before_end < envelope_.dwFadeTime) level = envelope_.dwFadeLevel + (level - envelope_.dwFadeLevel) * before_end / envelope_.dwFadeTime;
        level = std::min(level, (double)DI_FFNOMINALMAX) / DI_FFNOMINALMAX * gain_ / DI_FFNOMINALMAX;
        (period < 50000 ? high : low) += level;
    }

  private:
    ~Effect()
    {
        set_->effects.erase(std::find(set_->effects.begin(), set_->effects.end(), this));
        if (playing_) set_->update();
    }
    bool complete() const { return !own_.empty() && !axes_.empty() && !direction_.empty(); }

    std::atomic<ULONG> references_{1};
    std::shared_ptr<EffectSet> set_;
    const Kind &kind_;
    std::vector<DWORD> axes_;
    std::vector<LONG> direction_, own_; /* own_: the numbers that only this kind of effect has */
    DIENVELOPE envelope_ = {};
    DWORD duration_ = INFINITE, sample_ = 0, gain_ = DI_FFNOMINALMAX, trigger_ = DIEB_NOTRIGGER, repeat_ = 0, delay_ = 0, how_ = 0, times_ = 1;
    uint64_t began_ = 0;
    bool playing_ = false;
};

void EffectSet::update(void)
{
    if (!joystick) return;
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
    for (Effect *effect : effects) effect->halt();
    update();
}

HRESULT EffectSet::command(DWORD what)
{
    if (!exclusive) return DIERR_NOTEXCLUSIVEACQUIRED;
    switch (what) {
    case DISFFC_RESET:
        paused = false;
        [[fallthrough]];
    case DISFFC_STOPALL: stop_all(); return DI_OK;
    case DISFFC_PAUSE: paused = true; break;
    case DISFFC_CONTINUE: paused = false; break;
    case DISFFC_SETACTUATORSON: off = false; break;
    case DISFFC_SETACTUATORSOFF: off = true; break;
    default: return DIERR_INVALIDPARAM;
    }
    update();
    return DI_OK;
}

DWORD EffectSet::state(void) const
{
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

static DIEFFECTINFOA describe(const Kind &kind)
{
    DIEFFECTINFOA info = {};
    info.dwSize = sizeof info, info.guid = *kind.guid, info.dwEffType = kind.type;
    info.dwStaticParams = DIEP_ALLPARAMS, info.dwDynamicParams = CHANGEABLE;
    SDL_strlcpy(info.tszName, kind.name, sizeof info.tszName);
    return info;
}
HRESULT enum_effects(LPDIENUMEFFECTSCALLBACKA callback, LPVOID context, DWORD type)
{
    if (!callback) return DIERR_INVALIDPARAM;
    for (const Kind &kind : kinds) {
        if (DIEFT_GETTYPE(type) != DIEFT_ALL && DIEFT_GETTYPE(type) != DIEFT_GETTYPE(kind.type)) continue;
        DIEFFECTINFOA info = describe(kind);
        if (callback(&info, context) == DIENUM_STOP) break;
    }
    return DI_OK;
}
HRESULT effect_info(LPDIEFFECTINFOA info, REFGUID guid)
{
    const Kind *kind = kind_of(guid);
    if (!info || info->dwSize != sizeof *info) return DIERR_INVALIDPARAM;
    if (!kind) return DIERR_DEVICENOTREG;
    *info = describe(*kind);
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
