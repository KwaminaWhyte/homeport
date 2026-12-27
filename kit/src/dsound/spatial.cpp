/* 3D sound by Microsoft's documented model: loudness falls with distance beyond the minimum, sounds have cones,
 * and moving ones change pitch. Two loudspeakers stand for left and right of the listener. */
#include "spatial.h"

#include <atomic>
#include <algorithm>
#include <math.h>
#include <mutex>
#include <vector>

static const float SOUND_SPEED = 343.0f; /* metres in a second */
static const float NEAR_SIDE = 0.9f;     /* the far ear still hears a sound that is straight to one side */

static float dot(const D3DVECTOR &a, const D3DVECTOR &b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static D3DVECTOR minus(const D3DVECTOR &a, const D3DVECTOR &b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
static D3DVECTOR unit(const D3DVECTOR &a)
{
    float length = sqrtf(dot(a, a));
    return length > 0 ? D3DVECTOR{a.x / length, a.y / length, a.z / length} : D3DVECTOR{0, 0, 0};
}
static D3DVECTOR cross(const D3DVECTOR &a, const D3DVECTOR &b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }

static float cone_decibels(const DS3DBUFFER &sound, const D3DVECTOR &to_listener)
{
    float half_inside = (float)sound.dwInsideConeAngle / 2, half_outside = (float)sound.dwOutsideConeAngle / 2;
    if (half_inside >= 180) return 0;
    float angle = acosf(std::clamp(dot(unit(sound.vConeOrientation), to_listener), -1.0f, 1.0f)) * 57.29578f;
    if (angle <= half_inside) return 0;
    float outside = (float)sound.lConeOutsideVolume / 100;
    return angle >= half_outside ? outside : outside * (angle - half_inside) / (half_outside - half_inside);
}

Heard kit_heard(const DS3DLISTENER &listener, const DS3DBUFFER &sound, bool mute_when_far)
{
    Heard heard;
    if (sound.dwMode == DS3DMODE_DISABLE) return heard;
    bool relative = sound.dwMode == DS3DMODE_HEADRELATIVE;
    D3DVECTOR away = relative ? sound.vPosition : minus(sound.vPosition, listener.vPosition);
    float distance = sqrtf(dot(away, away));
    D3DVECTOR direction = unit(away), right = relative ? D3DVECTOR{1, 0, 0} : unit(cross(listener.vOrientTop, listener.vOrientFront));

    float decibels = 0, nearest = std::max(sound.flMinDistance, 1e-6f), measured = std::clamp(distance, nearest, std::max(sound.flMaxDistance, nearest));
    float ratio = nearest / (nearest + listener.flRolloffFactor * (measured - nearest));
    decibels = 20 * log10f(std::max(ratio, 1e-5f));
    decibels += cone_decibels(sound, {-direction.x, -direction.y, -direction.z});
    heard.volume = mute_when_far && distance > sound.flMaxDistance ? DSBVOLUME_MIN : std::max((LONG)(decibels * 100), (LONG)DSBVOLUME_MIN);

    float side = dot(direction, right) * NEAR_SIDE;
    heard.pan = (LONG)(1000 * log10f((1 + side) / (1 - side)));

    D3DVECTOR none = {0, 0, 0}, ear = relative ? none : listener.vVelocity;
    float metres = listener.flDistanceFactor * listener.flDopplerFactor, limit = SOUND_SPEED * 0.9f;
    /* Speeds towards the listener's side of the line from the sound to the listener. */
    float ear_speed = std::clamp(-dot(ear, direction) * metres, -limit, limit);
    float sound_speed = std::clamp(-dot(sound.vVelocity, direction) * metres, -limit, limit);
    heard.pitch = (SOUND_SPEED - ear_speed) / (SOUND_SPEED - sound_speed);
    return heard;
}

/* Never destroyed: a program may let go of its sounds while it exits. */
static std::recursive_mutex &guard = *new std::recursive_mutex;
static std::vector<SoundPlace *> &places = *new std::vector<SoundPlace *>;
static const DS3DLISTENER START = {sizeof(DS3DLISTENER), {0, 0, 0}, {0, 0, 0}, {0, 0, 1}, {0, 1, 0}, 1, 1, 1};
static DS3DLISTENER listener_now = START, listener_later = START;
#define LOCKED std::lock_guard<std::recursive_mutex> locked(guard)

/* Buffers */

SoundPlace::SoundPlace(IUnknown *owner, Placed &sound) : owner_(owner), sound_(sound)
{
    now_ = later_ = {sizeof(DS3DBUFFER), {0, 0, 0}, {0, 0, 0}, DS3D_DEFAULTCONEANGLE, DS3D_DEFAULTCONEANGLE, {0, 0, 1}, DS3D_DEFAULTCONEOUTSIDEVOLUME,
                     DS3D_DEFAULTMINDISTANCE, DS3D_DEFAULTMAXDISTANCE, DS3DMODE_NORMAL};
    LOCKED;
    places.push_back(this);
}

SoundPlace::~SoundPlace()
{
    LOCKED;
    places.erase(std::find(places.begin(), places.end(), this));
}

Heard SoundPlace::heard(bool mute_when_far) const
{
    LOCKED;
    return kit_heard(listener_now, now_, mute_when_far);
}

void SoundPlace::commit()
{
    LOCKED;
    now_ = later_;
    sound_.place_changed();
}

HRESULT SoundPlace::applied(DWORD apply)
{
    if (apply == DS3D_IMMEDIATE) commit();
    return DS_OK;
}

#define GIVE(out, value) (out ? (*out = value, DS_OK) : DSERR_INVALIDPARAM)

STDMETHODIMP SoundPlace::GetAllParameters(LPDS3DBUFFER out) { return out && out->dwSize >= sizeof now_ ? (*out = now_, DS_OK) : DSERR_INVALIDPARAM; }
STDMETHODIMP SoundPlace::GetConeAngles(LPDWORD inside, LPDWORD outside)
{
    if (!inside || !outside) return DSERR_INVALIDPARAM;
    *inside = now_.dwInsideConeAngle, *outside = now_.dwOutsideConeAngle;
    return DS_OK;
}
STDMETHODIMP SoundPlace::GetConeOrientation(D3DVECTOR *out) { return GIVE(out, now_.vConeOrientation); }
STDMETHODIMP SoundPlace::GetConeOutsideVolume(LPLONG out) { return GIVE(out, now_.lConeOutsideVolume); }
STDMETHODIMP SoundPlace::GetMaxDistance(D3DVALUE *out) { return GIVE(out, now_.flMaxDistance); }
STDMETHODIMP SoundPlace::GetMinDistance(D3DVALUE *out) { return GIVE(out, now_.flMinDistance); }
STDMETHODIMP SoundPlace::GetMode(LPDWORD out) { return GIVE(out, now_.dwMode); }
STDMETHODIMP SoundPlace::GetPosition(D3DVECTOR *out) { return GIVE(out, now_.vPosition); }
STDMETHODIMP SoundPlace::GetVelocity(D3DVECTOR *out) { return GIVE(out, now_.vVelocity); }

STDMETHODIMP SoundPlace::SetAllParameters(LPCDS3DBUFFER in, DWORD apply)
{
    bool good = in && in->dwSize >= sizeof *in && in->dwInsideConeAngle <= in->dwOutsideConeAngle && in->dwOutsideConeAngle <= 360 &&
                in->lConeOutsideVolume <= 0 && in->lConeOutsideVolume >= DSBVOLUME_MIN && in->flMinDistance > 0 && in->dwMode <= DS3DMODE_DISABLE;
    if (!good) return DSERR_INVALIDPARAM;
    later_ = *in;
    return applied(apply);
}
STDMETHODIMP SoundPlace::SetConeAngles(DWORD inside, DWORD outside, DWORD apply)
{
    if (inside > outside || outside > 360) return DSERR_INVALIDPARAM;
    later_.dwInsideConeAngle = inside, later_.dwOutsideConeAngle = outside;
    return applied(apply);
}
STDMETHODIMP SoundPlace::SetConeOrientation(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD apply) { return later_.vConeOrientation = {x, y, z}, applied(apply); }
STDMETHODIMP SoundPlace::SetConeOutsideVolume(LONG volume, DWORD apply)
{
    if (volume > 0 || volume < DSBVOLUME_MIN) return DSERR_INVALIDPARAM;
    return later_.lConeOutsideVolume = volume, applied(apply);
}
STDMETHODIMP SoundPlace::SetMaxDistance(D3DVALUE distance, DWORD apply) { return later_.flMaxDistance = distance, applied(apply); }
STDMETHODIMP SoundPlace::SetMinDistance(D3DVALUE distance, DWORD apply)
{
    if (!(distance > 0)) return DSERR_INVALIDPARAM;
    return later_.flMinDistance = distance, applied(apply);
}
STDMETHODIMP SoundPlace::SetMode(DWORD mode, DWORD apply)
{
    if (mode > DS3DMODE_DISABLE) return DSERR_INVALIDPARAM;
    return later_.dwMode = mode, applied(apply);
}
STDMETHODIMP SoundPlace::SetPosition(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD apply) { return later_.vPosition = {x, y, z}, applied(apply); }
STDMETHODIMP SoundPlace::SetVelocity(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD apply) { return later_.vVelocity = {x, y, z}, applied(apply); }

/* The listener. There is one, and like the primary buffer it belongs to the sound card and stays. */

class Listener final : public IDirectSound3DListener {
  public:
    explicit Listener(IUnknown *owner) : owner_(owner) {}
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override { return owner_->QueryInterface(iid, out); }
    STDMETHODIMP_(ULONG) AddRef() override { return ++references_; }
    STDMETHODIMP_(ULONG) Release() override
    {
        return references_ ? --references_ : 0;
    }
    STDMETHODIMP GetAllParameters(LPDS3DLISTENER out) override { return out && out->dwSize >= sizeof *out ? (*out = listener_now, DS_OK) : DSERR_INVALIDPARAM; }
    STDMETHODIMP GetDistanceFactor(D3DVALUE *out) override { return GIVE(out, listener_now.flDistanceFactor); }
    STDMETHODIMP GetDopplerFactor(D3DVALUE *out) override { return GIVE(out, listener_now.flDopplerFactor); }
    STDMETHODIMP GetOrientation(D3DVECTOR *front, D3DVECTOR *top) override
    {
        if (!front || !top) return DSERR_INVALIDPARAM;
        *front = listener_now.vOrientFront, *top = listener_now.vOrientTop;
        return DS_OK;
    }
    STDMETHODIMP GetPosition(D3DVECTOR *out) override { return GIVE(out, listener_now.vPosition); }
    STDMETHODIMP GetRolloffFactor(D3DVALUE *out) override { return GIVE(out, listener_now.flRolloffFactor); }
    STDMETHODIMP GetVelocity(D3DVECTOR *out) override { return GIVE(out, listener_now.vVelocity); }
    STDMETHODIMP SetAllParameters(LPCDS3DLISTENER in, DWORD apply) override
    {
        if (!in || in->dwSize < sizeof *in || !(in->flDistanceFactor > 0) || in->flRolloffFactor < 0 || in->flDopplerFactor < 0) return DSERR_INVALIDPARAM;
        return listener_later = *in, applied(apply);
    }
    STDMETHODIMP SetDistanceFactor(D3DVALUE factor, DWORD apply) override
    {
        if (!(factor > 0)) return DSERR_INVALIDPARAM;
        return listener_later.flDistanceFactor = factor, applied(apply);
    }
    STDMETHODIMP SetDopplerFactor(D3DVALUE factor, DWORD apply) override
    {
        if (factor < DS3D_MINDOPPLERFACTOR || factor > DS3D_MAXDOPPLERFACTOR) return DSERR_INVALIDPARAM;
        return listener_later.flDopplerFactor = factor, applied(apply);
    }
    STDMETHODIMP SetOrientation(D3DVALUE x, D3DVALUE y, D3DVALUE z, D3DVALUE top_x, D3DVALUE top_y, D3DVALUE top_z, DWORD apply) override
    {
        listener_later.vOrientFront = {x, y, z}, listener_later.vOrientTop = {top_x, top_y, top_z};
        return applied(apply);
    }
    STDMETHODIMP SetPosition(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD apply) override { return listener_later.vPosition = {x, y, z}, applied(apply); }
    STDMETHODIMP SetRolloffFactor(D3DVALUE factor, DWORD apply) override
    {
        if (factor < DS3D_MINROLLOFFFACTOR || factor > DS3D_MAXROLLOFFFACTOR) return DSERR_INVALIDPARAM;
        return listener_later.flRolloffFactor = factor, applied(apply);
    }
    STDMETHODIMP SetVelocity(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD apply) override { return listener_later.vVelocity = {x, y, z}, applied(apply); }
    /* Everything set with DS3D_DEFERRED since the last time takes effect together. */
    STDMETHODIMP CommitDeferredSettings() override
    {
        LOCKED;
        listener_now = listener_later;
        for (SoundPlace *place : places) place->commit();
        return DS_OK;
    }

  private:
    HRESULT applied(DWORD apply)
    {
        LOCKED;
        if (apply != DS3D_IMMEDIATE) return DS_OK;
        listener_now = listener_later;
        for (SoundPlace *place : places) place->listener_changed();
        return DS_OK;
    }
    IUnknown *owner_;
    std::atomic<ULONG> references_{0};
};

IDirectSound3DListener *new_sound_listener(IUnknown *owner)
{
    static Listener *only = new Listener(owner);
    only->AddRef();
    return only;
}
