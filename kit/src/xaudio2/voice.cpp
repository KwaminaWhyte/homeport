/* What all voices have: where they send to, effects, filters and volumes; and the submix and mastering voices' part of a pass. */
#include "engine.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace xaudio2 {

/* -- Filters ----------------------------------------------------------------------------- */

bool Filter::valid(const XAUDIO2_FILTER_PARAMETERS &p)
{
    return p.Type >= LowPassFilter && p.Type <= HighPassOnePoleFilter && p.Frequency >= 0 && p.Frequency <= XAUDIO2_MAX_FILTER_FREQUENCY
        && (p.Type >= LowPassOnePoleFilter || (p.OneOverQ > 0 && p.OneOverQ <= XAUDIO2_MAX_FILTER_ONEOVERQ));
}

void Filter::run(float *samples, uint32_t channels, size_t frames)
{
    if (low.size() != channels) low.assign(channels, 0), band.assign(channels, 0);
    if (idle()) { /* as the formula would leave it: nothing kept but the last sample */
        for (uint32_t c = 0; c < channels && frames; ++c) low[c] = samples[(frames - 1) * channels + c], band[c] = 0;
        return;
    }
    const float f = set.Frequency, q = set.OneOverQ;
    for (uint32_t c = 0; c < channels; ++c) {
        float yl = low[c], yb = band[c];
        for (size_t i = 0; i < frames; ++i) {
            float &sample = samples[i * channels + c];
            const float x = sample;
            if (set.Type >= LowPassOnePoleFilter) {
                yl += f * (x - yl);
                sample = set.Type == LowPassOnePoleFilter ? yl : x - yl;
                continue;
            }
            yl += f * yb;
            const float yh = x - yl - q * yb;
            yb += f * yh;
            sample = set.Type == LowPassFilter ? yl : set.Type == BandPassFilter ? yb : set.Type == HighPassFilter ? yh : yl + yh;
        }
        low[c] = std::isfinite(yl) ? yl : 0, band[c] = std::isfinite(yb) ? yb : 0;
    }
}

/* -- Effects ----------------------------------------------------------------------------- */

static WAVEFORMATEX float_format(uint32_t channels, uint32_t rate)
{
    WAVEFORMATEX f = {};
    f.wFormatTag = WAVE_FORMAT_IEEE_FLOAT, f.nChannels = (WORD)channels, f.nSamplesPerSec = rate;
    f.wBitsPerSample = 32, f.nBlockAlign = (WORD)(channels * 4), f.nAvgBytesPerSec = rate * channels * 4;
    return f;
}

static HRESULT lock_effect(Effect &effect, uint32_t channels, uint32_t rate)
{
    const WAVEFORMATEX in = float_format(channels, rate), out = float_format(effect.channels, rate);
    WAVEFORMATEX *better = nullptr; /* what it would take instead */
    HRESULT result = effect.object->IsInputFormatSupported(&out, &in, &better);
    CoTaskMemFree(better), better = nullptr;
    if (SUCCEEDED(result)) result = effect.object->IsOutputFormatSupported(&in, &out, &better);
    CoTaskMemFree(better);
    const XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS from = {&in, rate / 100}, to = {&out, rate / 100};
    return SUCCEEDED(result) ? effect.object->LockForProcess(1, &from, 1, &to) : result;
}

HRESULT make_effects(const XAUDIO2_EFFECT_CHAIN *chain, uint32_t channels, uint32_t rate, std::vector<Effect> &out)
{
    if (!chain->pEffectDescriptors) return E_INVALIDARG;
    std::vector<Effect> made;
    HRESULT result = S_OK;
    for (UINT32 i = 0; i < chain->EffectCount && SUCCEEDED(result); ++i) {
        const XAUDIO2_EFFECT_DESCRIPTOR &wish = chain->pEffectDescriptors[i];
        Effect effect;
        result = XAUDIO2_E_XAPO_CREATION_FAILED;
        if (!wish.pEffect || !wish.OutputChannels || wish.OutputChannels > XAUDIO2_MAX_AUDIO_CHANNELS) break;
        const auto ask = [&](REFIID first, REFIID second, void **object) {
            if (FAILED(wish.pEffect->QueryInterface(first, object)) || !*object) {
                *object = nullptr;
                if (FAILED(wish.pEffect->QueryInterface(second, object))) *object = nullptr;
            }
        };
        ask(IID_IXAPO_8, IID_IXAPO_7, (void **)&effect.object);
        if (!effect.object) break;
        ask(IID_IXAPOParameters_8, IID_IXAPOParameters_7, (void **)&effect.parameters);
        effect.enabled = wish.InitialState != FALSE, effect.channels = wish.OutputChannels;
        XAPO_REGISTRATION_PROPERTIES *about = nullptr;
        if (SUCCEEDED(effect.object->GetRegistrationProperties(&about)) && about) {
            effect.in_place = (about->Flags & (XAPO_FLAG_INPLACE_SUPPORTED | XAPO_FLAG_INPLACE_REQUIRED)) && channels == effect.channels;
            CoTaskMemFree(about);
        }
        result = lock_effect(effect, channels, rate);
        if (FAILED(result)) {
            if (effect.parameters) effect.parameters->Release();
            effect.object->Release();
            break;
        }
        channels = effect.channels;
        made.push_back(std::move(effect));
    }
    if (FAILED(result)) end_effects(made);
    else out = std::move(made);
    return result;
}

void end_effects(std::vector<Effect> &effects)
{
    for (Effect &one : effects) {
        one.object->UnlockForProcess();
        if (one.parameters) one.parameters->Release();
        one.object->Release();
    }
    effects.clear();
}

/* Runs `work` through the effects. Without sound the buffer holds zeros, and an effect may still give its tail. */
bool Voice::run_effects(Guard &hold, uint32_t *channels, size_t frames, bool sound)
{
    for (Effect &one : effects) {
        const std::vector<BYTE> parameters = std::move(one.waiting);
        one.waiting.clear();
        if (!one.in_place) spare.assign(frames * one.channels, 0);
        XAPO_PROCESS_BUFFER_PARAMETERS in = {work.data(), sound ? XAPO_BUFFER_VALID : XAPO_BUFFER_SILENT, (UINT32)frames}, out = in;
        if (!one.in_place) out.pBuffer = spare.data(), out.BufferFlags = XAPO_BUFFER_VALID;
        const BOOL enabled = one.enabled;
        outside(hold, [&] {
            if (!parameters.empty() && one.parameters) one.parameters->SetParameters(parameters.data(), (UINT32)parameters.size());
            one.object->Process(1, &in, 1, &out, enabled);
        });
        if (!one.in_place) std::swap(work, spare);
        *channels = one.channels;
        sound = out.BufferFlags == XAPO_BUFFER_VALID;
        if (!sound) std::fill(work.begin(), work.end(), 0.0f);
    }
    return sound;
}

/* -- Where it goes ------------------------------------------------------------------------- */

Voice::~Voice()
{
    end_effects(effects);
    if (pump_host() && pump_host()->voice_gone) pump_host()->voice_gone(face);
    if (end_face) end_face(face);
}

uint32_t Voice::output_rate() const
{
    if (kind == Kind::mastering) return in_rate;
    if (!sends.empty()) return sends[0].to->in_rate;
    return engine.mastering ? engine.mastering->in_rate : in_rate;
}

bool Voice::sends_to(const Voice *other) const
{
    return std::any_of(sends.begin(), sends.end(), [other](const Send &one) { return one.to == other; });
}

Send *Voice::send_to(const void *voice)
{
    if (!voice) return sends.size() == 1 ? &sends[0] : nullptr;
    for (Send &one : sends) if (one.to->face == voice) return &one;
    return nullptr;
}

std::vector<Send> Voice::make_sends(const SendList &list, HRESULT *result)
{
    std::vector<Send> made;
    *result = S_OK;
    if (!list.given) {
        if (!engine.mastering) return *result = XAUDIO2_E_INVALID_CALL, made;
        made.push_back({});
        made[0].to = engine.mastering;
    }
    for (const SendWish &wish : list.wishes) {
        Voice *to = engine.find(wish.voice);
        const bool wrong = !to || to == this || to->kind == Kind::source || (kind == Kind::submix && to->kind == Kind::submix && to->stage <= stage)
            || (!made.empty() && to->in_rate != made[0].to->in_rate);
        if (wrong) return *result = XAUDIO2_E_INVALID_CALL, std::vector<Send>();
        Send send;
        send.to = to, send.filtered = (wish.flags & XAUDIO2_SEND_USEFILTER) != 0;
        made.push_back(std::move(send));
    }
    return made;
}

void Voice::take_sends(std::vector<Send> &&made)
{
    sends = std::move(made);
    for (Send &one : sends) one.levels = one.asked = usual_levels(out_channels, out_channels == in_channels ? mask : 0, one.to->in_channels, one.to->mask);
    fresh = true, before.clear();
}

/* Adds samples to what each voice it sends to gets. Changes of volume are spread over the pass, so that they do not click. */
void Voice::mix(const std::vector<float> &samples, size_t frames, float from, float to)
{
    std::vector<float> filtered;
    for (Send &send : sends) {
        const float *data = samples.data();
        if (send.filtered) {
            filtered.assign(samples.begin(), samples.begin() + (ptrdiff_t)(frames * out_channels));
            send.filter.run(filtered.data(), out_channels, frames);
            data = filtered.data();
        }
        const uint32_t targets = send.to->in_channels;
        const bool first = send.gains.size() != send.levels.size() || fresh;
        send.gains.resize(send.levels.size());
        float *out = send.to->input.data();
        for (uint32_t d = 0; d < targets; ++d) {
            for (uint32_t s = 0; s < out_channels; ++s) {
                const size_t at = s + (size_t)d * out_channels;
                const float goal = send.levels[at] * levels[s] * to, start = first ? send.levels[at] * levels[s] * from : send.gains[at];
                send.gains[at] = goal;
                if (goal == 0 && start == 0) continue;
                const float step = (goal - start) / (float)frames;
                if (step == 0) for (size_t i = 0; i < frames; ++i) out[i * targets + d] += data[i * out_channels + s] * goal;
                else for (size_t i = 0; i < frames; ++i) out[i * targets + d] += data[i * out_channels + s] * (start + step * (float)(i + 1));
            }
        }
        send.to->heard = true;
    }
    fresh = false;
}

/* A submix and a mastering voice begin with their volume, and then their filter and effects. */
static void scale(std::vector<float> &samples, uint32_t channels, size_t frames, float from, float to)
{
    if (from == 1 && to == 1) return;
    const float step = (to - from) / (float)frames;
    for (size_t i = 0; i < frames; ++i) {
        const float by = step == 0 ? to : from + step * (float)(i + 1);
        for (uint32_t c = 0; c < channels; ++c) samples[i * channels + c] *= by;
    }
}

void Voice::run_submix(Guard &hold)
{
    if (dead) return;
    const bool uses_filter = flags & XAUDIO2_VOICE_USEFILTER && !filter.idle();
    if (!heard && effects.empty() && !uses_filter && before.empty()) return void(volume_was = volume);
    size_t frames = in_rate / 100;
    uint32_t channels = in_channels;
    work = input;
    scale(work, channels, frames, volume_was, volume);
    volume_was = volume;
    if (uses_filter) filter.run(work.data(), channels, frames);
    if (!effects.empty()) run_effects(hold, &channels, frames, heard || uses_filter);
    if (dead) return;

    const uint32_t from = in_rate, to = output_rate();
    if (from != to) { /* one frame late, so that it never needs one it does not have yet */
        const size_t wanted = to / 100;
        before.resize(channels, 0);
        spare.assign(wanted * channels, 0);
        for (size_t i = 0; i < wanted; ++i) {
            const uint64_t place = (uint64_t)i * from;
            const size_t whole = place / to;
            const float part = (float)(place % to) / (float)to;
            for (uint32_t c = 0; c < channels; ++c) {
                const float a = whole ? work[(whole - 1) * channels + c] : before[c], b = work[whole * channels + c];
                spare[i * channels + c] = a + (b - a) * part;
            }
        }
        std::copy_n(work.begin() + (ptrdiff_t)((frames - 1) * channels), channels, before.begin());
        if (!heard && std::all_of(before.begin(), before.end(), [](float x) { return x == 0; })) before.clear();
        std::swap(work, spare);
        frames = wanted;
    } else before.clear();
    mix(work, frames, 1, 1);
}

void Voice::run_mastering(Guard &hold)
{
    const size_t frames = in_rate / 100;
    uint32_t channels = in_channels;
    work = input;
    scale(work, channels, frames, volume_was, volume);
    volume_was = volume;
    if (!effects.empty()) run_effects(hold, &channels, frames, heard);
    engine.mixed.resize(frames * channels);
    for (size_t i = 0; i < engine.mixed.size(); ++i) engine.mixed[i] = std::isfinite(work[i]) ? std::clamp(work[i], -1.0f, 1.0f) : 0;
}

/* -- The usual levels ---------------------------------------------------------------------- */

uint32_t usual_mask(uint32_t channels)
{
    static const uint32_t masks[] = {0, SPEAKER_MONO, SPEAKER_STEREO, SPEAKER_2POINT1, SPEAKER_QUAD, SPEAKER_STEREO | SPEAKER_FRONT_CENTER | SPEAKER_SIDE_LEFT | SPEAKER_SIDE_RIGHT,
        SPEAKER_5POINT1_SURROUND, SPEAKER_5POINT1_SURROUND | SPEAKER_BACK_CENTER, SPEAKER_7POINT1_SURROUND};
    return channels < sizeof masks / sizeof *masks ? masks[channels] : 0;
}

/* The channels follow the order of the bits. */
static std::vector<uint32_t> speakers_of(uint32_t channels, uint32_t mask)
{
    std::vector<uint32_t> out;
    if (!mask) mask = usual_mask(channels);
    for (uint32_t bit = 1; bit && out.size() < channels; bit <<= 1) if (mask & bit) out.push_back(bit);
    return out;
}

static float angle_of(uint32_t speaker) /* clockwise from the front, in degrees */
{
    switch (speaker) {
    case SPEAKER_FRONT_LEFT: return 330;
    case SPEAKER_FRONT_RIGHT: return 30;
    case SPEAKER_FRONT_LEFT_OF_CENTER: return 345;
    case SPEAKER_FRONT_RIGHT_OF_CENTER: return 15;
    case SPEAKER_BACK_LEFT: return 210;
    case SPEAKER_BACK_RIGHT: return 150;
    case SPEAKER_BACK_CENTER: return 180;
    case SPEAKER_SIDE_LEFT: return 270;
    case SPEAKER_SIDE_RIGHT: return 90;
    default: return 0;
    }
}

std::vector<float> usual_levels(uint32_t from, uint32_t from_mask, uint32_t to, uint32_t to_mask)
{
    std::vector<float> levels((size_t)from * to, 0);
    const std::vector<uint32_t> sources = speakers_of(from, from_mask), targets = speakers_of(to, to_mask);
    const auto five_one = [](uint32_t mask) { return mask == SPEAKER_5POINT1 || mask == SPEAKER_5POINT1_SURROUND; };
    if (sources.size() < from || targets.size() < to || (from == 6 && to == 6 && five_one(from_mask ? from_mask : usual_mask(6)) && five_one(to_mask ? to_mask : usual_mask(6)))) {
        for (uint32_t i = 0; i < std::min(from, to); ++i) levels[i + (size_t)i * from] = 1;
        return levels;
    }
    const auto place = [&](uint32_t speaker) { return (size_t)(std::find(targets.begin(), targets.end(), speaker) - targets.begin()); };
    const size_t left = place(SPEAKER_FRONT_LEFT), right = place(SPEAKER_FRONT_RIGHT);
    const bool pair = left < to && right < to;
    for (uint32_t s = 0; s < from; ++s) {
        const uint32_t speaker = sources[s];
        if (from == 1 && speaker == SPEAKER_FRONT_CENTER && pair) {
            levels[left] = levels[right] = 1;
        } else if (place(speaker) < to) {
            levels[s + place(speaker) * from] = 1;
        } else if (speaker == SPEAKER_LOW_FREQUENCY) {
            if (pair) levels[s + left * from] = levels[s + right * from] = 0.5f;
            else levels[s] = 1;
        } else { /* shared by the nearest speaker on each side, more to the nearer */
            size_t before = to, after = to;
            float back = 0, on = 0;
            for (size_t d = 0; d < to; ++d) {
                if (targets[d] == SPEAKER_LOW_FREQUENCY) continue;
                const float away = std::fmod(angle_of(targets[d]) - angle_of(speaker) + 360, 360.0f);
                if (after == to || away < on) after = d, on = away;
                if (before == to || 360 - away < back) before = d, back = 360 - away;
            }
            if (after == to) levels[s] = 1;
            else if (after == before) levels[s + after * from] = 1;
            else levels[s + after * from] = back / (back + on), levels[s + before * from] = on / (back + on);
        }
    }
    return levels;
}

/* -- The calls ------------------------------------------------------------------------------- */

static bool good_level(float value) { return value >= -XAUDIO2_MAX_VOLUME_LEVEL && value <= XAUDIO2_MAX_VOLUME_LEVEL; }

HRESULT Voice::set_sends(const SendList &list)
{
    if (kind == Kind::mastering) return XAUDIO2_E_INVALID_CALL;
    Guard hold(all);
    if (engine.in_callback()) return XAUDIO2_E_INVALID_CALL;
    engine.settle(hold);
    HRESULT result = S_OK;
    std::vector<Send> made = make_sends(list, &result);
    if (FAILED(result)) return result;
    const uint32_t old_rate = output_rate();
    take_sends(std::move(made));
    const uint32_t rate = output_rate();
    if (kind != Kind::source || rate == old_rate) return S_OK;
    window.clear(), position = 0;
    if (effects.empty()) return S_OK;
    outside(hold, [&] { /* a source's effects work at the rate it sends */
        uint32_t channels = in_channels;
        for (Effect &one : effects) {
            one.object->UnlockForProcess();
            if (HRESULT wrong = lock_effect(one, channels, rate); FAILED(wrong)) result = wrong;
            channels = one.channels;
        }
    });
    return result;
}

HRESULT Voice::set_effects(const XAUDIO2_EFFECT_CHAIN *chain)
{
    if (chain && !chain->EffectCount) return E_INVALIDARG;
    uint32_t rate;
    {
        Guard hold(all);
        if (engine.in_callback()) return XAUDIO2_E_INVALID_CALL;
        rate = kind == Kind::source ? output_rate() : in_rate;
    }
    std::vector<Effect> made;
    if (chain) {
        HRESULT result = make_effects(chain, in_channels, rate, made);
        if (FAILED(result)) return result;
    }
    if ((made.empty() ? in_channels : made.back().channels) != out_channels) return end_effects(made), XAUDIO2_E_INVALID_CALL;
    Guard hold(all);
    engine.settle(hold);
    std::swap(effects, made);
    outside(hold, [&] { end_effects(made); });
    return S_OK;
}

HRESULT Voice::enable_effect(UINT32 index, bool on, UINT32 set)
{
    Guard hold(all);
    if (index >= effects.size()) return XAUDIO2_E_INVALID_CALL;
    return operate(set, [=, this_voice = this] { if (index < this_voice->effects.size()) this_voice->effects[index].enabled = on; });
}
void Voice::effect_state(UINT32 index, BOOL *on)
{
    Guard hold(all);
    if (on) *on = index < effects.size() && effects[index].enabled;
}

HRESULT Voice::set_effect_parameters(UINT32 index, const void *data, UINT32 bytes, UINT32 set)
{
    if (!data || !bytes) return E_INVALIDARG;
    Guard hold(all);
    if (index >= effects.size()) return XAUDIO2_E_INVALID_CALL;
    if (!effects[index].parameters) return E_NOTIMPL;
    const auto from = static_cast<const BYTE *>(data);
    std::vector<BYTE> copy(from, from + bytes);
    const bool now = !engine.running;
    HRESULT result = operate(set, [index, copy, this_voice = this] { if (index < this_voice->effects.size()) this_voice->effects[index].waiting = copy; });
    if (now) { /* no pass will do it */
        IXAPOParameters *to = effects[index].parameters;
        effects[index].waiting.clear();
        outside(hold, [&] { to->SetParameters(copy.data(), bytes); });
    }
    return result;
}
HRESULT Voice::get_effect_parameters(UINT32 index, void *data, UINT32 bytes)
{
    if (!data || !bytes) return E_INVALIDARG;
    Guard hold(all);
    if (index >= effects.size()) return XAUDIO2_E_INVALID_CALL;
    IXAPOParameters *from = effects[index].parameters;
    if (!from) return E_NOTIMPL;
    outside(hold, [&] { from->GetParameters(data, bytes); });
    return S_OK;
}

HRESULT Voice::set_filter(const XAUDIO2_FILTER_PARAMETERS *parameters, UINT32 set)
{
    if (!parameters || !Filter::valid(*parameters)) return E_INVALIDARG;
    if (kind == Kind::mastering || !(flags & XAUDIO2_VOICE_USEFILTER)) return XAUDIO2_E_INVALID_CALL;
    Guard hold(all);
    return operate(set, [p = *parameters, this_voice = this] { this_voice->filter.set = p; });
}
HRESULT Voice::set_send_filter(const void *voice, const XAUDIO2_FILTER_PARAMETERS *parameters, UINT32 set)
{
    if (!parameters || !Filter::valid(*parameters)) return E_INVALIDARG;
    Guard hold(all);
    const Send *send = send_to(voice);
    if (!send || !send->filtered) return XAUDIO2_E_INVALID_CALL;
    return operate(set, [p = *parameters, to = send->to->face, this_voice = this] { if (Send *one = this_voice->send_to(to)) one->filter.set = p; });
}
void Voice::send_filter(const void *voice, XAUDIO2_FILTER_PARAMETERS *out)
{
    Guard hold(all);
    const Send *send = send_to(voice);
    if (out) *out = send ? send->filter.set : Filter().set;
}

HRESULT Voice::set_volume(float value, UINT32 set)
{
    if (!good_level(value)) return E_INVALIDARG;
    Guard hold(all);
    volume_asked = value;
    return operate(set, [value, this_voice = this] { this_voice->volume = value; });
}

HRESULT Voice::set_levels(UINT32 channels, const float *values, UINT32 set)
{
    if (!values) return E_INVALIDARG;
    if (kind == Kind::mastering || channels != out_channels) return XAUDIO2_E_INVALID_CALL;
    if (!std::all_of(values, values + channels, good_level)) return E_INVALIDARG;
    Guard hold(all);
    levels_asked.assign(values, values + channels);
    return operate(set, [copy = levels_asked, this_voice = this] { this_voice->levels = copy; });
}

HRESULT Voice::set_matrix(const void *voice, UINT32 from, UINT32 to, const float *values, UINT32 set)
{
    if (!values) return E_INVALIDARG;
    Guard hold(all);
    Send *send = send_to(voice);
    if (!send || from != out_channels || to != send->to->in_channels) return XAUDIO2_E_INVALID_CALL;
    if (!std::all_of(values, values + from * to, good_level)) return E_INVALIDARG;
    send->asked.assign(values, values + from * to);
    return operate(set, [copy = send->asked, to = send->to->face, this_voice = this] {
        Send *one = this_voice->send_to(to);
        if (one && one->levels.size() == copy.size()) one->levels = copy;
    });
}
void Voice::matrix(const void *voice, UINT32 from, UINT32 to, float *values)
{
    Guard hold(all);
    const Send *send = send_to(voice);
    if (values && send && from == out_channels && to == send->to->in_channels) std::copy(send->asked.begin(), send->asked.end(), values);
}

void Voice::destroy()
{
    Guard hold(all);
    for (const auto &other : engine.voices) {
        if (other.get() == this || other->dead || !other->sends_to(this)) continue;
        kit_trace("audio", "XAudio2: a voice that others send to was not destroyed");
        return;
    }
    if (engine.in_callback()) {
        dead = true; /* its memory goes when the pass is over */
        if (kind != Kind::mastering) sends.clear();
        return;
    }
    engine.settle(hold);
    engine.remove(this, hold);
}

} // namespace xaudio2
