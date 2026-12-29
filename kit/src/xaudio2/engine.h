/* XAudio2 without its tables: the engine, its voices and one pass of 10 milliseconds. faces.cpp puts the tables of each version
 * in front of it, and pump.cpp decides when a pass is due. The behaviour follows Microsoft's documentation. */
#ifndef KIT_XAUDIO2_ENGINE_H
#define KIT_XAUDIO2_ENGINE_H

#include "pump.h"

#include <xapo.h>
#include <xaudio2.h>

#include <SDL3/SDL.h>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>

extern "C" void kit_trace(const char *kind, const char *format, ...) __attribute__((format(printf, 2, 3)));

namespace xaudio2 {

/* One lock for all engines. It is let go of around everything that can run the program's code. */
using Guard = std::unique_lock<std::mutex>;
extern std::mutex &all;
extern std::condition_variable &changed;

template <class F> void outside(Guard &hold, F call)
{
    hold.unlock();
    call();
    hold.lock();
}

struct Filter {
    XAUDIO2_FILTER_PARAMETERS set = {LowPassFilter, 1, 1};
    std::vector<float> low, band; /* one of each per channel */

    static bool valid(const XAUDIO2_FILTER_PARAMETERS &parameters);
    bool idle() const { return set.Type == LowPassFilter && set.Frequency >= 1 && set.OneOverQ == 1; }
    void run(float *samples, uint32_t channels, size_t frames);
};

/* Reads a source voice's data, whatever its format, as floats. */
class Decoder {
  public:
    ~Decoder();
    HRESULT open(const WAVEFORMATEX *format);
    uint32_t frames_in(uint32_t bytes) const { return bytes / block * block_frames; }
    void read(const BYTE *data, uint32_t frame, uint32_t count, float *out);
    void forget() { cached_from = cached_to = 0; } /* the data may be another's now */

    uint32_t channels = 0, rate = 0, mask = 0, block = 0, block_frames = 1; /* a block of PCM is one frame */

  private:
    enum { U8, S16, S24, S32, F32, ADPCM } kind = U8;
    void *codec = nullptr;
    std::vector<int16_t> decoded;
    uint32_t cached_from = 0, cached_to = 0; /* blocks */
};

struct Voice;
struct Engine;

struct Effect {
    IXAPO *object = nullptr;
    IXAPOParameters *parameters = nullptr;
    bool enabled = true, in_place = false;
    uint32_t channels = 0;            /* that come out of it */
    std::vector<BYTE> waiting;        /* parameters for the next pass */
};
HRESULT make_effects(const XAUDIO2_EFFECT_CHAIN *chain, uint32_t channels, uint32_t rate, std::vector<Effect> &out); /* without the lock */
void end_effects(std::vector<Effect> &effects);

struct Send {
    Voice *to = nullptr;
    bool filtered = false;
    Filter filter;
    std::vector<float> levels, asked;  /* [source + destination * sources]; asked is what GetOutputMatrix tells */
    std::vector<float> gains;          /* what the last pass ended with; empty before the first */
};
struct SendWish { const void *voice; UINT32 flags; };
struct SendList { bool given = false; std::vector<SendWish> wishes; };

struct Queued {
    XAUDIO2_BUFFER data;
    uint32_t end, loop_begin, loop_end, loops, cursor;
    bool begun;
};

enum class Kind { source, submix, mastering };

struct Voice {
    Voice(Engine &engine, Kind kind) : engine(engine), kind(kind) {}
    ~Voice();

    Engine &engine;
    const Kind kind;
    void *face = nullptr;
    void (*end_face)(void *) = nullptr;

    UINT32 flags = 0, in_channels = 0, in_rate = 0, out_channels = 0, mask = 0, stage = 0;
    bool dead = false; /* destroyed by a callback, and gone with the end of the pass */
    float volume = 1, volume_asked = 1, volume_was = 1;
    std::vector<float> levels, levels_asked; /* SetChannelVolumes */
    std::vector<Send> sends;
    std::vector<Effect> effects;
    Filter filter;
    std::vector<float> input, work, spare; /* input: what others sent to it in this pass */
    bool heard = false, fresh = true;

    /* Source voices */
    Decoder decoder;
    IXAudio2VoiceCallback *callback = nullptr;
    std::deque<Queued> queue;
    std::vector<void *> flushed; /* contexts whose OnBufferEnd is still to come */
    bool started = false, tails = false, wants_start = false, counts_again = false;
    float ratio = 1, highest_ratio = 2;
    uint32_t source_rate = 0;
    uint64_t played = 0;
    std::vector<float> window; /* frames read and still needed */
    double position = 0;       /* in the window's first frame, as a part of the output rate */
    std::vector<float> before; /* a submix's last frame, for its change of rate */

    uint32_t output_rate() const;
    size_t output_frames() const { return output_rate() / 100; }
    bool sends_to(const Voice *other) const;
    Send *send_to(const void *voice);

    /* The calls of every voice */
    HRESULT operate(UINT32 set, std::function<void()> run);
    HRESULT set_sends(const SendList &list);
    HRESULT set_effects(const XAUDIO2_EFFECT_CHAIN *chain);
    HRESULT enable_effect(UINT32 index, bool on, UINT32 set);
    void effect_state(UINT32 index, BOOL *on);
    HRESULT set_effect_parameters(UINT32 index, const void *data, UINT32 bytes, UINT32 set);
    HRESULT get_effect_parameters(UINT32 index, void *data, UINT32 bytes);
    HRESULT set_filter(const XAUDIO2_FILTER_PARAMETERS *parameters, UINT32 set);
    HRESULT set_send_filter(const void *voice, const XAUDIO2_FILTER_PARAMETERS *parameters, UINT32 set);
    void send_filter(const void *voice, XAUDIO2_FILTER_PARAMETERS *out);
    HRESULT set_volume(float value, UINT32 set);
    HRESULT set_levels(UINT32 channels, const float *values, UINT32 set);
    HRESULT set_matrix(const void *voice, UINT32 from, UINT32 to, const float *values, UINT32 set);
    void matrix(const void *voice, UINT32 from, UINT32 to, float *values);
    void destroy();
    /* and of sources */
    HRESULT start(UINT32 flags, UINT32 set);
    HRESULT stop(UINT32 flags, UINT32 set);
    HRESULT submit(const XAUDIO2_BUFFER *buffer);
    HRESULT flush();
    HRESULT discontinuity();
    HRESULT exit_loop(UINT32 set);
    void state(XAUDIO2_VOICE_STATE *out);
    HRESULT set_ratio(float value, UINT32 set);
    HRESULT set_source_rate(UINT32 rate);

    /* A pass */
    void run_source(Guard &hold);
    void run_submix(Guard &hold);
    void run_mastering(Guard &hold);

    std::vector<Send> make_sends(const SendList &list, HRESULT *result);
    void take_sends(std::vector<Send> &&made);

  private:
    template <class... A, class... B> void tell(Guard &hold, void (STDMETHODCALLTYPE IXAudio2VoiceCallback::*what)(A...), B... arguments);
    void tell_flushed(Guard &hold);
    void fetch(Guard &hold, size_t frames);
    void needs(size_t *frames, size_t *advance) const;
    uint32_t bytes_missing() const;
    bool resample(Guard &hold, size_t frames);
    bool run_effects(Guard &hold, uint32_t *channels, size_t frames, bool sound);
    void mix(const std::vector<float> &samples, size_t frames, float volume_from, float volume_to);
};

struct Operation { UINT32 set; Voice *voice; std::function<void()> run; };

struct Engine {
    explicit Engine(int version) : version(version) {}

    const int version; /* the 7 of 2.7 */
    bool initialized = false, running = false, ended = false;
    std::vector<std::unique_ptr<Voice>> voices; /* a mastering voice among them */
    Voice *mastering = nullptr;
    std::vector<IXAudio2EngineCallback *> callbacks;
    std::vector<Operation> deferred, late; /* late: asked for while a pass was going on, for the next one */

    bool in_pass = false;
    DWORD pass_thread = 0;
    std::vector<float> mixed; /* what the last pass gave, in the mastering voice's output channels */
    uint64_t busy_ns = 0, asked_ns = 0, passes = 0;
    uint32_t shortest_ns = 0, longest_ns = 0, glitches = 0;

    /* pump.cpp's */
    SDL_AudioStream *stream = nullptr;
    bool bound = false, clocked = false;
    uint64_t next_tick = 0;
    int target = 0;

    bool in_callback() const { return in_pass && pass_thread == GetCurrentThreadId(); }
    void settle(Guard &hold); /* waits until no pass is going on; at once in a callback */
    Voice *find(const void *face) const;

    HRESULT create_source(const WAVEFORMATEX *format, UINT32 flags, float highest_ratio, IXAudio2VoiceCallback *callback, const SendList &sends, const XAUDIO2_EFFECT_CHAIN *chain, Voice **out);
    HRESULT create_submix(UINT32 channels, UINT32 rate, UINT32 flags, UINT32 stage, const SendList &sends, const XAUDIO2_EFFECT_CHAIN *chain, Voice **out);
    HRESULT create_mastering(UINT32 channels, UINT32 rate, UINT32 flags, const XAUDIO2_EFFECT_CHAIN *chain, Voice **out);
    HRESULT add_callback(IXAudio2EngineCallback *callback);
    void remove_callback(IXAudio2EngineCallback *callback);
    HRESULT start();
    void stop();
    HRESULT commit(UINT32 set);
    void performance(XAUDIO2_PERFORMANCE_DATA *out);
    void end(); /* the last reference is gone; it deletes itself */

    void pass(Guard &hold);
    void remove(Voice *voice, Guard &hold);

  private:
    HRESULT add(std::unique_ptr<Voice> voice, const SendList *sends, const XAUDIO2_EFFECT_CHAIN *chain, Voice **out);
    void apply(std::vector<Operation> &operations);
};

/* The levels between two sets of speakers when the program sets none. */
uint32_t usual_mask(uint32_t channels);
std::vector<float> usual_levels(uint32_t from, uint32_t from_mask, uint32_t to, uint32_t to_mask);

/* pump.cpp */
const KitXAudio2Host *pump_host(); /* null: a thread of the kit's own */
bool output_there();
void pump_start(Engine *engine);  /* with the lock */
void pump_stop(Engine *engine);
void pump_forget(Engine *engine);
void pump_wait(Guard &hold, const std::function<bool()> &ready);

/* faces.cpp */
void put_face(Voice *voice);
HRESULT make_engine(int version, REFIID iid, void **out, const char **type);

} // namespace xaudio2

#endif
