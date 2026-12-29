/* The volume meter, and three of the four simple effects of CreateFX: equalizer, mastering limiter and echo. */
#include "effect.h"
#include "faces.h"

#include <xapofx.h>
#include <xaudio2fx.h>

#include <algorithm>
#include <cmath>

namespace xaudio2 {

/* Its parameters only go out: the levels of the last pass, written to the program's own arrays. */
class VolumeMeter final : public OwnEffect {
  public:
    explicit VolumeMeter(REFCLSID clsid) : OwnEffect(clsid, "Volume Meter") {}

  private:
    void prepare() override { peaks.assign(channels, 0), means = peaks; }
    void reset() override { prepare(); }
    bool process(const float *from, float *to, size_t frames, bool sound) override
    {
        for (uint32_t c = 0; c < channels; ++c) {
            float peak = 0;
            double sum = 0;
            for (size_t i = 0; i < frames; ++i) {
                const float value = from[i * channels + c];
                peak = std::max(peak, std::fabs(value)), sum += (double)value * value;
            }
            peaks[c] = peak, means[c] = frames ? (float)std::sqrt(sum / (double)frames) : 0;
        }
        return pass(from, to, frames), sound;
    }
    bool set(const void *, UINT32) override { return false; }
    void get(void *data, UINT32 bytes) override
    {
        if (!data) return;
        XAUDIO2FX_VOLUMEMETER_LEVELS out;
        if (bytes == 12 && pump_host() && pump_host()->place) { /* the levels of a 32-bit program */
            UINT32 words[3];
            std::memcpy(words, data, sizeof words);
            out = {static_cast<float *>(pump_host()->place(words[0])), static_cast<float *>(pump_host()->place(words[1])), words[2]};
        } else if (bytes < sizeof out) return;
        else std::memcpy(&out, data, sizeof out);
        const size_t count = std::min<size_t>(out.ChannelCount, peaks.size());
        if (out.pPeakLevels) std::copy_n(peaks.begin(), count, out.pPeakLevels);
        if (out.pRMSLevels) std::copy_n(means.begin(), count, out.pRMSLevels);
    }

    std::vector<float> peaks, means;
};

/* Four bands, each a filter that raises or lowers what is around its center. Bandwidths are in octaves. */
class Equalizer final : public EffectWith<FXEQ_PARAMETERS> {
  public:
    explicit Equalizer(REFCLSID clsid) : EffectWith(clsid, "FXEQ")
    {
        now = {FXEQ_DEFAULT_FREQUENCY_CENTER_0, FXEQ_DEFAULT_GAIN, FXEQ_DEFAULT_BANDWIDTH, FXEQ_DEFAULT_FREQUENCY_CENTER_1, FXEQ_DEFAULT_GAIN, FXEQ_DEFAULT_BANDWIDTH,
            FXEQ_DEFAULT_FREQUENCY_CENTER_2, FXEQ_DEFAULT_GAIN, FXEQ_DEFAULT_BANDWIDTH, FXEQ_DEFAULT_FREQUENCY_CENTER_3, FXEQ_DEFAULT_GAIN, FXEQ_DEFAULT_BANDWIDTH};
    }

  private:
    struct Band { double b0, b1, b2, a1, a2; bool flat; } bands[4] = {};
    struct Past { double x1, x2, y1, y2; };
    std::vector<Past> past; /* [channel * 4 + band] */

    bool good(const FXEQ_PARAMETERS &p) const override
    {
        float values[12];
        std::memcpy(values, &p, sizeof values);
        for (int i = 0; i < 12; i += 3) {
            if (!within(values[i], FXEQ_MIN_FREQUENCY_CENTER, FXEQ_MAX_FREQUENCY_CENTER) || !within(values[i + 1], FXEQ_MIN_GAIN, FXEQ_MAX_GAIN)
                || !within(values[i + 2], FXEQ_MIN_BANDWIDTH, FXEQ_MAX_BANDWIDTH)) return false;
        }
        return true;
    }
    void changed() override
    {
        if (!rate) return;
        float values[12];
        std::memcpy(values, &now, sizeof values);
        for (int i = 0; i < 4; ++i) {
            const double center = std::min<double>(values[i * 3], rate * 0.45), w = 2 * M_PI * center / rate, amount = std::sqrt((double)values[i * 3 + 1]);
            const double spread = std::sin(w) * std::sinh(M_LN2 / 2 * values[i * 3 + 2] * w / std::sin(w)), a0 = 1 + spread / amount;
            bands[i] = {(1 + spread * amount) / a0, -2 * std::cos(w) / a0, (1 - spread * amount) / a0, -2 * std::cos(w) / a0, (1 - spread / amount) / a0, values[i * 3 + 1] == 1};
        }
    }
    void reset() override { past.assign((size_t)channels * 4, {}); }
    bool process(const float *from, float *to, size_t frames, bool) override
    {
        float loudest = 0;
        for (uint32_t c = 0; c < channels; ++c) {
            for (size_t i = 0; i < frames; ++i) {
                double x = from[i * channels + c];
                for (int n = 0; n < 4; ++n) {
                    const Band &b = bands[n];
                    Past &p = past[(size_t)c * 4 + (size_t)n];
                    if (b.flat) { p = {x, p.x1, x, p.y1}; continue; }
                    const double y = b.b0 * x + b.b1 * p.x1 + b.b2 * p.x2 - b.a1 * p.y1 - b.a2 * p.y2;
                    p = {x, p.x1, y, p.y1};
                    x = y;
                }
                to[i * channels + c] = (float)x, loudest = std::max(loudest, std::fabs((float)x));
            }
        }
        return loudest > 1e-7f;
    }
};

/* Turns everything down as soon as one channel is over the threshold, and back up over Release milliseconds. A Loudness of 1000,
 * the default, is taken as full scale. */
class Limiter final : public EffectWith<FXMASTERINGLIMITER_PARAMETERS> {
  public:
    explicit Limiter(REFCLSID clsid) : EffectWith(clsid, "FXMasteringLimiter") { now = {FXMASTERINGLIMITER_DEFAULT_RELEASE, FXMASTERINGLIMITER_DEFAULT_LOUDNESS}; }

  private:
    float gain = 1, back = 0;

    bool good(const FXMASTERINGLIMITER_PARAMETERS &p) const override
    {
        return p.Release >= FXMASTERINGLIMITER_MIN_RELEASE && p.Release <= FXMASTERINGLIMITER_MAX_RELEASE && p.Loudness >= FXMASTERINGLIMITER_MIN_LOUDNESS
            && p.Loudness <= FXMASTERINGLIMITER_MAX_LOUDNESS;
    }
    void changed() override { if (rate) back = 1 - std::exp(-1000.0f / ((float)now.Release * (float)rate)); }
    void reset() override { gain = 1; }
    bool process(const float *from, float *to, size_t frames, bool sound) override
    {
        const float threshold = (float)now.Loudness / FXMASTERINGLIMITER_DEFAULT_LOUDNESS;
        for (size_t i = 0; i < frames; ++i) {
            float peak = 0;
            for (uint32_t c = 0; c < channels; ++c) peak = std::max(peak, std::fabs(from[i * channels + c]));
            const float wanted = peak > threshold ? threshold / peak : 1;
            gain = wanted < gain ? wanted : gain + (wanted - gain) * back;
            for (uint32_t c = 0; c < channels; ++c) to[i * channels + c] = from[i * channels + c] * gain;
        }
        return sound;
    }
};

class Echo final : public EffectWith<FXECHO_PARAMETERS> {
  public:
    explicit Echo(REFCLSID clsid) : EffectWith(clsid, "FXEcho") { now = {FXECHO_DEFAULT_WETDRYMIX, FXECHO_DEFAULT_FEEDBACK, FXECHO_DEFAULT_DELAY}; }

    STDMETHODIMP Initialize(const void *data, UINT32 bytes) override
    {
        FXECHO_INITDATA room;
        if (!data || bytes != sizeof room) return EffectWith::Initialize(data, bytes);
        std::memcpy(&room, data, sizeof room);
        if (!within(room.MaxDelay, FXECHO_MIN_DELAY, FXECHO_MAX_DELAY)) return E_INVALIDARG;
        longest = room.MaxDelay, now.Delay = std::min(now.Delay, longest);
        return S_OK;
    }

  private:
    float longest = FXECHO_MAX_DELAY; /* the SDK's had no way to say it */
    std::vector<float> line;
    size_t place = 0, quiet = 0;

    bool good(const FXECHO_PARAMETERS &p) const override
    {
        return within(p.WetDryMix, FXECHO_MIN_WETDRYMIX, FXECHO_MAX_WETDRYMIX) && within(p.Feedback, FXECHO_MIN_FEEDBACK, FXECHO_MAX_FEEDBACK) && within(p.Delay, FXECHO_MIN_DELAY, longest);
    }
    size_t length() const { return line.size() / channels; }
    void reset() override { line.assign(((size_t)(longest * (float)rate / 1000) + 1) * channels, 0), place = 0, quiet = length(); }
    bool process(const float *from, float *to, size_t frames, bool sound) override
    {
        const size_t size = length(), delay = std::clamp<size_t>((size_t)std::lround(now.Delay * (float)rate / 1000), 1, size);
        float loudest = 0;
        for (size_t i = 0; i < frames; ++i) {
            const size_t then = (place + size - delay) % size;
            for (uint32_t c = 0; c < channels; ++c) {
                const float dry = from[i * channels + c], wet = line[then * channels + c], kept = dry + wet * now.Feedback;
                line[place * channels + c] = std::fabs(kept) < 1e-9f ? 0 : kept;
                to[i * channels + c] = dry * (1 - now.WetDryMix) + wet * now.WetDryMix;
                loudest = std::max(loudest, std::fabs(kept));
            }
            place = (place + 1) % size;
        }
        quiet = loudest > 1e-6f ? 0 : quiet + frames;
        return sound || quiet < size;
    }
};

IUnknown *make_volume_meter(REFCLSID clsid) { return static_cast<IXAPO *>(new VolumeMeter(clsid)); }
IUnknown *make_equalizer(REFCLSID clsid) { return static_cast<IXAPO *>(new Equalizer(clsid)); }
IUnknown *make_limiter(REFCLSID clsid) { return static_cast<IXAPO *>(new Limiter(clsid)); }
IUnknown *make_echo(REFCLSID clsid) { return static_cast<IXAPO *>(new Echo(clsid)); }

} // namespace xaudio2
