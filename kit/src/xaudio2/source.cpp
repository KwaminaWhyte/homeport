/* Source voices: the queue of buffers, loops, pitch and the calls back into the program. */
#include "engine.h"

#include <algorithm>
#include <cmath>

namespace xaudio2 {

template <class... A, class... B> void Voice::tell(Guard &hold, void (STDMETHODCALLTYPE IXAudio2VoiceCallback::*what)(A...), B... arguments)
{
    if (callback && !dead) outside(hold, [&] { (callback->*what)(arguments...); });
}

void Voice::tell_flushed(Guard &hold)
{
    while (!flushed.empty() && !dead) {
        void *context = flushed.front();
        flushed.erase(flushed.begin());
        tell(hold, &IXAudio2VoiceCallback::OnBufferEnd, context);
    }
}

/* Reads frames into the window until it has that many or the queue is empty. The callbacks may change the queue. */
void Voice::fetch(Guard &hold, size_t frames)
{
    while (window.size() / in_channels < frames && !dead) {
        tell_flushed(hold);
        if (queue.empty() || dead) return;
        Queued &front = queue.front();
        if (!front.begun) {
            front.begun = true;
            decoder.forget();
            tell(hold, &IXAudio2VoiceCallback::OnBufferStart, front.data.pContext);
            continue;
        }
        const uint32_t limit = front.loops ? front.loop_end : front.end;
        const size_t have = window.size(), room = frames - have / in_channels;
        const auto count = (uint32_t)std::min<size_t>(room, limit > front.cursor ? limit - front.cursor : 0);
        window.resize(have + (size_t)count * in_channels);
        decoder.read(front.data.pAudioData, front.cursor, count, window.data() + have);
        front.cursor += count, played += count;
        if (front.cursor < limit) continue;
        void *const context = front.data.pContext;
        if (front.loops) {
            if (front.loops != XAUDIO2_LOOP_INFINITE) --front.loops;
            front.cursor = front.loop_begin;
            tell(hold, &IXAudio2VoiceCallback::OnLoopEnd, context);
            continue;
        }
        const bool stream_end = front.data.Flags & XAUDIO2_END_OF_STREAM;
        queue.pop_front();
        if (stream_end) played = 0;
        tell(hold, &IXAudio2VoiceCallback::OnBufferEnd, context);
        if (stream_end) tell(hold, &IXAudio2VoiceCallback::OnStreamEnd);
    }
}

/* How many frames a pass looks at, and how many it leaves behind. */
void Voice::needs(size_t *frames, size_t *advance) const
{
    const double unit = output_rate(), step = (double)source_rate * ratio, count = (double)output_frames();
    const double last = position + (count - 1) * step;
    *frames = (size_t)std::floor(last / unit) + 1 + (std::fmod(last, unit) != 0);
    *advance = (size_t)std::floor((position + count * step) / unit);
}

uint32_t Voice::bytes_missing() const
{
    size_t frames, advance;
    needs(&frames, &advance);
    const size_t wanted = std::max(frames, advance);
    size_t have = window.size() / in_channels;
    for (const Queued &one : queue) {
        if (one.loops || have >= wanted) return 0;
        have += one.end - one.cursor;
    }
    if (have >= wanted) return 0;
    const size_t blocks = (wanted - have + decoder.block_frames - 1) / decoder.block_frames;
    return (uint32_t)(blocks * decoder.block);
}

bool Voice::resample(Guard &hold, size_t frames)
{
    const double unit = output_rate(), step = (double)source_rate * ratio;
    size_t wanted, advance;
    needs(&wanted, &advance);
    fetch(hold, std::max(wanted, advance));
    const uint32_t channels = in_channels;
    const size_t have = window.size() / channels;
    work.assign(frames * channels, 0);
    for (size_t i = 0; i < frames; ++i) {
        const double place = position + (double)i * step;
        const auto whole = (size_t)std::floor(place / unit);
        if (whole >= have) break;
        const auto part = (float)((place - (double)whole * unit) / unit);
        const float *a = &window[whole * channels], *b = whole + 1 < have ? a + channels : a;
        for (uint32_t c = 0; c < channels; ++c) work[i * channels + c] = part == 0 ? a[c] : a[c] + (b[c] - a[c]) * part;
    }
    if (have < std::max(wanted, advance)) window.clear(), position = 0; /* it ran dry; what comes next begins anew */
    else {
        window.erase(window.begin(), window.begin() + (ptrdiff_t)(advance * channels));
        position = position + (double)frames * step - (double)advance * unit;
    }
    return have != 0;
}

void Voice::run_source(Guard &hold)
{
    tell_flushed(hold);
    if (dead || !(started || tails)) return;
    const bool consumes = started;
    if (consumes) tell(hold, &IXAudio2VoiceCallback::OnVoiceProcessingPassStart, bytes_missing());
    if (dead) return;
    const size_t frames = output_frames();
    bool sound = false;
    if (consumes) sound = resample(hold, frames);
    else work.assign(frames * in_channels, 0);
    if (dead) return;
    const bool uses_filter = flags & XAUDIO2_VOICE_USEFILTER && !filter.idle();
    if (sound || uses_filter) {
        if (flags & XAUDIO2_VOICE_USEFILTER) filter.run(work.data(), in_channels, frames);
        sound = true;
    }
    uint32_t channels = in_channels;
    if (!effects.empty()) sound = run_effects(hold, &channels, frames, sound);
    if (dead) return;
    if (sound) mix(work, frames, volume, volume);
    else fresh = true; /* nothing to hear, so nothing that could click */
    if (consumes) tell(hold, &IXAudio2VoiceCallback::OnVoiceProcessingPassEnd);
}

/* -- The calls ------------------------------------------------------------------------------- */

HRESULT Voice::start(UINT32, UINT32 set)
{
    Guard hold(all);
    if (set == XAUDIO2_COMMIT_NOW) wants_start = true;
    return operate(set, [this] {
        if (!started) fresh = true;
        started = wants_start = true, tails = false;
    });
}

HRESULT Voice::stop(UINT32 how, UINT32 set)
{
    Guard hold(all);
    const auto run = [this, how] {
        started = wants_start = false, tails = (how & XAUDIO2_PLAY_TAILS) != 0;
    };
    if (set == XAUDIO2_COMMIT_NOW) wants_start = false;
    if (set == XAUDIO2_COMMIT_NOW && engine.in_pass) return engine.late.push_back({set, this, run}), S_OK; /* never at once, not even in a callback */
    return operate(set, run);
}

HRESULT Voice::submit(const XAUDIO2_BUFFER *buffer)
{
    if (!buffer || !buffer->pAudioData || !buffer->AudioBytes || buffer->AudioBytes > XAUDIO2_MAX_BUFFER_BYTES) return E_INVALIDARG;
    const uint32_t total = decoder.frames_in(buffer->AudioBytes), begin = buffer->PlayLength ? buffer->PlayBegin : 0;
    Queued one = {*buffer, total, 0, 0, 0, begin, false};
    if (!total) return XAUDIO2_E_INVALID_CALL;
    if (buffer->PlayLength) {
        if (begin >= total || buffer->PlayLength > total - begin) return XAUDIO2_E_INVALID_CALL;
        one.end = begin + buffer->PlayLength;
    }
    if (buffer->LoopCount) {
        one.loops = buffer->LoopCount, one.loop_begin = buffer->LoopBegin;
        if (one.loops > XAUDIO2_LOOP_INFINITE || one.loop_begin >= one.end || buffer->LoopLength > one.end - one.loop_begin) return XAUDIO2_E_INVALID_CALL;
        one.loop_end = buffer->LoopLength ? one.loop_begin + buffer->LoopLength : one.end;
        if (one.loop_end <= begin) return XAUDIO2_E_INVALID_CALL;
    }
    Guard hold(all);
    if (queue.size() >= XAUDIO2_MAX_QUEUED_BUFFERS) return XAUDIO2_E_INVALID_CALL;
    if (counts_again) played = 0, window.clear(), position = 0, counts_again = false;
    queue.push_back(one);
    return S_OK;
}

/* What is playing now stays, unless the voice is stopped. */
HRESULT Voice::flush()
{
    Guard hold(all);
    const size_t kept = wants_start && !queue.empty() && queue.front().begun ? 1 : 0;
    for (size_t i = kept; i < queue.size(); ++i) {
        if (callback) flushed.push_back(queue[i].data.pContext);
    }
    queue.erase(queue.begin() + (ptrdiff_t)kept, queue.end());
    if (!wants_start) counts_again = true;
    return S_OK;
}

HRESULT Voice::discontinuity()
{
    Guard hold(all);
    if (!queue.empty()) queue.back().data.Flags |= XAUDIO2_END_OF_STREAM;
    return S_OK;
}

HRESULT Voice::exit_loop(UINT32 set)
{
    Guard hold(all);
    return operate(set, [this] {
        if (!queue.empty() && queue.front().cursor >= queue.front().loop_begin) queue.front().loops = 0;
    });
}

void Voice::state(XAUDIO2_VOICE_STATE *out)
{
    if (!out) return;
    Guard hold(all);
    out->pCurrentBufferContext = !queue.empty() ? queue.front().data.pContext : !flushed.empty() ? flushed.front() : nullptr;
    out->BuffersQueued = (UINT32)(queue.size() + flushed.size());
    out->SamplesPlayed = played;
}

HRESULT Voice::set_ratio(float value, UINT32 set)
{
    if (flags & (XAUDIO2_VOICE_NOPITCH | XAUDIO2_VOICE_NOSRC)) return XAUDIO2_E_INVALID_CALL;
    if (std::isnan(value)) return E_INVALIDARG;
    value = std::clamp(value, XAUDIO2_MIN_FREQ_RATIO, highest_ratio);
    Guard hold(all);
    return operate(set, [this, value] { ratio = value; });
}

HRESULT Voice::set_source_rate(UINT32 rate)
{
    if (rate < XAUDIO2_MIN_SAMPLE_RATE || rate > XAUDIO2_MAX_SAMPLE_RATE) return E_INVALIDARG;
    Guard hold(all);
    if (flags & (XAUDIO2_VOICE_NOPITCH | XAUDIO2_VOICE_NOSRC) || !queue.empty()) return XAUDIO2_E_INVALID_CALL;
    source_rate = in_rate = decoder.rate = rate;
    window.clear(), position = 0;
    return S_OK;
}

} // namespace xaudio2
