/* The tables of each version in front of the engine and its voices. The engine's own code never sees which one is used. */
#include "faces.h"

#include <algorithm>
#include <atomic>
#include <cstring>

namespace xaudio2 {

struct Family3 { /* 2.0 to 2.3 */
    using Source = IXAudio2SourceVoice_3; using Submix = IXAudio2SubmixVoice_3; using Mastering = IXAudio2MasteringVoice_3;
    using Any = IXAudio2Voice_3; using Sends = XAUDIO2_VOICE_SENDS_3; using Details = XAUDIO2_VOICE_DETAILS_7;
};
struct Family7 { /* 2.4 to 2.7 */
    using Source = IXAudio2SourceVoice_7; using Submix = IXAudio2SubmixVoice_7; using Mastering = IXAudio2MasteringVoice_7;
    using Any = IXAudio2Voice_7; using Sends = XAUDIO2_VOICE_SENDS_7; using Details = XAUDIO2_VOICE_DETAILS_7;
};
struct Family8 {
    using Source = IXAudio2SourceVoice_8; using Submix = IXAudio2SubmixVoice_8; using Mastering = IXAudio2MasteringVoice_8;
    using Any = IXAudio2Voice_8; using Sends = XAUDIO2_VOICE_SENDS_8; using Details = XAUDIO2_VOICE_DETAILS_8;
};

static SendList list_of(const XAUDIO2_VOICE_SENDS_3 *sends)
{
    SendList list;
    if (!sends) return list;
    list.given = true;
    for (UINT32 i = 0; i < sends->OutputCount; ++i) list.wishes.push_back({sends->pOutputVoices[i], 0});
    return list;
}
template <class Sends> static SendList list_of(const Sends *sends)
{
    SendList list;
    if (!sends) return list;
    list.given = true;
    for (UINT32 i = 0; i < sends->SendCount; ++i) list.wishes.push_back({sends->pSends[i].pOutputVoice, sends->pSends[i].Flags});
    return list;
}
static void put_details(XAUDIO2_VOICE_DETAILS_7 *out, const Voice &v) { *out = {v.flags, v.in_channels, v.in_rate}; }
static void put_details(XAUDIO2_VOICE_DETAILS_8 *out, const Voice &v) { *out = {v.flags, v.flags, v.in_channels, v.in_rate}; }

/* The methods are not marked as overriding: which of them do depends on the family. One that is missing leaves the class abstract. */
template <class F, class Table> class Face : public Table {
  public:
    explicit Face(Voice *voice) : voice(*voice) {}

    STDMETHODIMP_(void) GetVoiceDetails(typename F::Details *out) { if (out) put_details(out, voice); }
    STDMETHODIMP SetOutputVoices(const typename F::Sends *list) { return voice.set_sends(list_of(list)); }
    STDMETHODIMP SetEffectChain(const XAUDIO2_EFFECT_CHAIN *chain) { return voice.set_effects(chain); }
    STDMETHODIMP EnableEffect(UINT32 index, UINT32 set) { return voice.enable_effect(index, true, set); }
    STDMETHODIMP DisableEffect(UINT32 index, UINT32 set) { return voice.enable_effect(index, false, set); }
    STDMETHODIMP_(void) GetEffectState(UINT32 index, BOOL *on) { voice.effect_state(index, on); }
    STDMETHODIMP SetEffectParameters(UINT32 index, const void *data, UINT32 bytes, UINT32 set) { return voice.set_effect_parameters(index, data, bytes, set); }
    STDMETHODIMP GetEffectParameters(UINT32 index, void *data, UINT32 bytes) { return voice.get_effect_parameters(index, data, bytes); }
    STDMETHODIMP SetFilterParameters(const XAUDIO2_FILTER_PARAMETERS *in, UINT32 set) { return voice.set_filter(in, set); }
    STDMETHODIMP_(void) GetFilterParameters(XAUDIO2_FILTER_PARAMETERS *out) { if (out) *out = voice.filter.set; }
    STDMETHODIMP SetOutputFilterParameters(typename F::Any *to, const XAUDIO2_FILTER_PARAMETERS *in, UINT32 set) { return voice.set_send_filter(to, in, set); }
    STDMETHODIMP_(void) GetOutputFilterParameters(typename F::Any *to, XAUDIO2_FILTER_PARAMETERS *out) { voice.send_filter(to, out); }
    STDMETHODIMP SetVolume(float value, UINT32 set) { return voice.set_volume(value, set); }
    STDMETHODIMP_(void) GetVolume(float *out) { if (out) *out = voice.volume_asked; }
    STDMETHODIMP SetChannelVolumes(UINT32 channels, const float *values, UINT32 set) { return voice.set_levels(channels, values, set); }
    STDMETHODIMP_(void) GetChannelVolumes(UINT32 channels, float *values)
    {
        Guard hold(all);
        if (values) std::copy_n(voice.levels_asked.begin(), std::min<size_t>(channels, voice.levels_asked.size()), values);
    }
    STDMETHODIMP SetOutputMatrix(typename F::Any *to, UINT32 from, UINT32 targets, const float *values, UINT32 set) { return voice.set_matrix(to, from, targets, values, set); }
    STDMETHODIMP_(void) GetOutputMatrix(typename F::Any *to, UINT32 from, UINT32 targets, float *values) { voice.matrix(to, from, targets, values); }
    STDMETHODIMP_(void) DestroyVoice() { voice.destroy(); }

  protected:
    Voice &voice;
};

template <class F> class SourceFace final : public Face<F, typename F::Source> {
  public:
    using Face<F, typename F::Source>::Face;
    using Face<F, typename F::Source>::voice;

    STDMETHODIMP Start(UINT32 flags, UINT32 set) { return voice.start(flags, set); }
    STDMETHODIMP Stop(UINT32 flags, UINT32 set) { return voice.stop(flags, set); }
    STDMETHODIMP SubmitSourceBuffer(const XAUDIO2_BUFFER *buffer, const XAUDIO2_BUFFER_WMA *) { return voice.submit(buffer); }
    STDMETHODIMP FlushSourceBuffers() { return voice.flush(); }
    STDMETHODIMP Discontinuity() { return voice.discontinuity(); }
    STDMETHODIMP ExitLoop(UINT32 set) { return voice.exit_loop(set); }
    STDMETHODIMP_(void) GetState(XAUDIO2_VOICE_STATE *out) { voice.state(out); }
    STDMETHODIMP_(void) GetState(XAUDIO2_VOICE_STATE *out, UINT32) { voice.state(out); }
    STDMETHODIMP SetFrequencyRatio(float ratio, UINT32 set) { return voice.set_ratio(ratio, set); }
    STDMETHODIMP_(void) GetFrequencyRatio(float *out) { if (out) *out = voice.ratio; }
    STDMETHODIMP SetSourceSampleRate(UINT32 rate) { return voice.set_source_rate(rate); }
};
template <class F> class SubmixFace final : public Face<F, typename F::Submix> {
  public:
    using Face<F, typename F::Submix>::Face;
};
template <class F> class MasteringFace final : public Face<F, typename F::Mastering> {
  public:
    using Face<F, typename F::Mastering>::Face;
    using Face<F, typename F::Mastering>::voice;

    STDMETHODIMP GetChannelMask(DWORD *out)
    {
        if (!out) return E_INVALIDARG;
        *out = usual_mask(voice.out_channels);
        return S_OK;
    }
};

template <class T> static void put(Voice *voice)
{
    voice->face = new T(voice);
    voice->end_face = [](void *face) { delete static_cast<T *>(face); };
}
template <class F> static void put_family(Voice *voice)
{
    if (voice->kind == Kind::source) put<SourceFace<F>>(voice);
    else if (voice->kind == Kind::submix) put<SubmixFace<F>>(voice);
    else put<MasteringFace<F>>(voice);
}
void put_face(Voice *voice)
{
    const int version = voice->engine.version;
    if (version < 4) put_family<Family3>(voice);
    else if (version < 8) put_family<Family7>(voice);
    else put_family<Family8>(voice);
}

/* -- The engine ------------------------------------------------------------------------------ */

static std::vector<std::pair<IUnknown *, Engine *>> &known = *new std::vector<std::pair<IUnknown *, Engine *>>;

Engine *engine_of(IUnknown *object)
{
    Guard hold(all);
    for (const auto &one : known) if (one.first == object) return one.second;
    return nullptr;
}

template <class T> static HRESULT give(HRESULT result, Voice *voice, T **out)
{
    *out = SUCCEEDED(result) ? static_cast<T *>(voice->face) : nullptr;
    return result;
}

template <class Table> class EngineFace : public Table {
  public:
    explicit EngineFace(int version) : engine(*new Engine(version))
    {
        Guard hold(all);
        known.push_back({this, &engine});
    }
    STDMETHODIMP_(ULONG) AddRef() override { return ++references; }
    STDMETHODIMP_(ULONG) Release() override
    {
        const ULONG left = --references;
        if (left) return left;
        {
            Guard hold(all);
            known.erase(std::remove_if(known.begin(), known.end(), [this](const auto &one) { return one.first == this; }), known.end());
        }
        engine.end();
        delete this;
        return 0;
    }
    STDMETHODIMP RegisterForCallbacks(IXAudio2EngineCallback *callback) override { return engine.add_callback(callback); }
    STDMETHODIMP_(void) UnregisterForCallbacks(IXAudio2EngineCallback *callback) override { engine.remove_callback(callback); }
    STDMETHODIMP StartEngine() override { return engine.initialized ? engine.start() : XAUDIO2_E_INVALID_CALL; }
    STDMETHODIMP_(void) StopEngine() override { engine.stop(); }
    STDMETHODIMP CommitChanges(UINT32 set) override { return engine.commit(set); }
    STDMETHODIMP_(void) SetDebugConfiguration(const XAUDIO2_DEBUG_CONFIGURATION *, void *) override {}

  protected:
    virtual ~EngineFace() {}
    HRESULT begin()
    {
        engine.initialized = true;
        return engine.start();
    }
    template <class T, class Sends> HRESULT source(T **out, const WAVEFORMATEX *format, UINT32 flags, float ratio, IXAudio2VoiceCallback *callback, const Sends *sends, const XAUDIO2_EFFECT_CHAIN *chain)
    {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        Voice *voice = nullptr;
        return give(engine.initialized ? engine.create_source(format, flags, ratio, callback, list_of(sends), chain, &voice) : XAUDIO2_E_INVALID_CALL, voice, out);
    }
    template <class T, class Sends> HRESULT submix(T **out, UINT32 channels, UINT32 rate, UINT32 flags, UINT32 stage, const Sends *sends, const XAUDIO2_EFFECT_CHAIN *chain)
    {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        Voice *voice = nullptr;
        return give(engine.initialized ? engine.create_submix(channels, rate, flags, stage, list_of(sends), chain, &voice) : XAUDIO2_E_INVALID_CALL, voice, out);
    }
    template <class T> HRESULT mastering(T **out, UINT32 channels, UINT32 rate, UINT32 flags, const XAUDIO2_EFFECT_CHAIN *chain)
    {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        Voice *voice = nullptr;
        return give(engine.initialized ? engine.create_mastering(channels, rate, flags, chain, &voice) : XAUDIO2_E_INVALID_CALL, voice, out);
    }

    Engine &engine;
    std::atomic<ULONG> references{1};
};

class SdkEngine final : public EngineFace<IXAudio2_7> {
  public:
    using EngineFace::EngineFace;

    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        const bool has = iid == IID_IUnknown || iid == IID_IXAudio2_7;
        *out = has ? this : nullptr;
        if (has) AddRef();
        return has ? S_OK : E_NOINTERFACE;
    }
    STDMETHODIMP GetDeviceCount(UINT32 *out) override
    {
        if (!out) return E_INVALIDARG;
        *out = output_there();
        return S_OK;
    }
    STDMETHODIMP GetDeviceDetails(UINT32 index, XAUDIO2_DEVICE_DETAILS *out) override
    {
        if (!out || index || !output_there()) return E_INVALIDARG;
        *out = {};
        const char id[] = "{0.0.0.00000000}.{kit}", name[] = "Speakers";
        std::copy(id, id + sizeof id, out->DeviceID), std::copy(name, name + sizeof name, out->DisplayName);
        out->Role = GlobalDefaultDevice;
        WAVEFORMATEX &format = out->OutputFormat.Format;
        format.wFormatTag = WAVE_FORMAT_EXTENSIBLE, format.nChannels = 2, format.nSamplesPerSec = 48000, format.wBitsPerSample = 32;
        format.nBlockAlign = 8, format.nAvgBytesPerSec = 48000 * 8, format.cbSize = 22;
        out->OutputFormat.Samples.wValidBitsPerSample = 32;
        out->OutputFormat.dwChannelMask = SPEAKER_STEREO, out->OutputFormat.SubFormat = KSDATAFORMAT_SUBTYPE_IEEE_FLOAT;
        return S_OK;
    }
    STDMETHODIMP Initialize(UINT32, XAUDIO2_PROCESSOR) override { return begin(); }
    STDMETHODIMP CreateSourceVoice(IXAudio2SourceVoice_7 **out, const WAVEFORMATEX *format, UINT32 flags, float ratio, IXAudio2VoiceCallback *callback,
        const XAUDIO2_VOICE_SENDS_7 *sends, const XAUDIO2_EFFECT_CHAIN *chain) override
    {
        return early() ? source(out, format, flags, ratio, callback, reinterpret_cast<const XAUDIO2_VOICE_SENDS_3 *>(sends), chain) : source(out, format, flags, ratio, callback, sends, chain);
    }
    STDMETHODIMP CreateSubmixVoice(IXAudio2SubmixVoice_7 **out, UINT32 channels, UINT32 rate, UINT32 flags, UINT32 stage, const XAUDIO2_VOICE_SENDS_7 *sends, const XAUDIO2_EFFECT_CHAIN *chain) override
    {
        return early() ? submix(out, channels, rate, flags, stage, reinterpret_cast<const XAUDIO2_VOICE_SENDS_3 *>(sends), chain) : submix(out, channels, rate, flags, stage, sends, chain);
    }
    STDMETHODIMP CreateMasteringVoice(IXAudio2MasteringVoice_7 **out, UINT32 channels, UINT32 rate, UINT32 flags, UINT32 device, const XAUDIO2_EFFECT_CHAIN *chain) override
    {
        if (device) return E_INVALIDARG;
        return mastering(out, channels, rate, flags, chain);
    }
    STDMETHODIMP_(void) GetPerformanceData(XAUDIO2_PERFORMANCE_DATA *out) override
    {
        if (engine.version >= 3 || !out) return engine.performance(out);
        XAUDIO2_PERFORMANCE_DATA data;
        engine.performance(&data);
        XAUDIO2_PERFORMANCE_DATA_2 old = {};
        std::memcpy(&old, &data, offsetof(XAUDIO2_PERFORMANCE_DATA, ActiveResamplerCount)); /* the same up to there */
        old.TotalSubmixVoiceCount = data.ActiveSubmixVoiceCount;
        *reinterpret_cast<XAUDIO2_PERFORMANCE_DATA_2 *>(out) = old;
    }

  private:
    bool early() const { return engine.version < 4; }
};

class NewEngine final : public EngineFace<IXAudio2_8> {
  public:
    explicit NewEngine(int version) : EngineFace(version), extension(*this) { begin(); }

    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (iid == IID_IUnknown || iid == IID_IXAudio2_8 || iid == IID_IXAudio2_9) *out = this;
        else if (iid == IID_IXAudio2Extension) *out = &extension;
        else return E_NOINTERFACE;
        AddRef();
        return S_OK;
    }
    STDMETHODIMP CreateSourceVoice(IXAudio2SourceVoice_8 **out, const WAVEFORMATEX *format, UINT32 flags, float ratio, IXAudio2VoiceCallback *callback,
        const XAUDIO2_VOICE_SENDS_8 *sends, const XAUDIO2_EFFECT_CHAIN *chain) override
        { return source(out, format, flags, ratio, callback, sends, chain); }
    STDMETHODIMP CreateSubmixVoice(IXAudio2SubmixVoice_8 **out, UINT32 channels, UINT32 rate, UINT32 flags, UINT32 stage, const XAUDIO2_VOICE_SENDS_8 *sends, const XAUDIO2_EFFECT_CHAIN *chain) override
        { return submix(out, channels, rate, flags, stage, sends, chain); }
    STDMETHODIMP CreateMasteringVoice(IXAudio2MasteringVoice_8 **out, UINT32 channels, UINT32 rate, UINT32 flags, LPCWSTR, const XAUDIO2_EFFECT_CHAIN *chain, AUDIO_STREAM_CATEGORY) override
        { return mastering(out, channels, rate, flags, chain); }
    STDMETHODIMP_(void) GetPerformanceData(XAUDIO2_PERFORMANCE_DATA *out) override { engine.performance(out); }

  private:
    struct Extension final : IXAudio2Extension {
        explicit Extension(NewEngine &owner) : owner(owner) {}
        STDMETHODIMP QueryInterface(REFIID iid, void **out) override { return owner.QueryInterface(iid, out); }
        STDMETHODIMP_(ULONG) AddRef() override { return owner.AddRef(); }
        STDMETHODIMP_(ULONG) Release() override { return owner.Release(); }
        STDMETHODIMP_(void) GetProcessingQuantum(UINT32 *above, UINT32 *below) override
        {
            if (above) *above = XAUDIO2_QUANTUM_NUMERATOR;
            if (below) *below = XAUDIO2_QUANTUM_DENOMINATOR;
        }
        STDMETHODIMP_(void) GetProcessor(XAUDIO2_PROCESSOR *out) override { if (out) *out = Processor1; }
        NewEngine &owner;
    } extension;
};

HRESULT make_engine(int version, REFIID iid, void **out, const char **type)
{
    IUnknown *made = version < 8 ? static_cast<IUnknown *>(new SdkEngine(version)) : new NewEngine(version);
    HRESULT result = made->QueryInterface(iid, out);
    made->Release();
    if (type) *type = version < 8 ? "IXAudio2_7" : "IXAudio2_8";
    return result;
}

} // namespace xaudio2
