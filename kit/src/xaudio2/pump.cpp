/* When the engines' passes are due. With a sound device: while less than `target` milliseconds wait in its stream. On a virtual
 * clock: one for every 10 milliseconds of it, and nothing is played, so that a run is the same every time. */
#include "engine.h"
#include "faces.h"
#include "pump.h"

#include "../window/clock.h"
#include "../window/sound_shared.h"

#include <algorithm>
#include <chrono>
#include <thread>

namespace xaudio2 {

static const KitXAudio2Host *host; /* null: a thread of the kit's own */
static bool offline, started;
static uint64_t news; /* counts what the loop has to look at */
static std::vector<Engine *> &engines = *new std::vector<Engine *>;

enum { PASS = 10, OWN_TARGET = 30, TURN_TARGET = 40, HIGHEST_TARGET = 120 };

bool output_there() { return offline || kit_clock_is_virtual() || kit_sound_output() != 0; }

void pump_wait(Guard &hold, const std::function<bool()> &ready)
{
    if (!host) return changed.wait(hold, ready);
    while (!ready()) { /* its threads take turns, so nothing changes between the answer and the lock */
        hold.unlock();
        host->wait([](void *context) { return (*static_cast<const std::function<bool()> *>(context))(); }, const_cast<std::function<bool()> *>(&ready), INFINITE, true);
        hold.lock();
    }
}

static int queued_ms(const Engine *engine)
{
    const int bytes = SDL_GetAudioStreamQueued(engine->stream);
    return (int)((int64_t)bytes * 1000 / ((int64_t)sizeof(float) * engine->mastering->out_channels * engine->mastering->in_rate));
}

/* Milliseconds until the next pass; 0 when it is due. */
static int due_in(Engine *engine)
{
    if (engine->stream) {
        const int queued = queued_ms(engine);
        if (!queued && engine->passes && engine->target < HIGHEST_TARGET && engine->clocked) ++engine->glitches, engine->target = std::min<int>(engine->target + PASS, HIGHEST_TARGET);
        return std::max(0, queued + PASS - engine->target);
    }
    const uint64_t now = kit_ticks();
    if (!engine->clocked || (!kit_clock_is_virtual() && engine->next_tick + 100 < now)) engine->clocked = true, engine->next_tick = now;
    return engine->next_tick > now ? (int)(engine->next_tick - now) : 0;
}

static void play(Engine *engine)
{
    engine->next_tick += PASS;
    if (!engine->stream) return;
    engine->clocked = true; /* from now on an empty stream is a gap */
    SDL_PutAudioStreamData(engine->stream, engine->mixed.data(), (int)(engine->mixed.size() * sizeof(float)));
}

static void loop()
{
    Guard hold(all);
    for (;;) {
        int rest = -1;
        for (size_t i = 0; i < engines.size(); ++i) {
            Engine *engine = engines[i];
            int wait = 0;
            for (int passes = 0; passes < HIGHEST_TARGET / PASS && engine->running && engine->mastering && !(wait = due_in(engine)); ++passes) {
                engine->pass(hold);
                if (engine->ended) break;
                if (engine->mastering && !engine->mixed.empty()) play(engine);
            }
            if (engine->ended) { /* its last reference went in a callback */
                outside(hold, [&] { engine->end(); });
                rest = 0;
                break;
            }
            if (engine->running && engine->mastering) rest = rest < 0 ? wait : std::min(rest, wait);
        }
        if (!rest) rest = 1;
        const uint64_t seen = news;
        const auto woken = [seen] { return news != seen; };
        if (host) {
            const std::function<bool()> ready = woken;
            hold.unlock();
            host->wait([](void *context) { return (*static_cast<const std::function<bool()> *>(context))(); }, const_cast<std::function<bool()> *>(&ready), rest < 0 ? INFINITE : (uint32_t)rest, rest >= 0);
            hold.lock();
        } else if (rest < 0) changed.wait(hold, woken);
        else changed.wait_for(hold, std::chrono::milliseconds(kit_clock_is_virtual() ? 1 : rest), woken);
    }
}

void pump_start(Engine *engine)
{
    if (offline || !engine->mastering) return;
    if (std::find(engines.begin(), engines.end(), engine) == engines.end()) engines.push_back(engine);
    if (!engine->stream && !kit_clock_is_virtual()) {
        const SDL_AudioSpec from = {SDL_AUDIO_F32, (int)engine->mastering->out_channels, (int)engine->mastering->in_rate};
        engine->stream = SDL_CreateAudioStream(&from, nullptr); /* what comes out is the device's own format */
        if (!engine->stream) fprintf(stderr, "no sound for XAudio2: %s\n", SDL_GetError()); /* more channels than SDL mixes */
        engine->target = host ? TURN_TARGET : OWN_TARGET;
    }
    if (engine->stream && !engine->bound) engine->bound = SDL_BindAudioStream(kit_sound_output(), engine->stream);
    engine->clocked = false;
    ++news;
    changed.notify_all();
    if (started) return;
    started = true;
    if (host) host->start(loop);
    else std::thread(loop).detach();
}

/* What was mixed already is played when the engine starts again. */
void pump_stop(Engine *engine)
{
    if (engine->bound) SDL_UnbindAudioStream(engine->stream), engine->bound = false;
    engine->clocked = false;
}

void pump_forget(Engine *engine)
{
    engines.erase(std::remove(engines.begin(), engines.end(), engine), engines.end());
    if (engine->stream) SDL_DestroyAudioStream(engine->stream), engine->stream = nullptr;
    ++news;
}

} // namespace xaudio2

using namespace xaudio2;

extern "C" void kit_xaudio2_host(const KitXAudio2Host *wanted) { host = wanted; }
const KitXAudio2Host *xaudio2::pump_host() { return host; }
extern "C" int kit_xaudio2_version(IUnknown *object)
{
    const Engine *engine = engine_of(object);
    return engine ? engine->version : -1;
}
extern "C" void kit_xaudio2_offline(bool wanted) { offline = wanted; }
extern "C" uint32_t kit_xaudio2_pass(IUnknown *object, float *out, uint32_t room)
{
    Engine *engine = engine_of(object);
    if (!engine) return 0;
    Guard hold(all);
    if (!engine->running || engine->in_pass) return 0;
    engine->pass(hold);
    if (engine->ended) return outside(hold, [&] { engine->end(); }), 0;
    const auto count = (uint32_t)std::min<size_t>(engine->mixed.size(), room);
    std::copy_n(engine->mixed.begin(), engine->mastering ? count : 0, out);
    return engine->mastering ? count : 0;
}
