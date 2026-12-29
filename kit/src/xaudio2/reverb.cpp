/* The reverb of XAudio2 and the smaller one of CreateFX. Both are one room: a few first reflections, then eight delay lines that
 * feed each other, each losing as much as the decay time says. Not the sound of Microsoft's, whose workings are not published. */
#include "effect.h"
#include "faces.h"

#include <xapofx.h>
#include <xaudio2fx.h>

#include <algorithm>
#include <cmath>

namespace xaudio2 {

static float from_decibels(float value) { return value <= -100 ? 0 : std::pow(10.0f, value / 20); }

class Room {
  public:
    struct Shape {
        float first_ms = 5, late_ms = 5;     /* before the first reflection, and from there to the rest */
        float first_gain = 1, late_gain = 1; /* as factors */
        float decay = 1, high = 1;           /* seconds, and how much shorter it is for high tones */
        float high_from = 5000;
        float feet = 100;
        float filter_from = 5000, filter_all = 1, filter_high = 1;
        bool late = true;
    };

    void prepare(uint32_t new_rate) { rate = (float)new_rate; }
    void clear()
    {
        std::fill(past.begin(), past.end(), 0.0f);
        for (Line &one : lines) std::fill(one.data.begin(), one.data.end(), 0.0f), one.low = 0;
        filtered = 0, place = 0;
    }
    void shape(const Shape &wanted)
    {
        now = wanted;
        const size_t needed = samples(now.first_ms + now.late_ms) + samples(80) + 2;
        if (past.size() < needed) past.assign(needed, 0), place = 0;
        static const float lengths[LINES] = {29.7f, 33.1f, 37.3f, 41.1f, 43.7f, 47.9f, 53.3f, 59.9f};
        const float size = 0.35f + 0.65f * std::clamp(now.feet / 100, 0.0f, 1.0f);
        for (int i = 0; i < LINES; ++i) {
            const size_t length = std::max<size_t>(samples(lengths[i] * size), 1);
            if (lines[i].data.size() != length) lines[i].data.assign(length, 0), lines[i].place = 0;
            const float seconds = (float)length / rate;
            lines[i].keep = std::isfinite(now.decay) ? std::pow(10.0f, -3 * seconds / std::max(now.decay, 0.1f)) : 1;
            lines[i].keep_high = lines[i].keep * std::pow(now.high, seconds * 8);
        }
        damp = one_pole(now.high_from), filter = one_pole(now.filter_from);
    }
    /* One sample in, left and right out. */
    void step(float in, float *left, float *right)
    {
        filtered += filter * (in - filtered);
        const float room = now.filter_all * (filtered + (in - filtered) * now.filter_high);
        past[place] = std::fabs(room) < 1e-12f ? 0 : room;
        float l = 0, r = 0;
        static const float times[] = {0, 3.1f, 7.7f, 11.9f, 17.3f, 23.9f};
        for (int i = 0; i < 6; ++i) {
            const float part = now.first_gain * 0.4f * std::pow(0.75f, (float)i) * (i & 1 ? 1 : -1);
            (i & 1 ? l : r) += part * back(samples(now.first_ms + times[i] * now.feet / 100));
        }
        if (now.late) {
            const float feed = back(samples(now.first_ms + now.late_ms)) * 0.35f;
            float out[LINES], sum = 0;
            for (int i = 0; i < LINES; ++i) {
                Line &one = lines[i];
                const float value = one.data[one.place];
                one.low += damp * (value - one.low);
                out[i] = one.low * one.keep + (value - one.low) * one.keep_high;
                sum += out[i];
            }
            float late_l = 0, late_r = 0;
            for (int i = 0; i < LINES; ++i) { /* a mirror: what goes in has as much energy as what came out */
                Line &one = lines[i];
                const float value = feed + out[i] - sum * (2.0f / LINES);
                one.data[one.place] = std::fabs(value) < 1e-12f ? 0 : value;
                if (++one.place == one.data.size()) one.place = 0;
                (i & 1 ? late_l : late_r) += out[i];
            }
            l += late_l * now.late_gain, r += late_r * now.late_gain;
        }
        if (++place == past.size()) place = 0;
        *left = l, *right = r;
    }

  private:
    enum { LINES = 8 };
    struct Line { std::vector<float> data; size_t place = 0; float keep = 0, keep_high = 0, low = 0; } lines[LINES];
    std::vector<float> past;
    size_t place = 0;
    Shape now;
    float rate = 48000, damp = 1, filter = 1, filtered = 0;

    size_t samples(float ms) const { return (size_t)(ms * rate / 1000); }
    float one_pole(float hertz) const { return 1 - std::exp(-2 * (float)M_PI * std::min(hertz, rate / 2) / rate); }
    float back(size_t by) const { return past[(place + past.size() - std::min(by, past.size() - 1)) % past.size()]; }
};

/* Common to both: it goes on for a while after the sound ends, then says that it is silent. */
template <class P> class RoomEffect : public EffectWith<P> {
  public:
    using EffectWith<P>::EffectWith;

  protected:
    void reset() override { room.clear(), quiet = this->rate * 100; }
    void changed() override
    {
        if (!this->rate) return;
        room.prepare(this->rate);
        room.shape(shape());
    }
    virtual Room::Shape shape() const = 0;
    virtual void levels(float *dry, float *wet) const = 0;
    bool process(const float *from, float *to, size_t frames, bool sound) override
    {
        const uint32_t in = this->channels, out = this->out_channels;
        if (!sound && quiet >= this->rate) return false;
        float dry, wet, loudest = 0;
        levels(&dry, &wet);
        for (size_t i = 0; i < frames; ++i) {
            float all = 0, own[XAPO_MAX_CHANNELS], l, r;
            for (uint32_t c = 0; c < in; ++c) all += own[c] = from[i * in + c];
            room.step(all / (float)in, &l, &r);
            loudest = std::max({loudest, std::fabs(l), std::fabs(r)});
            for (uint32_t c = 0; c < out; ++c) {
                const float plain = c < in ? own[c] : in == 1 && c == 1 ? own[0] : 0;
                const bool center = out >= 5 && (c == 2 || c == 3); /* nothing of the room in the center and the bass */
                to[i * out + c] = plain * dry + (center ? 0 : out == 1 ? (l + r) / 2 : c & 1 ? r : l) * wet;
            }
        }
        quiet = sound || loudest > 1e-5f ? 0 : quiet + (uint32_t)frames;
        return true;
    }

    Room room;
    uint32_t quiet = 0;
};

class Reverb final : public RoomEffect<XAUDIO2FX_REVERB_PARAMETERS_9> {
  public:
    explicit Reverb(REFCLSID clsid) : RoomEffect(clsid, "Reverb", true)
    {
        now = {XAUDIO2FX_REVERB_DEFAULT_WET_DRY_MIX, XAUDIO2FX_REVERB_DEFAULT_REFLECTIONS_DELAY, XAUDIO2FX_REVERB_DEFAULT_REVERB_DELAY, XAUDIO2FX_REVERB_DEFAULT_REAR_DELAY,
            XAUDIO2FX_REVERB_DEFAULT_7POINT1_SIDE_DELAY, XAUDIO2FX_REVERB_DEFAULT_POSITION, XAUDIO2FX_REVERB_DEFAULT_POSITION, XAUDIO2FX_REVERB_DEFAULT_POSITION_MATRIX,
            XAUDIO2FX_REVERB_DEFAULT_POSITION_MATRIX, XAUDIO2FX_REVERB_DEFAULT_EARLY_DIFFUSION, XAUDIO2FX_REVERB_DEFAULT_LATE_DIFFUSION, XAUDIO2FX_REVERB_DEFAULT_LOW_EQ_GAIN,
            XAUDIO2FX_REVERB_DEFAULT_LOW_EQ_CUTOFF, XAUDIO2FX_REVERB_DEFAULT_HIGH_EQ_GAIN, XAUDIO2FX_REVERB_DEFAULT_HIGH_EQ_CUTOFF, XAUDIO2FX_REVERB_DEFAULT_ROOM_FILTER_FREQ,
            XAUDIO2FX_REVERB_DEFAULT_ROOM_FILTER_MAIN, XAUDIO2FX_REVERB_DEFAULT_ROOM_FILTER_HF, XAUDIO2FX_REVERB_DEFAULT_REFLECTIONS_GAIN, XAUDIO2FX_REVERB_DEFAULT_REVERB_GAIN,
            XAUDIO2FX_REVERB_DEFAULT_DECAY_TIME, XAUDIO2FX_REVERB_DEFAULT_DENSITY, XAUDIO2FX_REVERB_DEFAULT_ROOM_SIZE, XAUDIO2FX_REVERB_DEFAULT_DISABLE_LATE_FIELD};
    }

  private:
    /* The three layouts, told apart by their size: the oldest has neither SideDelay nor DisableLateField. */
    enum { SIDE = offsetof(XAUDIO2FX_REVERB_PARAMETERS_9, SideDelay), OLD = sizeof(XAUDIO2FX_REVERB_PARAMETERS_7), MIDDLE = sizeof(XAUDIO2FX_REVERB_PARAMETERS_8) };

    bool set(const void *data, UINT32 bytes) override
    {
        if (bytes != OLD && bytes != MIDDLE) return RoomEffect::set(data, bytes);
        if (!data) return false;
        XAUDIO2FX_REVERB_PARAMETERS_9 wanted = {};
        const auto from = static_cast<const BYTE *>(data);
        const auto to = reinterpret_cast<BYTE *>(&wanted);
        std::memcpy(to, from, SIDE), std::memcpy(to + SIDE + 1, from + SIDE, bytes - SIDE);
        wanted.SideDelay = XAUDIO2FX_REVERB_DEFAULT_7POINT1_SIDE_DELAY;
        return RoomEffect::set(&wanted, sizeof wanted);
    }
    void get(void *data, UINT32 bytes) override
    {
        if (bytes != OLD && bytes != MIDDLE) return RoomEffect::get(data, bytes);
        const auto from = reinterpret_cast<const BYTE *>(&now);
        if (data) std::memcpy(data, from, SIDE), std::memcpy(static_cast<BYTE *>(data) + SIDE, from + SIDE + 1, bytes - SIDE);
    }
    bool good(const XAUDIO2FX_REVERB_PARAMETERS_9 &p) const override
    {
        return within(p.WetDryMix, 0, 100) && p.ReflectionsDelay <= 300 && p.ReverbDelay <= 85 && p.LowEQGain <= 12 && p.HighEQGain <= 8 && p.LowEQCutoff <= 9 && p.HighEQCutoff <= 14
            && within(p.RoomFilterFreq, 20, 20000) && within(p.RoomFilterMain, -100, 0) && within(p.RoomFilterHF, -100, 0) && within(p.ReflectionsGain, -100, 20)
            && within(p.ReverbGain, -100, 20) && p.DecayTime >= 0.1f && within(p.Density, 0, 100) && within(p.RoomSize, 1, 100);
    }
    Room::Shape shape() const override
    {
        Room::Shape s;
        s.first_ms = (float)now.ReflectionsDelay, s.late_ms = (float)now.ReverbDelay;
        s.first_gain = from_decibels(now.ReflectionsGain), s.late_gain = from_decibels(now.ReverbGain);
        s.decay = now.DecayTime, s.high = from_decibels((float)now.HighEQGain - 8), s.high_from = 1000 + 500 * (float)now.HighEQCutoff;
        s.feet = now.RoomSize;
        s.filter_from = now.RoomFilterFreq, s.filter_all = from_decibels(now.RoomFilterMain), s.filter_high = from_decibels(now.RoomFilterHF);
        s.late = !now.DisableLateField;
        return s;
    }
    void levels(float *dry, float *wet) const override { *wet = now.WetDryMix / 100, *dry = 1 - *wet; }
};

class SmallReverb final : public RoomEffect<FXREVERB_PARAMETERS> {
  public:
    explicit SmallReverb(REFCLSID clsid) : RoomEffect(clsid, "FXReverb") { now = {FXREVERB_DEFAULT_DIFFUSION, FXREVERB_DEFAULT_ROOMSIZE}; }

  private:
    bool good(const FXREVERB_PARAMETERS &p) const override { return within(p.Diffusion, FXREVERB_MIN_DIFFUSION, FXREVERB_MAX_DIFFUSION) && within(p.RoomSize, FXREVERB_MIN_ROOMSIZE, FXREVERB_MAX_ROOMSIZE); }
    Room::Shape shape() const override
    {
        Room::Shape s;
        s.feet = 100 * now.RoomSize, s.decay = 0.3f + 2.2f * now.RoomSize;
        s.first_ms = 2 + 18 * now.RoomSize, s.late_ms = 2 + 20 * now.RoomSize;
        s.first_gain = 1.2f - now.Diffusion, s.late_gain = 0.3f + 0.7f * now.Diffusion, s.high = 0.7f;
        return s;
    }
    void levels(float *dry, float *wet) const override { *dry = 1, *wet = 0.5f; }
};

IUnknown *make_reverb(REFCLSID clsid) { return static_cast<IXAPO *>(new Reverb(clsid)); }
IUnknown *make_small_reverb(REFCLSID clsid) { return static_cast<IXAPO *>(new SmallReverb(clsid)); }

} // namespace xaudio2
