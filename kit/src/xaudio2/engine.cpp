/* The engine: making voices, calls that wait for a pass or for CommitChanges, and the order of one pass. */
#include "engine.h"

#include <algorithm>
#include <chrono>

namespace xaudio2 {

/* Never destroyed: the kit's thread may outlive the program's end. */
std::mutex &all = *new std::mutex;
std::condition_variable &changed = *new std::condition_variable;

static uint64_t now_ns() { return (uint64_t)std::chrono::steady_clock::now().time_since_epoch().count(); }

void Engine::settle(Guard &hold)
{
    if (!in_callback()) pump_wait(hold, [this] { return !in_pass; });
}

Voice *Engine::find(const void *face) const
{
    for (const auto &voice : voices) if (voice->face == face && !voice->dead) return voice.get();
    return nullptr;
}

/* Makes the parts that can fail or call the program first, so a voice is there whole or not at all. */
HRESULT Engine::add(std::unique_ptr<Voice> voice, const SendList *sends, const XAUDIO2_EFFECT_CHAIN *chain, Voice **out)
{
    HRESULT result = S_OK;
    std::vector<Send> made;
    Voice *v = voice.get();
    uint32_t rate = v->in_rate;
    {
        Guard hold(all);
        if (in_callback()) return XAUDIO2_E_INVALID_CALL;
        if (v->kind == Kind::mastering ? mastering != nullptr : !mastering) return XAUDIO2_E_INVALID_CALL;
        if (sends) made = v->make_sends(*sends, &result);
        if (FAILED(result)) return result;
        if (v->kind == Kind::source) rate = made.empty() ? mastering->in_rate : made[0].to->in_rate;
    }
    v->out_channels = v->in_channels;
    if (chain && chain->EffectCount) {
        if (FAILED(result = make_effects(chain, v->in_channels, rate, v->effects))) return result;
        v->out_channels = v->effects.back().channels;
    }
    v->levels.assign(v->out_channels, 1), v->levels_asked = v->levels;
    Guard hold(all);
    if (v->kind == Kind::mastering ? mastering != nullptr : !mastering) return XAUDIO2_E_INVALID_CALL; /* another thread was faster */
    if (sends) made = v->make_sends(*sends, &result);
    if (FAILED(result)) return result;
    v->take_sends(std::move(made));
    if (v->kind == Kind::mastering) mastering = v;
    put_face(v);
    voices.push_back(std::move(voice));
    if (v->kind == Kind::mastering && running) pump_start(this);
    *out = v;
    return S_OK;
}

static bool good_rate(UINT32 rate) { return rate >= XAUDIO2_MIN_SAMPLE_RATE && rate <= XAUDIO2_MAX_SAMPLE_RATE; }

HRESULT Engine::create_source(const WAVEFORMATEX *format, UINT32 flags, float highest_ratio, IXAudio2VoiceCallback *callback, const SendList &sends,
    const XAUDIO2_EFFECT_CHAIN *chain, Voice **out)
{
    if (!format) return E_INVALIDARG;
    auto voice = std::make_unique<Voice>(*this, Kind::source);
    HRESULT result = voice->decoder.open(format);
    if (FAILED(result)) return result;
    voice->flags = flags, voice->callback = callback;
    voice->in_channels = voice->decoder.channels, voice->in_rate = voice->source_rate = voice->decoder.rate;
    voice->mask = voice->decoder.mask;
    voice->highest_ratio = std::clamp(highest_ratio, XAUDIO2_MIN_FREQ_RATIO, XAUDIO2_MAX_FREQ_RATIO);
    voice->ratio = std::min(1.0f, voice->highest_ratio);
    return add(std::move(voice), &sends, chain, out);
}

HRESULT Engine::create_submix(UINT32 channels, UINT32 rate, UINT32 flags, UINT32 stage, const SendList &sends, const XAUDIO2_EFFECT_CHAIN *chain, Voice **out)
{
    if (!channels || channels > XAUDIO2_MAX_AUDIO_CHANNELS || !good_rate(rate) || rate % XAUDIO2_QUANTUM_DENOMINATOR) return XAUDIO2_E_INVALID_CALL;
    auto voice = std::make_unique<Voice>(*this, Kind::submix);
    voice->flags = flags, voice->stage = stage;
    voice->in_channels = channels, voice->in_rate = rate, voice->mask = usual_mask(channels);
    return add(std::move(voice), &sends, chain, out);
}

HRESULT Engine::create_mastering(UINT32 channels, UINT32 rate, UINT32 flags, const XAUDIO2_EFFECT_CHAIN *chain, Voice **out)
{
    if (channels == XAUDIO2_DEFAULT_CHANNELS) channels = 2;
    if (rate == XAUDIO2_DEFAULT_SAMPLERATE) rate = 48000;
    if (channels > XAUDIO2_MAX_AUDIO_CHANNELS || !good_rate(rate)) return XAUDIO2_E_INVALID_CALL;
    rate -= rate % XAUDIO2_QUANTUM_DENOMINATOR; /* 11025 and 22050 were used with it all the same */
    if (!output_there()) return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    auto voice = std::make_unique<Voice>(*this, Kind::mastering);
    voice->flags = flags, voice->in_channels = channels, voice->in_rate = rate, voice->mask = usual_mask(channels);
    HRESULT result = add(std::move(voice), nullptr, chain, out);
    if (SUCCEEDED(result)) kit_trace("audio", "XAudio2 2.%d plays %u channels at %u Hz", version, (unsigned)channels, (unsigned)rate);
    return result;
}

HRESULT Engine::add_callback(IXAudio2EngineCallback *callback)
{
    if (!callback) return E_INVALIDARG;
    Guard hold(all);
    if (in_callback()) return XAUDIO2_E_INVALID_CALL;
    callbacks.push_back(callback);
    return S_OK;
}
void Engine::remove_callback(IXAudio2EngineCallback *callback)
{
    Guard hold(all);
    settle(hold); /* it is not called any more after this */
    auto found = std::find(callbacks.begin(), callbacks.end(), callback);
    if (found != callbacks.end()) callbacks.erase(found);
}

HRESULT Engine::start()
{
    Guard hold(all);
    running = true;
    pump_start(this);
    return S_OK;
}
void Engine::stop()
{
    Guard hold(all);
    if (in_callback()) return;
    settle(hold);
    running = false;
    pump_stop(this);
    std::vector<Operation> rest = std::move(deferred);
    deferred.clear();
    apply(rest);
}

/* Operations may be put off again by what they run, so the list is taken first. */
void Engine::apply(std::vector<Operation> &operations)
{
    std::vector<Operation> list = std::move(operations);
    operations.clear();
    for (Operation &one : list) one.run();
}

HRESULT Engine::commit(UINT32 set)
{
    Guard hold(all);
    std::vector<Operation> now, rest;
    for (Operation &one : deferred) (set == XAUDIO2_COMMIT_ALL || one.set == set ? now : rest).push_back(std::move(one));
    deferred = std::move(rest);
    if (in_pass && !in_callback()) std::move(now.begin(), now.end(), std::back_inserter(late));
    else apply(now);
    return S_OK;
}

HRESULT Voice::operate(UINT32 set, std::function<void()> run) /* with the lock */
{
    if (set != XAUDIO2_COMMIT_NOW && engine.running) engine.deferred.push_back({set, this, std::move(run)});
    else if (engine.in_pass && (!engine.in_callback() || std::any_of(engine.late.begin(), engine.late.end(), [this](const Operation &one) { return one.voice == this; })))
        engine.late.push_back({set, this, std::move(run)}); /* one that waits keeps those after it in their order */
    else run();
    return S_OK;
}

/* Takes a voice out and ends it. The caller has made sure that no pass uses it. */
void Engine::remove(Voice *voice, Guard &hold)
{
    auto is_its = [voice](const Operation &one) { return one.voice == voice; };
    deferred.erase(std::remove_if(deferred.begin(), deferred.end(), is_its), deferred.end());
    late.erase(std::remove_if(late.begin(), late.end(), is_its), late.end());
    if (voice == mastering) pump_stop(this), pump_forget(this), mastering = nullptr;
    auto place = std::find_if(voices.begin(), voices.end(), [voice](const std::unique_ptr<Voice> &one) { return one.get() == voice; });
    if (place == voices.end()) return;
    std::unique_ptr<Voice> held = std::move(*place);
    voices.erase(place);
    outside(hold, [&] { held.reset(); }); /* its effects may be the program's */
}

void Engine::end()
{
    Guard hold(all);
    if (in_callback()) return void(ended = true); /* whoever ran this pass calls again */
    settle(hold);
    running = false;
    pump_stop(this), pump_forget(this);
    while (!voices.empty()) {
        Voice *last = voices.back().get();
        last->sends.clear();
        remove(last, hold);
    }
    hold.unlock();
    delete this;
}

void Engine::pass(Guard &hold)
{
    const uint64_t began = now_ns();
    in_pass = true, pass_thread = GetCurrentThreadId();
    for (const auto &voice : voices) {
        if (voice->kind != Kind::source) voice->input.assign(voice->in_channels * (voice->in_rate / 100), 0), voice->heard = false;
    }
    if (!callbacks.empty()) {
        const std::vector<IXAudio2EngineCallback *> told = callbacks;
        outside(hold, [&] { for (IXAudio2EngineCallback *one : told) one->OnProcessingPassStart(); });
    }

    /* Voices made by another thread from here on start with the next pass. */
    std::vector<Voice *> sources, submixes;
    for (const auto &voice : voices) {
        if (voice->kind == Kind::source) sources.push_back(voice.get());
        else if (voice->kind == Kind::submix) submixes.push_back(voice.get());
    }
    std::stable_sort(submixes.begin(), submixes.end(), [](const Voice *a, const Voice *b) { return a->stage < b->stage; });
    for (Voice *voice : sources) voice->run_source(hold);
    for (Voice *voice : submixes) voice->run_submix(hold);
    if (mastering) mastering->run_mastering(hold);

    if (!callbacks.empty()) {
        const std::vector<IXAudio2EngineCallback *> told = callbacks;
        outside(hold, [&] { for (IXAudio2EngineCallback *one : told) one->OnProcessingPassEnd(); });
    }
    std::vector<Voice *> gone;
    for (const auto &voice : voices) if (voice->dead) gone.push_back(voice.get());
    for (Voice *voice : gone) remove(voice, hold);
    in_pass = false;
    apply(late);

    const uint64_t took = now_ns() - began;
    const auto shorter = (uint32_t)std::min<uint64_t>(took, UINT32_MAX);
    busy_ns += took, ++passes;
    shortest_ns = shortest_ns ? std::min(shortest_ns, shorter) : shorter, longest_ns = std::max(longest_ns, shorter);
    changed.notify_all();
}

void Engine::performance(XAUDIO2_PERFORMANCE_DATA *out)
{
    if (!out) return;
    Guard hold(all);
    const uint64_t now = now_ns();
    *out = {};
    out->AudioCyclesSinceLastQuery = busy_ns;
    out->TotalCyclesSinceLastQuery = asked_ns ? now - asked_ns : busy_ns;
    out->MinimumCyclesPerQuantum = shortest_ns, out->MaximumCyclesPerQuantum = longest_ns;
    out->GlitchesSinceEngineStarted = glitches;
    if (stream && mastering) out->CurrentLatencyInSamples = (UINT32)((size_t)std::max(0, SDL_GetAudioStreamQueued(stream)) / (sizeof(float) * mastering->out_channels));
    for (const auto &voice : voices) {
        const bool source = voice->kind == Kind::source, active = source ? voice->started : voice->kind == Kind::submix;
        out->MemoryUsageInBytes += (UINT32)(sizeof(Voice) + (voice->input.capacity() + voice->work.capacity() + voice->window.capacity()) * sizeof(float));
        out->TotalSourceVoiceCount += source, out->ActiveSourceVoiceCount += source && active, out->ActiveSubmixVoiceCount += !source && active;
        if (!active) continue;
        out->ActiveMatrixMixCount += (UINT32)voice->sends.size();
        out->ActiveResamplerCount += source ? voice->source_rate * voice->ratio != voice->output_rate() : voice->in_rate != voice->output_rate();
    }
    busy_ns = 0, asked_ns = now, shortest_ns = longest_ns = 0;
}

} // namespace xaudio2
