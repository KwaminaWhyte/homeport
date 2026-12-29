/* What the kit's own effects share: the COM part, the checks of formats, and parameters that change between passes. */
#ifndef KIT_XAUDIO2_EFFECT_H
#define KIT_XAUDIO2_EFFECT_H

#include <xapo.h>
#include <xaudio2.h>

#include <atomic>
#include <cstring>
#include <mutex>
#include <vector>

namespace xaudio2 {

class OwnEffect : public IXAPO, public IXAPOParameters {
  public:
    /* widens: may put mono or stereo out as 5.1, as the reverb does */
    OwnEffect(REFCLSID clsid, const char *name, bool widens = false) : clsid(clsid), name(name), widens(widens) {}

    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (iid == IID_IUnknown || iid == IID_IXAPO_7 || iid == IID_IXAPO_8) *out = static_cast<IXAPO *>(this);
        else if (iid == IID_IXAPOParameters_7 || iid == IID_IXAPOParameters_8) *out = static_cast<IXAPOParameters *>(this);
        else return E_NOINTERFACE;
        ++references;
        return S_OK;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return ++references; }
    STDMETHODIMP_(ULONG) Release() override
    {
        const ULONG left = --references;
        if (!left) delete this;
        return left;
    }
    STDMETHODIMP GetRegistrationProperties(XAPO_REGISTRATION_PROPERTIES **out) override
    {
        if (!out) return E_INVALIDARG;
        auto about = static_cast<XAPO_REGISTRATION_PROPERTIES *>(CoTaskMemAlloc(sizeof(XAPO_REGISTRATION_PROPERTIES)));
        if (!(*out = about)) return E_OUTOFMEMORY;
        *about = {};
        about->clsid = clsid, about->MajorVersion = 1;
        for (size_t i = 0; name[i]; ++i) about->FriendlyName[i] = (WCHAR)name[i];
        about->Flags = XAPO_FLAG_FRAMERATE_MUST_MATCH | XAPO_FLAG_BITSPERSAMPLE_MUST_MATCH | XAPO_FLAG_BUFFERCOUNT_MUST_MATCH | XAPO_FLAG_INPLACE_SUPPORTED;
        if (!widens) about->Flags |= XAPO_FLAG_CHANNELS_MUST_MATCH;
        about->MinInputBufferCount = about->MaxInputBufferCount = about->MinOutputBufferCount = about->MaxOutputBufferCount = 1;
        return S_OK;
    }
    STDMETHODIMP IsInputFormatSupported(const WAVEFORMATEX *out, const WAVEFORMATEX *in, WAVEFORMATEX **instead) override { return check(in, out, out, instead); }
    STDMETHODIMP IsOutputFormatSupported(const WAVEFORMATEX *in, const WAVEFORMATEX *out, WAVEFORMATEX **instead) override { return check(in, out, in, instead); }
    STDMETHODIMP Initialize(const void *data, UINT32 bytes) override { return set(data, bytes) ? S_OK : E_INVALIDARG; }
    STDMETHODIMP_(void) Reset() override { reset(); }
    STDMETHODIMP LockForProcess(UINT32 ins, const XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS *in, UINT32 outs, const XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS *out) override
    {
        if (ins != 1 || outs != 1 || !in || !out) return E_INVALIDARG;
        if (FAILED(check(in->pFormat, out->pFormat, nullptr, nullptr))) return XAPO_E_FORMAT_UNSUPPORTED;
        channels = in->pFormat->nChannels, out_channels = out->pFormat->nChannels, rate = in->pFormat->nSamplesPerSec;
        prepare();
        reset();
        return S_OK;
    }
    STDMETHODIMP_(void) UnlockForProcess() override {}
    STDMETHODIMP_(void) Process(UINT32, const XAPO_PROCESS_BUFFER_PARAMETERS *in, UINT32, XAPO_PROCESS_BUFFER_PARAMETERS *out, BOOL enabled) override
    {
        std::lock_guard<std::mutex> hold(guard);
        const size_t frames = in->ValidFrameCount;
        const auto from = static_cast<const float *>(in->pBuffer);
        const auto to = static_cast<float *>(out->pBuffer);
        const bool sound = in->BufferFlags == XAPO_BUFFER_VALID;
        out->ValidFrameCount = in->ValidFrameCount;
        silence.assign(sound ? 0 : frames * channels, 0);
        const bool heard = enabled ? process(sound ? from : silence.data(), to, frames, sound) : pass(sound ? from : silence.data(), to, frames) && sound;
        out->BufferFlags = heard ? XAPO_BUFFER_VALID : XAPO_BUFFER_SILENT;
    }
    STDMETHODIMP_(UINT32) CalcInputFrames(UINT32 frames) override { return frames; }
    STDMETHODIMP_(UINT32) CalcOutputFrames(UINT32 frames) override { return frames; }
    STDMETHODIMP_(void) SetParameters(const void *data, UINT32 bytes) override
    {
        std::lock_guard<std::mutex> hold(guard);
        set(data, bytes);
    }
    STDMETHODIMP_(void) GetParameters(void *data, UINT32 bytes) override
    {
        std::lock_guard<std::mutex> hold(guard);
        get(data, bytes);
    }

  protected:
    virtual ~OwnEffect() {}
    /* True when there is something to hear. from and to may be the same buffer when the channels are the same. */
    virtual bool process(const float *from, float *to, size_t frames, bool sound) = 0;
    virtual void prepare() {}
    virtual void reset() {}
    virtual bool set(const void *data, UINT32 bytes) = 0; /* false when it is not a good set of them */
    virtual void get(void *data, UINT32 bytes) = 0;

    /* As it came; a channel more than there are gets nothing, and mono goes to the front pair. */
    bool pass(const float *from, float *to, size_t frames)
    {
        if (channels == out_channels) {
            if (from != to) std::memmove(to, from, frames * channels * sizeof(float));
            return true;
        }
        for (size_t i = 0; i < frames; ++i) {
            for (uint32_t c = 0; c < out_channels; ++c) to[i * out_channels + c] = c < channels ? from[i * channels + c] : channels == 1 && c == 1 ? from[i] : 0;
        }
        return true;
    }

    uint32_t channels = 0, out_channels = 0, rate = 0;

  private:
    HRESULT check(const WAVEFORMATEX *in, const WAVEFORMATEX *out, const WAVEFORMATEX *good, WAVEFORMATEX **instead) const
    {
        const auto plain = [](const WAVEFORMATEX *f) {
            if (!f || f->wBitsPerSample != 32 || !f->nChannels || f->nChannels > XAPO_MAX_CHANNELS || f->nSamplesPerSec < XAPO_MIN_FRAMERATE || f->nSamplesPerSec > XAPO_MAX_FRAMERATE) return false;
            return f->wFormatTag == WAVE_FORMAT_IEEE_FLOAT || (f->wFormatTag == WAVE_FORMAT_EXTENSIBLE && reinterpret_cast<const WAVEFORMATEXTENSIBLE *>(f)->SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT);
        };
        const bool fits = plain(in) && plain(out) && in->nSamplesPerSec == out->nSamplesPerSec
            && (in->nChannels == out->nChannels || (widens && in->nChannels <= 2 && out->nChannels == 6));
        if (fits) return S_OK;
        if (instead && good) {
            *instead = static_cast<WAVEFORMATEX *>(CoTaskMemAlloc(sizeof(WAVEFORMATEX)));
            if (*instead) {
                **instead = *good;
                (*instead)->wFormatTag = WAVE_FORMAT_IEEE_FLOAT, (*instead)->wBitsPerSample = 32, (*instead)->cbSize = 0;
                (*instead)->nBlockAlign = (WORD)(good->nChannels * 4), (*instead)->nAvgBytesPerSec = good->nSamplesPerSec * good->nChannels * 4;
            }
        }
        return XAPO_E_FORMAT_UNSUPPORTED;
    }

    const GUID clsid;
    const char *const name;
    const bool widens;
    std::atomic<ULONG> references{1};
    std::mutex guard;
    std::vector<float> silence;
};

/* Parameters of one plain structure, whose values must lie within limits. */
template <class P> class EffectWith : public OwnEffect {
  public:
    using OwnEffect::OwnEffect;

  protected:
    bool set(const void *data, UINT32 bytes) override
    {
        P wanted;
        if (!data || bytes != sizeof wanted) return false;
        std::memcpy(&wanted, data, sizeof wanted);
        if (!good(wanted)) return false;
        now = wanted;
        changed();
        return true;
    }
    void get(void *data, UINT32 bytes) override { if (data && bytes == sizeof now) std::memcpy(data, &now, sizeof now); }
    void prepare() override { changed(); }
    virtual bool good(const P &) const = 0;
    virtual void changed() {}
    static bool within(float value, float low, float high) { return value >= low && value <= high; }

    P now;
};

} // namespace xaudio2

#endif
