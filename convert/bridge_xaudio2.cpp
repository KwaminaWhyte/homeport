// XAudio2 2.0 to 2.9, its effects and X3DAudio for 32-bit programs. The voices are not IUnknown, and their tables differ between
// three groups of versions: _3 for 2.0 to 2.3, _7 for 2.4 to 2.7 and _8 for 2.8 and later (see the kit's xaudio2.h).
#include "bridge_methods.h"
#include "com_guest.h"
#include "threads.h"
#include "xaudio2_host.h"

#include <x3daudio.h>
#include <xapofx.h>
#include <xaudio2.h>
#include <xaudio2fx.h>

#include <memory>
#include <unordered_map>

static const KitXAudio2Host turns = {start_passes, wait_for_pass, [](void *voice) { com_forget(static_cast<IUnknown *>(voice)); }, [](uint32_t address) { return address ? pointer<void>(address) : nullptr; }};
static const bool takes_turns = (kit_xaudio2_host(&turns), true);

// -- The program's objects -------------------------------------------------------------

static uint32_t call_guest(uint32_t object, uint32_t slot, std::initializer_list<uint32_t> arguments = {}, uint32_t otherwise = 0)
{
    uint32_t result = otherwise;
    com_guest_call(object, slot, arguments.begin(), static_cast<int>(arguments.size()), &result);
    return result;
}
static uint32_t word(const void *context) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(context)); }

// What the kit calls in place of the program's. The same address always gives the same one, which stays for good.
template <class Host> static Host *host_of(uint32_t address)
{
    static std::unordered_map<uint32_t, std::unique_ptr<Host>> &all = *new std::unordered_map<uint32_t, std::unique_ptr<Host>>;
    if (!address) return nullptr;
    std::unique_ptr<Host> &host = all[address];
    if (!host) host = std::make_unique<Host>(address);
    return host.get();
}

namespace {

struct EngineNews final : IXAudio2EngineCallback {
    explicit EngineNews(uint32_t at) : at(at) {}
    void STDMETHODCALLTYPE OnProcessingPassStart() override { call_guest(at, 0); }
    void STDMETHODCALLTYPE OnProcessingPassEnd() override { call_guest(at, 1); }
    void STDMETHODCALLTYPE OnCriticalError(HRESULT error) override { call_guest(at, 2, {static_cast<uint32_t>(error)}); }
    const uint32_t at;
};
struct VoiceNews final : IXAudio2VoiceCallback {
    explicit VoiceNews(uint32_t at) : at(at) {}
    void STDMETHODCALLTYPE OnVoiceProcessingPassStart(UINT32 bytes) override { call_guest(at, 0, {bytes}); }
    void STDMETHODCALLTYPE OnVoiceProcessingPassEnd() override { call_guest(at, 1); }
    void STDMETHODCALLTYPE OnStreamEnd() override { call_guest(at, 2); }
    void STDMETHODCALLTYPE OnBufferStart(void *context) override { call_guest(at, 3, {word(context)}); }
    void STDMETHODCALLTYPE OnBufferEnd(void *context) override { call_guest(at, 4, {word(context)}); }
    void STDMETHODCALLTYPE OnLoopEnd(void *context) override { call_guest(at, 5, {word(context)}); }
    void STDMETHODCALLTYPE OnVoiceError(void *context, HRESULT error) override { call_guest(at, 6, {word(context), static_cast<uint32_t>(error)}); }
    const uint32_t at;
};

// Memory of the program for as long as a call lasts.
class Lent {
  public:
    explicit Lent(uint32_t bytes) : block(guest_alloc(bytes + 16)), at((block + 15) & ~15u) // its code may want 16-byte places
    {
        if (!block) guest_stop("no memory is left for an effect of XAudio2");
        std::memset(pointer<void>(at), 0, bytes);
    }
    Lent(const void *data, uint32_t bytes) : Lent(bytes) { if (bytes) std::memcpy(pointer<void>(at), data, bytes); }
    ~Lent() { guest_free(block); }
    Lent(const Lent &) = delete;
    Lent &operator=(const Lent &) = delete;

  private:
    uint32_t block;

  public:
    const uint32_t at;
};
uint32_t format_bytes(const WAVEFORMATEX *format) { return static_cast<uint32_t>(sizeof *format + (format->wFormatTag == WAVE_FORMAT_PCM ? 0 : format->cbSize)); }

struct GuestParameters final : IXAPOParameters {
    explicit GuestParameters(uint32_t at) : at(at) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override;
    ULONG STDMETHODCALLTYPE AddRef() override { return call_guest(at, 1); }
    ULONG STDMETHODCALLTYPE Release() override { return call_guest(at, 2); }
    void STDMETHODCALLTYPE SetParameters(const void *data, UINT32 bytes) override
    {
        const Lent copy(data, bytes);
        call_guest(at, 3, {copy.at, bytes});
    }
    void STDMETHODCALLTYPE GetParameters(void *data, UINT32 bytes) override
    {
        const Lent copy(data, bytes); // there may be something in it that says what is wanted
        call_guest(at, 4, {copy.at, bytes});
        std::memcpy(data, pointer<void>(copy.at), bytes);
    }
    const uint32_t at;
};

struct GuestEffect final : IXAPO {
    explicit GuestEffect(uint32_t at) : at(at) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override;
    ULONG STDMETHODCALLTYPE AddRef() override { return call_guest(at, 1); }
    ULONG STDMETHODCALLTYPE Release() override { return call_guest(at, 2); }
    HRESULT STDMETHODCALLTYPE GetRegistrationProperties(XAPO_REGISTRATION_PROPERTIES **out) override
    {
        const Lent place(4);
        const auto result = static_cast<HRESULT>(call_guest(at, 3, {place.at}, static_cast<uint32_t>(E_FAIL)));
        *out = nullptr;
        if (uint32_t made = FAILED(result) ? 0 : M32(place.at)) {
            if ((*out = static_cast<XAPO_REGISTRATION_PROPERTIES *>(CoTaskMemAlloc(sizeof **out)))) std::memcpy(static_cast<void *>(*out), pointer<void>(made), sizeof **out);
            guest_task_free(made);
        }
        return result;
    }
    HRESULT STDMETHODCALLTYPE IsInputFormatSupported(const WAVEFORMATEX *other, const WAVEFORMATEX *wanted, WAVEFORMATEX **instead) override { return supported(4, other, wanted, instead); }
    HRESULT STDMETHODCALLTYPE IsOutputFormatSupported(const WAVEFORMATEX *other, const WAVEFORMATEX *wanted, WAVEFORMATEX **instead) override { return supported(5, other, wanted, instead); }
    HRESULT STDMETHODCALLTYPE Initialize(const void *data, UINT32 bytes) override
    {
        const Lent copy(data, bytes);
        return static_cast<HRESULT>(call_guest(at, 6, {bytes ? copy.at : 0, bytes}, static_cast<uint32_t>(E_FAIL)));
    }
    void STDMETHODCALLTYPE Reset() override { call_guest(at, 7); }
    HRESULT STDMETHODCALLTYPE LockForProcess(UINT32 ins, const XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS *in, UINT32 outs, const XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS *out) override
    {
        if (ins != 1 || outs != 1) return E_INVALIDARG; // XAudio2 has one of each
        const Lent from(in->pFormat, format_bytes(in->pFormat)), to(out->pFormat, format_bytes(out->pFormat)), both(16);
        const uint32_t words[] = {from.at, in->MaxFrameCount, to.at, out->MaxFrameCount};
        std::memcpy(pointer<void>(both.at), words, sizeof words);
        in_frame = in->pFormat->nBlockAlign, out_frame = out->pFormat->nBlockAlign;
        in_most = in->MaxFrameCount, out_most = out->MaxFrameCount;
        in_place.reset(), out_place.reset();
        return static_cast<HRESULT>(call_guest(at, 8, {1, both.at, 1, both.at + 8}, static_cast<uint32_t>(E_FAIL)));
    }
    void STDMETHODCALLTYPE UnlockForProcess() override { call_guest(at, 9); }
    void STDMETHODCALLTYPE Process(UINT32, const XAPO_PROCESS_BUFFER_PARAMETERS *in, UINT32, XAPO_PROCESS_BUFFER_PARAMETERS *out, BOOL enabled) override
    {
        const bool same = in->pBuffer == out->pBuffer;
        if (!in_place) in_place = std::make_unique<Lent>(std::max(in_frame, out_frame) * std::max(in_most, out_most));
        if (!same && !out_place) out_place = std::make_unique<Lent>(out_frame * out_most);
        const uint32_t from = in_place->at, to = same ? from : out_place->at;
        std::memcpy(pointer<void>(from), in->pBuffer, std::min(in->ValidFrameCount, in_most) * in_frame);
        const Lent both(24);
        const uint32_t words[] = {from, in->BufferFlags, in->ValidFrameCount, to, out->BufferFlags, out->ValidFrameCount};
        std::memcpy(pointer<void>(both.at), words, sizeof words);
        call_guest(at, 10, {1, both.at, 1, both.at + 12, static_cast<uint32_t>(enabled)});
        out->BufferFlags = static_cast<XAPO_BUFFER_FLAGS>(M32(both.at + 16)), out->ValidFrameCount = std::min(M32(both.at + 20), out_most);
        std::memcpy(out->pBuffer, pointer<void>(to), out->ValidFrameCount * out_frame);
    }
    UINT32 STDMETHODCALLTYPE CalcInputFrames(UINT32 frames) override { return call_guest(at, 11, {frames}, frames); }
    UINT32 STDMETHODCALLTYPE CalcOutputFrames(UINT32 frames) override { return call_guest(at, 12, {frames}, frames); }

    HRESULT supported(uint32_t slot, const WAVEFORMATEX *other, const WAVEFORMATEX *wanted, WAVEFORMATEX **instead)
    {
        const Lent one(other, format_bytes(other)), two(wanted, format_bytes(wanted)), place(4);
        const auto result = static_cast<HRESULT>(call_guest(at, slot, {one.at, two.at, place.at}, static_cast<uint32_t>(E_FAIL)));
        const uint32_t made = M32(place.at);
        if (made && instead) {
            const uint32_t bytes = format_bytes(pointer<WAVEFORMATEX>(made));
            if ((*instead = static_cast<WAVEFORMATEX *>(CoTaskMemAlloc(bytes)))) std::memcpy(static_cast<void *>(*instead), pointer<void>(made), bytes);
        }
        guest_task_free(made);
        return result;
    }
    const uint32_t at;
    uint32_t in_frame = 0, out_frame = 0, in_most = 0, out_most = 0;
    std::unique_ptr<Lent> in_place, out_place;
};

HRESULT ask_guest(uint32_t object, REFIID iid, void **out)
{
    const Lent id(&iid, sizeof iid), place(4);
    const auto result = static_cast<HRESULT>(call_guest(object, 0, {id.at, place.at}, static_cast<uint32_t>(E_NOINTERFACE)));
    const uint32_t found = M32(place.at);
    *out = nullptr;
    if (FAILED(result) || !found) return FAILED(result) ? result : E_NOINTERFACE;
    if (com_type(found)) return E_NOINTERFACE; // one of the kit's, given on by the program: its own count of references would be lost
    if (iid == IID_IXAPO_7 || iid == IID_IXAPO_8) *out = static_cast<IXAPO *>(host_of<GuestEffect>(found));
    else if (iid == IID_IXAPOParameters_7 || iid == IID_IXAPOParameters_8) *out = static_cast<IXAPOParameters *>(host_of<GuestParameters>(found));
    else *out = com_any_object(found);
    return result;
}
HRESULT GuestEffect::QueryInterface(REFIID iid, void **out) { return ask_guest(at, iid, out); }
HRESULT GuestParameters::QueryInterface(REFIID iid, void **out) { return ask_guest(at, iid, out); }

// -- Structures ------------------------------------------------------------------------

template <int Family> struct Versions;
template <> struct Versions<3> {
    using Engine = IXAudio2_7; using Voice = IXAudio2Voice_3; using Source = IXAudio2SourceVoice_3; using Submix = IXAudio2SubmixVoice_3; using Mastering = IXAudio2MasteringVoice_3;
    static constexpr const char *source = "IXAudio2SourceVoice_3", *submix = "IXAudio2SubmixVoice_3", *mastering = "IXAudio2MasteringVoice_3";
};
template <> struct Versions<7> {
    using Engine = IXAudio2_7; using Voice = IXAudio2Voice_7; using Source = IXAudio2SourceVoice_7; using Submix = IXAudio2SubmixVoice_7; using Mastering = IXAudio2MasteringVoice_7;
    static constexpr const char *source = "IXAudio2SourceVoice_7", *submix = "IXAudio2SubmixVoice_7", *mastering = "IXAudio2MasteringVoice_7";
};
template <> struct Versions<8> {
    using Engine = IXAudio2_8; using Voice = IXAudio2Voice_8; using Source = IXAudio2SourceVoice_8; using Submix = IXAudio2SubmixVoice_8; using Mastering = IXAudio2MasteringVoice_8;
    static constexpr const char *source = "IXAudio2SourceVoice_8", *submix = "IXAudio2SubmixVoice_8", *mastering = "IXAudio2MasteringVoice_8";
};

// Where a voice sends to. 2.0 to 2.3: a count and a list of voices. Later: each voice has flags before it.
template <int Family> class Sends {
  public:
    explicit Sends(uint32_t at)
    {
        if (!at) return;
        const uint32_t count = M32(at), list = M32(at + 4);
        there = true, raw = {count, nullptr};
        if (!count || !list || count > 256) return; // the kit says what is wrong with it
        if constexpr (Family == 3) {
            for (uint32_t i = 0; i < count; ++i) voices.push_back(reinterpret_cast<IXAudio2Voice_3 *>(com_object(M32(list + 4 * i))));
        } else for (uint32_t i = 0; i < count; ++i) voices.push_back({M32(list + 8 * i), reinterpret_cast<typename Versions<Family>::Voice *>(com_object(M32(list + 8 * i + 4)))});
        raw = {count, voices.data()};
    }
    template <class T> const T *get() const
    {
        static_assert(sizeof(T) == sizeof raw);
        return there ? reinterpret_cast<const T *>(&raw) : nullptr;
    }

  private:
    using Entry = std::conditional_t<Family == 3, IXAudio2Voice_3 *, std::conditional_t<Family == 7, XAUDIO2_SEND_DESCRIPTOR_7, XAUDIO2_SEND_DESCRIPTOR_8>>;
#pragma pack(push, 1)
    struct Raw { uint32_t count; Entry *list; };
#pragma pack(pop)
    Raw raw = {};
    bool there = false;
    std::vector<Entry> voices;
};

class Chain {
  public:
    explicit Chain(uint32_t at)
    {
        if (!at) return;
        const uint32_t count = M32(at), list = M32(at + 4);
        there = true, raw = {count, nullptr};
        if (!count || !list || count > 256) return;
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t effect = M32(list + 12 * i);
            IUnknown *object = !effect ? nullptr : com_type(effect) ? com_object(effect) : host_of<GuestEffect>(effect);
            effects.push_back({object, static_cast<BOOL>(M32(list + 12 * i + 4)), M32(list + 12 * i + 8)});
        }
        raw.pEffectDescriptors = effects.data();
    }
    const XAUDIO2_EFFECT_CHAIN *get() const { return there ? &raw : nullptr; }

  private:
    XAUDIO2_EFFECT_CHAIN raw = {};
    bool there = false;
    std::vector<XAUDIO2_EFFECT_DESCRIPTOR> effects;
};

template <class T> T *self(Cpu *c) { return reinterpret_cast<T *>(com_object(argument(c, 0))); }
float number(Cpu *c, size_t i) { return take<float>(argument(c, i)); }
void give_voice(uint32_t out, void *voice, const char *type) { M32(out) = voice ? com_number(static_cast<IUnknown *>(voice), type) : 0; }

// -- Voices ----------------------------------------------------------------------------

template <int F> void set_outputs(Cpu *c)
{
    auto *voice = self<typename Versions<F>::Voice>(c);
    const Sends<F> sends(argument(c, 1));
    using List = std::conditional_t<F == 3, XAUDIO2_VOICE_SENDS_3, std::conditional_t<F == 7, XAUDIO2_VOICE_SENDS_7, XAUDIO2_VOICE_SENDS_8>>;
    finish(c, static_cast<uint32_t>(voice->SetOutputVoices(sends.template get<List>())), 2);
}
template <int F> void set_chain(Cpu *c)
{
    auto *voice = self<typename Versions<F>::Voice>(c);
    const Chain chain(argument(c, 1));
    finish(c, static_cast<uint32_t>(voice->SetEffectChain(chain.get())), 2);
}
template <int F> void submit(Cpu *c)
{
    auto *voice = self<typename Versions<F>::Source>(c);
    const uint32_t from = argument(c, 1), packets = argument(c, 2);
    if (!from) return finish(c, static_cast<uint32_t>(voice->SubmitSourceBuffer(nullptr)), 3);
    XAUDIO2_BUFFER buffer = {};
    buffer.Flags = M32(from), buffer.AudioBytes = M32(from + 4), buffer.pAudioData = M32(from + 8) ? pointer<BYTE>(M32(from + 8)) : nullptr;
    buffer.PlayBegin = M32(from + 12), buffer.PlayLength = M32(from + 16);
    buffer.LoopBegin = M32(from + 20), buffer.LoopLength = M32(from + 24), buffer.LoopCount = M32(from + 28);
    buffer.pContext = reinterpret_cast<void *>(static_cast<uintptr_t>(M32(from + 32)));
    XAUDIO2_BUFFER_WMA wma = {};
    if (packets) wma = {pointer<UINT32>(M32(packets)), M32(packets + 4)};
    finish(c, static_cast<uint32_t>(voice->SubmitSourceBuffer(&buffer, packets ? &wma : nullptr)), 3);
}
template <int F> void get_state(Cpu *c)
{
    auto *voice = self<typename Versions<F>::Source>(c);
    const uint32_t out = argument(c, 1);
    XAUDIO2_VOICE_STATE state = {};
    if constexpr (F == 8) voice->GetState(&state, argument(c, 2));
    else voice->GetState(&state);
    if (out) M32(out) = word(state.pCurrentBufferContext), M32(out + 4) = state.BuffersQueued, std::memcpy(pointer<void>(out + 8), &state.SamplesPlayed, 8);
    finish(c, 0, F == 8 ? 3 : 2);
}

// -- Engines ---------------------------------------------------------------------------

template <class Engine> void listen(Cpu *c) { finish(c, static_cast<uint32_t>(self<Engine>(c)->RegisterForCallbacks(host_of<EngineNews>(argument(c, 1)))), 2); }
template <class Engine> void listen_no_more(Cpu *c) { self<Engine>(c)->UnregisterForCallbacks(host_of<EngineNews>(argument(c, 1))), finish(c, 0, 2); }

template <int F> void create_source(Cpu *c)
{
    void *engine = com_object(argument(c, 0)), *made = nullptr;
    const uint32_t out = argument(c, 1), format = argument(c, 2);
    const Sends<F> sends(argument(c, 6));
    const Chain chain(argument(c, 7));
    using Create = HRESULT(STDMETHODCALLTYPE *)(void *, void **, const void *, UINT32, float, IXAudio2VoiceCallback *, const void *, const XAUDIO2_EFFECT_CHAIN *);
    const HRESULT result = method_slot<Create>(engine, F == 8 ? 5 : 8)(engine, out ? &made : nullptr, format ? pointer<void>(format) : nullptr, argument(c, 3), number(c, 4),
        host_of<VoiceNews>(argument(c, 5)), sends.template get<XAUDIO2_VOICE_SENDS_7>(), chain.get());
    if (out) give_voice(out, made, Versions<F>::source);
    finish(c, static_cast<uint32_t>(result), 8);
}
template <int F> void create_submix(Cpu *c)
{
    void *engine = com_object(argument(c, 0)), *made = nullptr;
    const uint32_t out = argument(c, 1);
    const Sends<F> sends(argument(c, 6));
    const Chain chain(argument(c, 7));
    using Create = HRESULT(STDMETHODCALLTYPE *)(void *, void **, UINT32, UINT32, UINT32, UINT32, const void *, const XAUDIO2_EFFECT_CHAIN *);
    const HRESULT result = method_slot<Create>(engine, F == 8 ? 6 : 9)(engine, out ? &made : nullptr, argument(c, 2), argument(c, 3), argument(c, 4), argument(c, 5),
        sends.template get<XAUDIO2_VOICE_SENDS_7>(), chain.get());
    if (out) give_voice(out, made, Versions<F>::submix);
    finish(c, static_cast<uint32_t>(result), 8);
}
template <int F> void create_mastering(Cpu *c)
{
    auto *engine = self<typename Versions<F>::Engine>(c);
    const uint32_t out = argument(c, 1), device = argument(c, 5);
    const Chain chain(argument(c, 6));
    void *made = nullptr;
    HRESULT result;
    if constexpr (F == 8)
        result = engine->CreateMasteringVoice(out ? reinterpret_cast<IXAudio2MasteringVoice_8 **>(&made) : nullptr, argument(c, 2), argument(c, 3), argument(c, 4),
            device ? pointer<WCHAR>(device) : nullptr, chain.get(), static_cast<AUDIO_STREAM_CATEGORY>(argument(c, 7)));
    else result = engine->CreateMasteringVoice(out ? reinterpret_cast<IXAudio2MasteringVoice_7 **>(&made) : nullptr, argument(c, 2), argument(c, 3), argument(c, 4), device, chain.get());
    if (out) give_voice(out, made, Versions<F>::mastering);
    finish(c, static_cast<uint32_t>(result), F == 8 ? 8 : 7);
}

// -- The kit's effects, when the program uses them itself --------------------------------

uint32_t give_format(WAVEFORMATEX *format)
{
    if (!format) return 0;
    const uint32_t bytes = format_bytes(format), at = guest_task_alloc(bytes);
    if (at) std::memcpy(pointer<void>(at), format, bytes);
    CoTaskMemFree(format);
    return at;
}
void effect_about(Cpu *c)
{
    XAPO_REGISTRATION_PROPERTIES *about = nullptr;
    const HRESULT result = self<IXAPO>(c)->GetRegistrationProperties(&about);
    const uint32_t at = about ? guest_task_alloc(sizeof *about) : 0;
    if (at) std::memcpy(pointer<void>(at), about, sizeof *about);
    CoTaskMemFree(about);
    M32(argument(c, 1)) = at;
    finish(c, static_cast<uint32_t>(result), 2);
}
template <auto Ask> void effect_format(Cpu *c)
{
    WAVEFORMATEX *instead = nullptr;
    const uint32_t out = argument(c, 3);
    const HRESULT result = (self<IXAPO>(c)->*Ask)(pointer<WAVEFORMATEX>(argument(c, 1)), pointer<WAVEFORMATEX>(argument(c, 2)), out ? &instead : nullptr);
    if (out) M32(out) = give_format(instead);
    finish(c, static_cast<uint32_t>(result), 4);
}
void effect_lock(Cpu *c)
{
    std::vector<XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS> sides[2];
    for (size_t side = 0; side < 2; ++side) {
        const uint32_t count = argument(c, 1 + side * 2), from = argument(c, 2 + side * 2);
        for (uint32_t i = 0; from && i < count && i < 64; ++i) sides[side].push_back({pointer<WAVEFORMATEX>(M32(from + 8 * i)), M32(from + 8 * i + 4)});
    }
    finish(c, static_cast<uint32_t>(self<IXAPO>(c)->LockForProcess(static_cast<UINT32>(sides[0].size()), sides[0].data(), static_cast<UINT32>(sides[1].size()), sides[1].data())), 5);
}
void effect_process(Cpu *c)
{
    std::vector<XAPO_PROCESS_BUFFER_PARAMETERS> sides[2];
    for (size_t side = 0; side < 2; ++side) {
        const uint32_t count = argument(c, 1 + side * 2), from = argument(c, 2 + side * 2);
        for (uint32_t i = 0; from && i < count && i < 64; ++i) sides[side].push_back({pointer<void>(M32(from + 12 * i)), static_cast<XAPO_BUFFER_FLAGS>(M32(from + 12 * i + 4)), M32(from + 12 * i + 8)});
    }
    self<IXAPO>(c)->Process(static_cast<UINT32>(sides[0].size()), sides[0].data(), static_cast<UINT32>(sides[1].size()), sides[1].data(), static_cast<BOOL>(argument(c, 5)));
    for (uint32_t i = 0; i < sides[1].size(); ++i) M32(argument(c, 4) + 12 * i + 4) = sides[1][i].BufferFlags, M32(argument(c, 4) + 12 * i + 8) = sides[1][i].ValidFrameCount;
    finish(c, 0, 6);
}

// -- Functions -------------------------------------------------------------------------

template <bool Versioned> void create_engine(Cpu *c)
{
    const uint32_t out = argument(c, 0);
    IXAudio2_8 *engine = nullptr;
    const HRESULT result = kit_XAudio2Create(out ? &engine : nullptr, argument(c, 1), argument(c, 2));
    if (out) M32(out) = engine ? com_number(engine, "IXAudio2_8") : 0;
    finish(c, static_cast<uint32_t>(result), Versioned ? 4 : 3);
}
void give_effect(Cpu *c, uint32_t out, HRESULT result, IUnknown *effect, size_t arguments)
{
    if (out) M32(out) = effect ? com_number(effect, "IUnknown") : 0;
    finish(c, static_cast<uint32_t>(result), arguments);
}
template <auto Create> void create_effect(Cpu *c)
{
    IUnknown *effect = nullptr;
    const HRESULT result = Create(argument(c, 0) ? &effect : nullptr);
    give_effect(c, argument(c, 0), result, effect, 1);
}
void create_fx(Cpu *c)
{
    IUnknown *effect = nullptr;
    // Programs of the SDK gave two arguments. The kit looks at the others only for the newer effects, whose programs give four.
    const HRESULT result = CreateFX(*pointer<GUID>(argument(c, 0)), argument(c, 1) ? &effect : nullptr, pointer<void>(argument(c, 2)), argument(c, 3));
    give_effect(c, argument(c, 1), result, effect, 0);
}

struct Curve {
    explicit Curve(uint32_t at) { if (at) curve = {pointer<X3DAUDIO_DISTANCE_CURVE_POINT>(M32(at)), M32(at + 4)}, there = true; }
    X3DAUDIO_DISTANCE_CURVE *get() { return there ? &curve : nullptr; }
    X3DAUDIO_DISTANCE_CURVE curve = {};
    bool there = false;
};
void initialize_3d(Cpu *c)
{
    finish(c, static_cast<uint32_t>(X3DAudioInitialize(argument(c, 0), number(c, 1), pointer<BYTE>(argument(c, 2)))), 0);
}
void calculate_3d(Cpu *c)
{
    const uint32_t from_listener = argument(c, 1), from_emitter = argument(c, 2), out = argument(c, 4);
    X3DAUDIO_LISTENER listener = {};
    std::memcpy(static_cast<void *>(&listener), pointer<void>(from_listener), 48);
    // The first versions had no cone here, so what lies there must look like one.
    const uint32_t cone = com_guest_readable(from_listener + 48, 4) ? M32(from_listener + 48) : 0;
    if (cone && !(cone & 3) && com_guest_readable(cone, sizeof(X3DAUDIO_CONE))) {
        auto *ears = pointer<X3DAUDIO_CONE>(cone);
        if (ears->InnerAngle >= 0 && ears->InnerAngle <= ears->OuterAngle && ears->OuterAngle <= X3DAUDIO_2PI) listener.pCone = ears;
    }
    X3DAUDIO_EMITTER emitter = {};
    emitter.pCone = M32(from_emitter) ? pointer<X3DAUDIO_CONE>(M32(from_emitter)) : nullptr;
    std::memcpy(static_cast<void *>(&emitter.OrientFront), pointer<void>(from_emitter + 4), 64); // up to ChannelRadius
    emitter.pChannelAzimuths = M32(from_emitter + 68) ? pointer<float>(M32(from_emitter + 68)) : nullptr;
    Curve curves[] = {Curve(M32(from_emitter + 72)), Curve(M32(from_emitter + 76)), Curve(M32(from_emitter + 80)), Curve(M32(from_emitter + 84)), Curve(M32(from_emitter + 88))};
    emitter.pVolumeCurve = curves[0].get(), emitter.pLFECurve = curves[1].get(), emitter.pLPFDirectCurve = curves[2].get();
    emitter.pLPFReverbCurve = curves[3].get(), emitter.pReverbCurve = curves[4].get();
    std::memcpy(&emitter.CurveDistanceScaler, pointer<void>(from_emitter + 92), 8);
    X3DAUDIO_DSP_SETTINGS settings = {};
    settings.pMatrixCoefficients = M32(out) ? pointer<float>(M32(out)) : nullptr, settings.pDelayTimes = M32(out + 4) ? pointer<float>(M32(out + 4)) : nullptr;
    std::memcpy(&settings.SrcChannelCount, pointer<void>(out + 8), 40);
    X3DAudioCalculate(pointer<BYTE>(argument(c, 0)), &listener, &emitter, argument(c, 3), &settings);
    std::memcpy(pointer<void>(out + 8), &settings.SrcChannelCount, 40);
    finish(c, 0, 0);
}

} // namespace

// The methods of each interface must be here in their order: this is what its table is made from.
#define VOICE_BEGIN(I, F) \
    {I "::GetVoiceDetails", method<0, void, Place>}, {I "::SetOutputVoices", set_outputs<F>}, {I "::SetEffectChain", set_chain<F>}, \
    {I "::EnableEffect", method<3, HRESULT, UINT32, UINT32>}, {I "::DisableEffect", method<4, HRESULT, UINT32, UINT32>}, {I "::GetEffectState", method<5, void, UINT32, Place>}, \
    {I "::SetEffectParameters", method<6, HRESULT, UINT32, Place, UINT32, UINT32>}, {I "::GetEffectParameters", method<7, HRESULT, UINT32, Place, UINT32>}, \
    {I "::SetFilterParameters", method<8, HRESULT, Place, UINT32>}, {I "::GetFilterParameters", method<9, void, Place>}
#define VOICE_FILTERS(I) \
    {I "::SetOutputFilterParameters", method<10, HRESULT, Object, Place, UINT32>}, {I "::GetOutputFilterParameters", method<11, void, Object, Place>}
#define VOICE_END(I, N) \
    {I "::SetVolume", method<N, HRESULT, float, UINT32>}, {I "::GetVolume", method<N + 1, void, Place>}, {I "::SetChannelVolumes", method<N + 2, HRESULT, UINT32, Place, UINT32>}, \
    {I "::GetChannelVolumes", method<N + 3, void, UINT32, Place>}, {I "::SetOutputMatrix", method<N + 4, HRESULT, Object, UINT32, UINT32, Place, UINT32>}, \
    {I "::GetOutputMatrix", method<N + 5, void, Object, UINT32, UINT32, Place>}, {I "::DestroyVoice", method<N + 6, void>}
#define SOURCE(I, F, N) \
    {I "::Start", method<N, HRESULT, UINT32, UINT32>}, {I "::Stop", method<N + 1, HRESULT, UINT32, UINT32>}, {I "::SubmitSourceBuffer", submit<F>}, \
    {I "::FlushSourceBuffers", method<N + 3, HRESULT>}, {I "::Discontinuity", method<N + 4, HRESULT>}, {I "::ExitLoop", method<N + 5, HRESULT, UINT32>}, {I "::GetState", get_state<F>}, \
    {I "::SetFrequencyRatio", method<N + 7, HRESULT, float, UINT32>}, {I "::GetFrequencyRatio", method<N + 8, void, Place>}, {I "::SetSourceSampleRate", method<N + 9, HRESULT, UINT32>}
#define VOICE_3(I) VOICE_BEGIN(I, 3), VOICE_END(I, 10)
#define VOICE_7(I) VOICE_BEGIN(I, 7), VOICE_FILTERS(I), VOICE_END(I, 12)
#define VOICE_8(I) VOICE_BEGIN(I, 8), VOICE_FILTERS(I), VOICE_END(I, 12)
#define UNKNOWN(I) {I "::QueryInterface", com_query}, {I "::AddRef", com_addref}, {I "::Release", com_release}
#define ENGINE_7(I, F) \
    UNKNOWN(I), {I "::GetDeviceCount", method<3, HRESULT, Place>}, {I "::GetDeviceDetails", method<4, HRESULT, UINT32, Place>}, {I "::Initialize", method<5, HRESULT, UINT32, UINT32>}, \
    {I "::RegisterForCallbacks", listen<IXAudio2_7>}, {I "::UnregisterForCallbacks", listen_no_more<IXAudio2_7>}, {I "::CreateSourceVoice", create_source<F>}, \
    {I "::CreateSubmixVoice", create_submix<F>}, {I "::CreateMasteringVoice", create_mastering<F>}, {I "::StartEngine", method<11, HRESULT>}, {I "::StopEngine", method<12, void>}, \
    {I "::CommitChanges", method<13, HRESULT, UINT32>}, {I "::GetPerformanceData", method<14, void, Place>}, {I "::SetDebugConfiguration", method<15, void, Place, Place>}

BRIDGE_TABLE(guest_bridge_xaudio2) {
    {"XAudio2Create", create_engine<false>}, {"XAudio2CreateWithVersionInfo", create_engine<true>},
    {"CreateAudioReverb", create_effect<CreateAudioReverb>}, {"CreateAudioVolumeMeter", create_effect<CreateAudioVolumeMeter>}, {"CreateFX", create_fx},
    {"X3DAudioInitialize", initialize_3d}, {"X3DAudioCalculate", calculate_3d},
    ENGINE_7("IXAudio2_3", 3), ENGINE_7("IXAudio2_7", 7),
    UNKNOWN("IXAudio2_8"), {"IXAudio2_8::RegisterForCallbacks", listen<IXAudio2_8>}, {"IXAudio2_8::UnregisterForCallbacks", listen_no_more<IXAudio2_8>},
    {"IXAudio2_8::CreateSourceVoice", create_source<8>}, {"IXAudio2_8::CreateSubmixVoice", create_submix<8>}, {"IXAudio2_8::CreateMasteringVoice", create_mastering<8>},
    {"IXAudio2_8::StartEngine", method<8, HRESULT>}, {"IXAudio2_8::StopEngine", method<9, void>}, {"IXAudio2_8::CommitChanges", method<10, HRESULT, UINT32>},
    {"IXAudio2_8::GetPerformanceData", method<11, void, Place>}, {"IXAudio2_8::SetDebugConfiguration", method<12, void, Place, Place>},
    UNKNOWN("IXAudio2Extension"), {"IXAudio2Extension::GetProcessingQuantum", method<3, void, Place, Place>}, {"IXAudio2Extension::GetProcessor", method<4, void, Place>},
    VOICE_3("IXAudio2SourceVoice_3"), SOURCE("IXAudio2SourceVoice_3", 3, 17), VOICE_3("IXAudio2SubmixVoice_3"), VOICE_3("IXAudio2MasteringVoice_3"),
    VOICE_7("IXAudio2SourceVoice_7"), SOURCE("IXAudio2SourceVoice_7", 7, 19), VOICE_7("IXAudio2SubmixVoice_7"), VOICE_7("IXAudio2MasteringVoice_7"),
    VOICE_8("IXAudio2SourceVoice_8"), SOURCE("IXAudio2SourceVoice_8", 8, 19), VOICE_8("IXAudio2SubmixVoice_8"), VOICE_8("IXAudio2MasteringVoice_8"),
    {"IXAudio2MasteringVoice_8::GetChannelMask", method<19, HRESULT, Place>},
    UNKNOWN("IXAPO"), {"IXAPO::GetRegistrationProperties", effect_about}, {"IXAPO::IsInputFormatSupported", effect_format<&IXAPO::IsInputFormatSupported>},
    {"IXAPO::IsOutputFormatSupported", effect_format<&IXAPO::IsOutputFormatSupported>}, {"IXAPO::Initialize", method<6, HRESULT, Place, UINT32>}, {"IXAPO::Reset", method<7, void>},
    {"IXAPO::LockForProcess", effect_lock}, {"IXAPO::UnlockForProcess", method<9, void>}, {"IXAPO::Process", effect_process},
    {"IXAPO::CalcInputFrames", method<11, UINT32, UINT32>}, {"IXAPO::CalcOutputFrames", method<12, UINT32, UINT32>},
    UNKNOWN("IXAPOParameters"), {"IXAPOParameters::SetParameters", method<3, void, Place, UINT32>}, {"IXAPOParameters::GetParameters", method<4, void, Place, UINT32>},
    {nullptr, nullptr}};
