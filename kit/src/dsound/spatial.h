/* 3D sound: where a buffer is, where the listener is, and what that does to its loudness, side and pitch. */
#ifndef KIT_DSOUND_SPATIAL_H
#define KIT_DSOUND_SPATIAL_H

#include <dsound.h>

struct Heard {
    LONG volume = 0; /* hundredths of a decibel, 0 or less */
    LONG pan = 0;
    float pitch = 1;
};

Heard kit_heard(const DS3DLISTENER &listener, const DS3DBUFFER &sound, bool mute_when_far);

/* The buffer, told when the place it should be heard from has changed. */
struct Placed {
    virtual void place_changed() = 0;
};

/* A buffer's IDirectSound3DBuffer. It lives and counts as part of the buffer. */
class SoundPlace final : public IDirectSound3DBuffer {
  public:
    SoundPlace(IUnknown *owner, Placed &sound);
    ~SoundPlace();
    void copy(const SoundPlace &from) { now_ = later_ = from.now_; }
    Heard heard(bool mute_when_far) const;
    void commit();
    void listener_changed() { sound_.place_changed(); }

    STDMETHODIMP QueryInterface(REFIID iid, void **out) override { return owner_->QueryInterface(iid, out); }
    STDMETHODIMP_(ULONG) AddRef() override { return owner_->AddRef(); }
    STDMETHODIMP_(ULONG) Release() override { return owner_->Release(); }
    STDMETHODIMP GetAllParameters(LPDS3DBUFFER parameters) override;
    STDMETHODIMP GetConeAngles(LPDWORD inside, LPDWORD outside) override;
    STDMETHODIMP GetConeOrientation(D3DVECTOR *orientation) override;
    STDMETHODIMP GetConeOutsideVolume(LPLONG volume) override;
    STDMETHODIMP GetMaxDistance(D3DVALUE *distance) override;
    STDMETHODIMP GetMinDistance(D3DVALUE *distance) override;
    STDMETHODIMP GetMode(LPDWORD mode) override;
    STDMETHODIMP GetPosition(D3DVECTOR *position) override;
    STDMETHODIMP GetVelocity(D3DVECTOR *velocity) override;
    STDMETHODIMP SetAllParameters(LPCDS3DBUFFER parameters, DWORD apply) override;
    STDMETHODIMP SetConeAngles(DWORD inside, DWORD outside, DWORD apply) override;
    STDMETHODIMP SetConeOrientation(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD apply) override;
    STDMETHODIMP SetConeOutsideVolume(LONG volume, DWORD apply) override;
    STDMETHODIMP SetMaxDistance(D3DVALUE distance, DWORD apply) override;
    STDMETHODIMP SetMinDistance(D3DVALUE distance, DWORD apply) override;
    STDMETHODIMP SetMode(DWORD mode, DWORD apply) override;
    STDMETHODIMP SetPosition(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD apply) override;
    STDMETHODIMP SetVelocity(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD apply) override;

  private:
    HRESULT applied(DWORD apply);
    IUnknown *owner_;
    Placed &sound_;
    DS3DBUFFER now_, later_;
};

/* The primary buffer's IDirectSound3DListener. There is one listener, whoever asks. */
IDirectSound3DListener *new_sound_listener(IUnknown *owner);

#endif
