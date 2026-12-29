// XAudio2 2.0 to 2.9, its effects and X3DAudio for 64-bit programs. Structures are the kit's own; what is done here is the
// program's objects, which the kit calls, and the voices' tables, which differ between three groups of versions (see xaudio2.h).
#include "bridge64.h"
#include "threads64.h"
#include "xaudio2_host.h"

#include <mach/mach.h>
#include <x3daudio.h>
#include <xapofx.h>
#include <xaudio2.h>
#include <xaudio2fx.h>

#include <memory>
#include <unordered_map>

static const KitXAudio2Host turns = {start_passes, wait_for_pass, nullptr, nullptr};
static const bool takes_turns = (kit_xaudio2_host(&turns), true);

// -- The program's objects -------------------------------------------------------------

static uint64_t method_at(const void *object, int slot) { return (*static_cast<const uint64_t *const *>(object))[slot]; }
template <class T> static bool is_guest(const T *object) { return object && guest_module_at64(method_at(object, 0)) >= 0; }

namespace {

// The program's object at the same place in the kit's hands. The kit's own pass as they are.
template <class Host, class T> T *host_of(T *object)
{
    static std::unordered_map<const void *, std::unique_ptr<Host>> &all = *new std::unordered_map<const void *, std::unique_ptr<Host>>;
    if (!is_guest(object)) return object;
    std::unique_ptr<Host> &host = all[object];
    if (!host) host = std::make_unique<Host>(object);
    return host.get();
}
struct Guest {
    template <class... A> uint64_t call(int slot, A... arguments) const
    {
        const uint64_t words[] = {reinterpret_cast<uint64_t>(object), bits_of(arguments)...};
        return guest_callback64(method_at(object, slot), words, 1 + static_cast<int>(sizeof...(A))).whole;
    }
    void *object;
};

struct EngineNews final : IXAudio2EngineCallback {
    explicit EngineNews(void *object) : at{object} {}
    void STDMETHODCALLTYPE OnProcessingPassStart() override { at.call(0); }
    void STDMETHODCALLTYPE OnProcessingPassEnd() override { at.call(1); }
    void STDMETHODCALLTYPE OnCriticalError(HRESULT error) override { at.call(2, error); }
    const Guest at;
};
struct VoiceNews final : IXAudio2VoiceCallback {
    explicit VoiceNews(void *object) : at{object} {}
    void STDMETHODCALLTYPE OnVoiceProcessingPassStart(UINT32 bytes) override { at.call(0, bytes); }
    void STDMETHODCALLTYPE OnVoiceProcessingPassEnd() override { at.call(1); }
    void STDMETHODCALLTYPE OnStreamEnd() override { at.call(2); }
    void STDMETHODCALLTYPE OnBufferStart(void *context) override { at.call(3, context); }
    void STDMETHODCALLTYPE OnBufferEnd(void *context) override { at.call(4, context); }
    void STDMETHODCALLTYPE OnLoopEnd(void *context) override { at.call(5, context); }
    void STDMETHODCALLTYPE OnVoiceError(void *context, HRESULT error) override { at.call(6, context, error); }
    const Guest at;
};

HRESULT ask_guest(const Guest &at, REFIID iid, void **out);
struct GuestParameters final : IXAPOParameters {
    explicit GuestParameters(void *object) : at{object} {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override { return ask_guest(at, iid, out); }
    ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(at.call(1)); }
    ULONG STDMETHODCALLTYPE Release() override { return static_cast<ULONG>(at.call(2)); }
    void STDMETHODCALLTYPE SetParameters(const void *data, UINT32 bytes) override { at.call(3, data, bytes); }
    void STDMETHODCALLTYPE GetParameters(void *data, UINT32 bytes) override { at.call(4, data, bytes); }
    const Guest at;
};
struct GuestEffect final : IXAPO {
    explicit GuestEffect(void *object) : at{object} {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override { return ask_guest(at, iid, out); }
    ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(at.call(1)); }
    ULONG STDMETHODCALLTYPE Release() override { return static_cast<ULONG>(at.call(2)); }
    HRESULT STDMETHODCALLTYPE GetRegistrationProperties(XAPO_REGISTRATION_PROPERTIES **out) override { return static_cast<HRESULT>(at.call(3, out)); }
    HRESULT STDMETHODCALLTYPE IsInputFormatSupported(const WAVEFORMATEX *other, const WAVEFORMATEX *wanted, WAVEFORMATEX **instead) override { return static_cast<HRESULT>(at.call(4, other, wanted, instead)); }
    HRESULT STDMETHODCALLTYPE IsOutputFormatSupported(const WAVEFORMATEX *other, const WAVEFORMATEX *wanted, WAVEFORMATEX **instead) override { return static_cast<HRESULT>(at.call(5, other, wanted, instead)); }
    HRESULT STDMETHODCALLTYPE Initialize(const void *data, UINT32 bytes) override { return static_cast<HRESULT>(at.call(6, data, bytes)); }
    void STDMETHODCALLTYPE Reset() override { at.call(7); }
    HRESULT STDMETHODCALLTYPE LockForProcess(UINT32 ins, const XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS *in, UINT32 outs, const XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS *out) override { return static_cast<HRESULT>(at.call(8, ins, in, outs, out)); }
    void STDMETHODCALLTYPE UnlockForProcess() override { at.call(9); }
    void STDMETHODCALLTYPE Process(UINT32 ins, const XAPO_PROCESS_BUFFER_PARAMETERS *in, UINT32 outs, XAPO_PROCESS_BUFFER_PARAMETERS *out, BOOL enabled) override { at.call(10, ins, in, outs, out, enabled); }
    UINT32 STDMETHODCALLTYPE CalcInputFrames(UINT32 frames) override { return static_cast<UINT32>(at.call(11, frames)); }
    UINT32 STDMETHODCALLTYPE CalcOutputFrames(UINT32 frames) override { return static_cast<UINT32>(at.call(12, frames)); }
    const Guest at;
};
HRESULT ask_guest(const Guest &at, REFIID iid, void **out)
{
    const auto result = static_cast<HRESULT>(at.call(0, &iid, out));
    if (FAILED(result) || !*out) return *out = nullptr, FAILED(result) ? result : E_NOINTERFACE;
    if (iid == IID_IXAPO_7 || iid == IID_IXAPO_8) *out = host_of<GuestEffect>(static_cast<IXAPO *>(*out));
    else if (iid == IID_IXAPOParameters_7 || iid == IID_IXAPOParameters_8) *out = host_of<GuestParameters>(static_cast<IXAPOParameters *>(*out));
    return result;
}

class Chain {
  public:
    explicit Chain(uint64_t at)
    {
        if (!at) return;
        const auto *from = reinterpret_cast<const XAUDIO2_EFFECT_CHAIN *>(at);
        there = true, chain = {from->EffectCount, nullptr};
        if (!from->EffectCount || !from->pEffectDescriptors || from->EffectCount > 256) return; // the kit says what is wrong with it
        effects.assign(from->pEffectDescriptors, from->pEffectDescriptors + from->EffectCount);
        for (XAUDIO2_EFFECT_DESCRIPTOR &one : effects) {
            if (is_guest(one.pEffect)) one.pEffect = host_of<GuestEffect>(reinterpret_cast<IXAPO *>(one.pEffect));
        }
        chain.pEffectDescriptors = effects.data();
    }
    const XAUDIO2_EFFECT_CHAIN *get() const { return there ? &chain : nullptr; }

  private:
    XAUDIO2_EFFECT_CHAIN chain = {};
    bool there = false;
    std::vector<XAUDIO2_EFFECT_DESCRIPTOR> effects;
};

// -- Methods that take the program's objects, or give voices ------------------------------

// A method whose wrapper takes the kit's function and the object before the arguments. The wrapper has the real one's types.
template <auto Wrapper, class Function, class R, class... A> void wrapped_call(Cpu64 *c, uint64_t target, R (*)(Function, void *, A...))
{
    void *object = reinterpret_cast<void *>(c->rcx);
    call64<R, A...>(c, 1, true, [&](A... a) { return Wrapper(reinterpret_cast<Function>(target), object, a...); }, std::index_sequence_for<A...>());
}
template <auto Wrapper> void wrapped(Cpu64 *c, uint64_t target) { wrapped_call<Wrapper>(c, target, Wrapper); }

using SetChain = HRESULT (*)(void *, const XAUDIO2_EFFECT_CHAIN *);
HRESULT set_chain(SetChain call, void *voice, const XAUDIO2_EFFECT_CHAIN *chain) { return call(voice, Chain(reinterpret_cast<uint64_t>(chain)).get()); }
using Listen = HRESULT (*)(void *, IXAudio2EngineCallback *);
HRESULT listen(Listen call, void *engine, IXAudio2EngineCallback *news) { return call(engine, host_of<EngineNews>(news)); }
using ListenNoMore = void (*)(void *, IXAudio2EngineCallback *);
void listen_no_more(ListenNoMore call, void *engine, IXAudio2EngineCallback *news) { call(engine, host_of<EngineNews>(news)); }

template <class Three, class Seven, class Eight> void know_voice(void *engine, void *voice)
{
    const int version = kit_xaudio2_version(static_cast<IUnknown *>(engine));
    com_register64(version < 4 ? *interface64<Three>() : version < 8 ? *interface64<Seven>() : *interface64<Eight>(), voice);
}
using CreateSource = HRESULT (*)(void *, void **, const void *, UINT32, float, IXAudio2VoiceCallback *, const void *, const XAUDIO2_EFFECT_CHAIN *);
using CreateSubmix = HRESULT (*)(void *, void **, UINT32, UINT32, UINT32, UINT32, const void *, const XAUDIO2_EFFECT_CHAIN *);
using CreateMastering7 = HRESULT (*)(void *, void **, UINT32, UINT32, UINT32, UINT32, const XAUDIO2_EFFECT_CHAIN *);
using CreateMastering8 = HRESULT (*)(void *, void **, UINT32, UINT32, UINT32, const WCHAR *, const XAUDIO2_EFFECT_CHAIN *, AUDIO_STREAM_CATEGORY);
HRESULT create_source(CreateSource call, void *engine, void **out, const void *format, UINT32 flags, float ratio, IXAudio2VoiceCallback *news, const void *sends, const XAUDIO2_EFFECT_CHAIN *effects);
HRESULT create_submix(CreateSubmix call, void *engine, void **out, UINT32 channels, UINT32 rate, UINT32 flags, UINT32 stage, const void *sends, const XAUDIO2_EFFECT_CHAIN *effects);
HRESULT create_mastering7(CreateMastering7 call, void *engine, void **out, UINT32 channels, UINT32 rate, UINT32 flags, UINT32 device, const XAUDIO2_EFFECT_CHAIN *effects);
HRESULT create_mastering8(CreateMastering8 call, void *engine, void **out, UINT32 channels, UINT32 rate, UINT32 flags, const WCHAR *device, const XAUDIO2_EFFECT_CHAIN *effects, AUDIO_STREAM_CATEGORY category);

// -- Interfaces ------------------------------------------------------------------------

#define WRAPPED64(I, name, wrapper) Method64{slot64(&I::name), wrapped<wrapper>, #I "::" #name}
#define VOICE_BEGIN(I) \
    METHOD64(I, GetVoiceDetails), METHOD64(I, SetOutputVoices), WRAPPED64(I, SetEffectChain, set_chain), METHOD64(I, EnableEffect), METHOD64(I, DisableEffect), \
    METHOD64(I, GetEffectState), METHOD64(I, SetEffectParameters), METHOD64(I, GetEffectParameters), METHOD64(I, SetFilterParameters), METHOD64(I, GetFilterParameters)
#define VOICE_FILTERS(I) METHOD64(I, SetOutputFilterParameters), METHOD64(I, GetOutputFilterParameters)
#define VOICE_END(I) \
    METHOD64(I, SetVolume), METHOD64(I, GetVolume), METHOD64(I, SetChannelVolumes), METHOD64(I, GetChannelVolumes), METHOD64(I, SetOutputMatrix), METHOD64(I, GetOutputMatrix), \
    METHOD64(I, DestroyVoice)
#define SOURCE(I) \
    METHOD64(I, Start), METHOD64(I, Stop), METHOD64(I, SubmitSourceBuffer), METHOD64(I, FlushSourceBuffers), METHOD64(I, Discontinuity), METHOD64(I, ExitLoop), METHOD64(I, GetState), \
    METHOD64(I, SetFrequencyRatio), METHOD64(I, GetFrequencyRatio), METHOD64(I, SetSourceSampleRate)
INTERFACE64(IXAudio2SourceVoice_3, nullptr, VOICE_BEGIN(IXAudio2SourceVoice_3), VOICE_END(IXAudio2SourceVoice_3), SOURCE(IXAudio2SourceVoice_3))
INTERFACE64(IXAudio2SubmixVoice_3, nullptr, VOICE_BEGIN(IXAudio2SubmixVoice_3), VOICE_END(IXAudio2SubmixVoice_3))
INTERFACE64(IXAudio2MasteringVoice_3, nullptr, VOICE_BEGIN(IXAudio2MasteringVoice_3), VOICE_END(IXAudio2MasteringVoice_3))
INTERFACE64(IXAudio2SourceVoice_7, nullptr, VOICE_BEGIN(IXAudio2SourceVoice_7), VOICE_FILTERS(IXAudio2SourceVoice_7), VOICE_END(IXAudio2SourceVoice_7), SOURCE(IXAudio2SourceVoice_7))
INTERFACE64(IXAudio2SubmixVoice_7, nullptr, VOICE_BEGIN(IXAudio2SubmixVoice_7), VOICE_FILTERS(IXAudio2SubmixVoice_7), VOICE_END(IXAudio2SubmixVoice_7))
INTERFACE64(IXAudio2MasteringVoice_7, nullptr, VOICE_BEGIN(IXAudio2MasteringVoice_7), VOICE_FILTERS(IXAudio2MasteringVoice_7), VOICE_END(IXAudio2MasteringVoice_7))
INTERFACE64(IXAudio2SourceVoice_8, nullptr, VOICE_BEGIN(IXAudio2SourceVoice_8), VOICE_FILTERS(IXAudio2SourceVoice_8), VOICE_END(IXAudio2SourceVoice_8), SOURCE(IXAudio2SourceVoice_8))
INTERFACE64(IXAudio2SubmixVoice_8, nullptr, VOICE_BEGIN(IXAudio2SubmixVoice_8), VOICE_FILTERS(IXAudio2SubmixVoice_8), VOICE_END(IXAudio2SubmixVoice_8))
INTERFACE64(IXAudio2MasteringVoice_8, nullptr, VOICE_BEGIN(IXAudio2MasteringVoice_8), VOICE_FILTERS(IXAudio2MasteringVoice_8), VOICE_END(IXAudio2MasteringVoice_8),
    METHOD64(IXAudio2MasteringVoice_8, GetChannelMask))
#define UNKNOWN(I) METHOD64(I, QueryInterface), METHOD64(I, AddRef), METHOD64(I, Release)
#define ENGINE(I, mastering) \
    UNKNOWN(I), WRAPPED64(I, RegisterForCallbacks, listen), WRAPPED64(I, UnregisterForCallbacks, listen_no_more), WRAPPED64(I, CreateSourceVoice, create_source), \
    WRAPPED64(I, CreateSubmixVoice, create_submix), WRAPPED64(I, CreateMasteringVoice, mastering), METHOD64(I, StartEngine), METHOD64(I, StopEngine), METHOD64(I, CommitChanges), \
    METHOD64(I, GetPerformanceData), METHOD64(I, SetDebugConfiguration)
INTERFACE64(IXAudio2_7, &IID_IXAudio2_7, ENGINE(IXAudio2_7, create_mastering7), METHOD64(IXAudio2_7, GetDeviceCount), METHOD64(IXAudio2_7, GetDeviceDetails), METHOD64(IXAudio2_7, Initialize))
INTERFACE64(IXAudio2_8, &IID_IXAudio2_8, ENGINE(IXAudio2_8, create_mastering8))
INTERFACE64(IXAudio2Extension, &IID_IXAudio2Extension, UNKNOWN(IXAudio2Extension), METHOD64(IXAudio2Extension, GetProcessingQuantum), METHOD64(IXAudio2Extension, GetProcessor))
INTERFACE64(IXAPO, &IID_IXAPO_8, UNKNOWN(IXAPO), METHOD64(IXAPO, GetRegistrationProperties), METHOD64(IXAPO, IsInputFormatSupported), METHOD64(IXAPO, IsOutputFormatSupported),
    METHOD64(IXAPO, Initialize), METHOD64(IXAPO, Reset), METHOD64(IXAPO, LockForProcess), METHOD64(IXAPO, UnlockForProcess), METHOD64(IXAPO, Process), METHOD64(IXAPO, CalcInputFrames),
    METHOD64(IXAPO, CalcOutputFrames))
INTERFACE64(IXAPOParameters, &IID_IXAPOParameters_8, UNKNOWN(IXAPOParameters), METHOD64(IXAPOParameters, SetParameters), METHOD64(IXAPOParameters, GetParameters))

HRESULT create_source(CreateSource call, void *engine, void **out, const void *format, UINT32 flags, float ratio, IXAudio2VoiceCallback *news, const void *sends, const XAUDIO2_EFFECT_CHAIN *effects)
{
    const HRESULT result = call(engine, out, format, flags, ratio, host_of<VoiceNews>(news), sends, Chain(reinterpret_cast<uint64_t>(effects)).get());
    if (SUCCEEDED(result)) know_voice<IXAudio2SourceVoice_3, IXAudio2SourceVoice_7, IXAudio2SourceVoice_8>(engine, *out);
    return result;
}
HRESULT create_submix(CreateSubmix call, void *engine, void **out, UINT32 channels, UINT32 rate, UINT32 flags, UINT32 stage, const void *sends, const XAUDIO2_EFFECT_CHAIN *effects)
{
    const HRESULT result = call(engine, out, channels, rate, flags, stage, sends, Chain(reinterpret_cast<uint64_t>(effects)).get());
    if (SUCCEEDED(result)) know_voice<IXAudio2SubmixVoice_3, IXAudio2SubmixVoice_7, IXAudio2SubmixVoice_8>(engine, *out);
    return result;
}
HRESULT create_mastering7(CreateMastering7 call, void *engine, void **out, UINT32 channels, UINT32 rate, UINT32 flags, UINT32 device, const XAUDIO2_EFFECT_CHAIN *effects)
{
    const HRESULT result = call(engine, out, channels, rate, flags, device, Chain(reinterpret_cast<uint64_t>(effects)).get());
    if (SUCCEEDED(result)) know_voice<IXAudio2MasteringVoice_3, IXAudio2MasteringVoice_7, IXAudio2MasteringVoice_8>(engine, *out);
    return result;
}
HRESULT create_mastering8(CreateMastering8 call, void *engine, void **out, UINT32 channels, UINT32 rate, UINT32 flags, const WCHAR *device, const XAUDIO2_EFFECT_CHAIN *effects, AUDIO_STREAM_CATEGORY category)
{
    const HRESULT result = call(engine, out, channels, rate, flags, device, Chain(reinterpret_cast<uint64_t>(effects)).get(), category);
    if (SUCCEEDED(result)) know_voice<IXAudio2MasteringVoice_3, IXAudio2MasteringVoice_7, IXAudio2MasteringVoice_8>(engine, *out);
    return result;
}

} // namespace

void bridge_objects_xaudio2_64()
{
    static Interface64 again[] = {*interface64<IXAudio2_8>(), *interface64<IXAPO>(), *interface64<IXAPOParameters>()}; // their other numbers
    again[0].iid = &IID_IXAudio2_9, again[1].iid = &IID_IXAPO_7, again[2].iid = &IID_IXAPOParameters_7;
    static const Interface64 *const all[] = {interface64<IXAudio2_7>(), interface64<IXAudio2_8>(), interface64<IXAudio2Extension>(), interface64<IXAPO>(), interface64<IXAPOParameters>(),
        &again[0], &again[1], &again[2]};
    com_interfaces64(all, sizeof all / sizeof *all);
}

// -- Functions -------------------------------------------------------------------------

static void own_X3DAudioCalculate(const BYTE *instance, const X3DAUDIO_LISTENER *listener, const X3DAUDIO_EMITTER *emitter, UINT32 flags, X3DAUDIO_DSP_SETTINGS *settings)
{
    // The first versions had no cone in the listener, so what lies there must be readable and look like one.
    X3DAUDIO_LISTENER ears = {};
    X3DAUDIO_CONE cone;
    std::memcpy(static_cast<void *>(&ears), listener, 48);
    uint64_t at = 0;
    const auto read = [](uint64_t from, void *to, vm_size_t bytes) { return vm_read_overwrite(mach_task_self(), from, bytes, reinterpret_cast<vm_address_t>(to), &bytes) == KERN_SUCCESS; };
    if (read(reinterpret_cast<uint64_t>(listener) + 48, &at, sizeof at) && at && !(at & 3) && read(at, &cone, sizeof cone)
        && cone.InnerAngle >= 0 && cone.InnerAngle <= cone.OuterAngle && cone.OuterAngle <= X3DAUDIO_2PI) ears.pCone = &cone;
    X3DAudioCalculate(instance, &ears, emitter, flags, settings);
}

BRIDGE_TABLE64(guest_xaudio2_64) {
    {"XAudio2Create", automatic64<&kit_XAudio2Create>, reinterpret_cast<const void *>(&kit_XAudio2Create)},
    CALL64(XAudio2CreateWithVersionInfo), CALL64(CreateAudioReverb), CALL64(CreateAudioVolumeMeter), CALL64(CreateFX),
    CALL64(X3DAudioInitialize), OWN64(X3DAudioCalculate),
    {nullptr, nullptr, nullptr}};
