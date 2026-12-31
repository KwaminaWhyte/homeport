// DirectMusic's performance: plays segments, one primary at a time and any number of secondary ones beside it. Each has a synthesizer of its own,
// so that the instruments of one song never change another's. Everything is mixed into one stream, whose thread takes turns with the program's
// calls and never lets go of a program's object.
#include "dmusic.h"

#include "../window/kit.h"
#include "../window/sound_shared.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <math.h>
#include <mutex>
#include <string.h>

enum : DWORD { LATER = DMUS_SEGF_GRID | DMUS_SEGF_BEAT | DMUS_SEGF_MEASURE };
static const double TICKS_AT_REST = 2.0 * DMUS_PPQ / MIDI_RATE; // music time in a frame while nothing plays: 120 beats a minute
static const double REFERENCES = 1e7 / MIDI_RATE;               // units of reference time in a frame

static double loudness(LONG hundredths) { return hundredths <= -9600 ? 0 : pow(10, hundredths / 2000.0); }

// The volume of an audio path, on its way to where the program wants it.
struct Level {
    double now = 1, target = 1, step = 0; // step: in one frame
    bool active = true;
    double next(uint32_t frames)
    {
        if (now == target) return now;
        now += step * frames;
        if ((step >= 0) == (now >= target)) now = target;
        return now;
    }
};

class State;
struct Voice {
    Segment *segment; // held
    std::shared_ptr<const Music> music;
    std::shared_ptr<Level> level;
    MidiSynth *synth = nullptr;
    MidiPlayer player = {};
    State *state = nullptr; // not held: it takes itself away here
    bool primary = true, queued = false, begun = false, done = false;
    DWORD repeats = 0;
    double place = 0, wait = 0, stop = -1; // frames: in the music, until it begins, until it is stopped (below 0: never)
    double loop_start = 0, loop_end = 0;
    uint32_t tail = 0;                     // what may still sound after the end
    double began_at = 0;                   // music time of the performance

    explicit Voice(Segment *from) : segment(from), music(from->music), repeats(from->repeats) { segment->AddRef(); }
    ~Voice()
    {
        rr95_midi_synth_close(synth);
        segment->Release();
    }
    void end()
    {
        if (done) return;
        done = true, tail = synth && begun ? 2 * MIDI_RATE : 0;
        rr95_midi_synth_notes_off(synth);
    }
    void go_to(double frame)
    {
        place = frame;
        if (synth) midi_player_seek(&player, frame);
    }
    // Adds up to `frames`; the rest is silence once it is over.
    void mix(float *out, uint32_t frames, double speed)
    {
        for (uint32_t at = 0; at < frames && !done;) {
            const double end = repeats ? loop_end : music->frames();
            uint32_t got;
            if (synth) {
                player.speed = speed;
                got = midi_player_mix(&player, out + 2 * at, frames - at, end);
                place = player.frame;
            } else {
                const size_t from = static_cast<size_t>(place);
                got = static_cast<uint32_t>(std::min<double>(frames - at, std::max(0.0, floor(end) - static_cast<double>(from))));
                for (uint32_t i = 0; i < 2 * got; ++i) out[2 * at + i] += music->wave[2 * from + i];
                place += got;
            }
            at += got;
            if (at == frames) break;
            if (!repeats) return end_from(out + 2 * at, frames - at);
            if (repeats != DMUS_SEG_REPEAT_INFINITE) --repeats;
            go_to(loop_start);
        }
        if (done) end_from(out, frames);
    }

  private:
    void end_from(float *out, uint32_t frames)
    {
        end();
        const uint32_t part = std::min(tail, frames);
        if (part) rr95_midi_synth_mix(synth, out, part);
        tail -= part;
    }
};

// What the stream's thread and the program share.
struct Band {
    std::mutex turn;
    std::vector<std::unique_ptr<Voice>> voices;
    double music = 0, volume = 1; // music: the performance's music time
    float tempo = 1;
    bool closed = false;

    Voice *current() const // the primary that plays
    {
        for (const auto &voice : voices) {
            if (voice->primary && voice->begun && !voice->done) return voice.get();
        }
        return nullptr;
    }
    double ticks_in_a_frame() const
    {
        const Voice *leader = current();
        if (!leader) return TICKS_AT_REST * tempo;
        return (leader->music->time_of(leader->place + 1) - leader->music->time_of(leader->place)) * tempo;
    }
    void mix(float *out, uint32_t frames)
    {
        std::vector<float> &part = scratch_;
        part.resize(2 * frames);
        for (size_t i = 0; i < voices.size(); ++i) {
            Voice &voice = *voices[i];
            uint32_t skip = 0;
            if (voice.done && !voice.tail) continue;
            if (!voice.begun && !voice.done) {
                if (voice.queued && current()) continue;
                if (voice.stop >= 0 && (voice.stop -= frames) <= 0) voice.end();
                if (voice.done || voice.wait >= frames) {
                    voice.wait -= frames;
                    continue;
                }
                skip = static_cast<uint32_t>(std::max(0.0, voice.wait));
                if (voice.primary) {
                    if (Voice *before = current()) before->end();
                }
                voice.begun = true, voice.began_at = music + skip * ticks_in_a_frame();
            } else if (voice.stop >= 0 && (voice.stop -= frames) <= 0) voice.end();
            std::fill(part.begin(), part.end(), 0.0f);
            voice.mix(part.data() + 2 * skip, frames - skip, tempo);
            const double from = (voice.level->active ? voice.level->now : 0) * volume, to = (voice.level->active ? voice.level->next(frames) : 0) * volume;
            for (uint32_t f = 0; f < frames; ++f) {
                const float gain = static_cast<float>(from + (to - from) * f / frames);
                out[2 * f] += part[2 * f] * gain, out[2 * f + 1] += part[2 * f + 1] * gain;
            }
        }
        music += frames * ticks_in_a_frame();
    }
    // Only the program's threads do this: a voice holds a segment.
    std::vector<std::unique_ptr<Voice>> take_finished()
    {
        std::vector<std::unique_ptr<Voice>> gone;
        for (auto &voice : voices) {
            if (voice->done && !voice->tail) gone.push_back(std::move(voice));
        }
        voices.erase(std::remove(voices.begin(), voices.end(), nullptr), voices.end());
        return gone;
    }

  private:
    std::vector<float> scratch_;
};
using Turn = std::lock_guard<std::mutex>;

static void SDLCALL feed(void *user, SDL_AudioStream *stream, int wanted, int)
{
    enum : int { MOST = 512, FRAME = 2 * sizeof(float) };
    float out[2 * MOST];
    Band *band = static_cast<Band *>(user);
    for (int left = (wanted + FRAME - 1) / FRAME; left > 0;) {
        const int frames = std::min<int>(left, MOST);
        memset(out, 0, sizeof out);
        {
            Turn turn(band->turn);
            if (!band->closed) band->mix(out, static_cast<uint32_t>(frames));
        }
        if (!SDL_PutAudioStreamData(stream, out, frames * FRAME)) return;
        left -= frames;
    }
}

// What a program holds of a segment that it started. It outlives the voice, and the performance.
class State final : public Counted<IDirectMusicSegmentState> {
  public:
    State(std::shared_ptr<Band> band, Voice *voice) : band_(std::move(band)), segment_(voice->segment), voice_(voice), start_(segment_->start)
    {
        segment_->AddRef();
        voice->state = this;
    }
    void forget() { began_ = voice_->began_at, voice_ = nullptr; } // with the turn
    STDMETHODIMP GetRepeats(DWORD *out) override
    {
        Turn turn(band_->turn);
        return give(out, voice_ ? voice_->repeats : 0u);
    }
    STDMETHODIMP GetSegment(IDirectMusicSegment8 **out) override { return out ? (segment_->AddRef(), *out = segment_, S_OK) : E_POINTER; }
    STDMETHODIMP GetStartTime(MUSIC_TIME *out) override
    {
        Turn turn(band_->turn);
        return give(out, static_cast<MUSIC_TIME>(lround(voice_ ? voice_->began_at : began_)));
    }
    STDMETHODIMP GetSeek(MUSIC_TIME *out) override
    {
        Turn turn(band_->turn);
        return give(out, static_cast<MUSIC_TIME>(voice_ ? lround(voice_->music->time_of(voice_->place)) : 0));
    }
    STDMETHODIMP GetStartPoint(MUSIC_TIME *out) override { return give(out, start_); }

  private:
    ~State() override
    {
        {
            Turn turn(band_->turn);
            if (voice_) voice_->state = nullptr;
        }
        segment_->Release();
    }
    template <class T> static HRESULT give(T *out, T value) { return out ? (*out = value, S_OK) : E_POINTER; }
    bool knows(REFIID iid) const override
    {
        static const GUID STATE = {0xA3AFDCC7, 0xD3EE, 0x11D1, {0xBC, 0x8D, 0x00, 0xA0, 0xC9, 0x22, 0xE6, 0xEB}}, STATE8 = {0xA50E4730, 0x0AE4, 0x48A7, {0x98, 0x39, 0xBC, 0x04, 0xBF, 0xE0, 0x77, 0x72}};
        return iid == STATE || iid == STATE8;
    }
    std::shared_ptr<Band> band_;
    Segment *segment_;
    Voice *voice_;
    MUSIC_TIME start_;
    double began_ = 0;
};

class Path final : public Counted<IDirectMusicAudioPath> {
  public:
    Path(std::shared_ptr<Band> band, bool active) : level(std::make_shared<Level>()), band_(std::move(band)) { level->active = active; }
    const std::shared_ptr<Level> level;
    STDMETHODIMP GetObjectInPath(DWORD, DWORD, DWORD, REFGUID, DWORD, REFGUID, void **out) override { return out ? (*out = nullptr, DMUS_E_NOT_FOUND) : E_POINTER; }
    STDMETHODIMP Activate(BOOL activate) override
    {
        Turn turn(band_->turn);
        return level->active == !!activate ? S_FALSE : (level->active = activate, S_OK);
    }
    STDMETHODIMP SetVolume(LONG volume, DWORD milliseconds) override
    {
        if (volume > 600 || volume < -9600) return E_INVALIDARG;
        Turn turn(band_->turn);
        level->target = loudness(volume);
        if (milliseconds) level->step = (level->target - level->now) / (milliseconds * (MIDI_RATE / 1000.0));
        else level->now = level->target;
        return S_OK;
    }
    STDMETHODIMP ConvertPChannel(DWORD channel, DWORD *out) override { return out ? (*out = channel, S_OK) : E_POINTER; }

  private:
    bool knows(REFIID iid) const override { return iid == GUID{0xC87631F5, 0x23BE, 0x4986, {0x88, 0x36, 0x05, 0x83, 0x2F, 0xCC, 0x48, 0xF9}}; }
    std::shared_ptr<Band> band_;
};

class Performance final : public Counted<IDirectMusicPerformance8> {
  public:
    STDMETHODIMP Init(IDirectMusic **music, LPDIRECTSOUND, HWND) override
    {
        if (music && !*music) return E_NOTIMPL; // it wants the object below, which deals in ports
        return start();
    }
    STDMETHODIMP InitAudio(IDirectMusic **music, IDirectSound **sound, HWND hwnd, DWORD path, DWORD, DWORD, DMUS_AUDIOPARAMS *) override
    {
        if (music && !*music) return E_NOTIMPL;
        const HRESULT result = start();
        if (FAILED(result)) return result;
        if (sound && !*sound) {
            LPDIRECTSOUND8 made = nullptr;
            const HRESULT sounds = DirectSoundCreate8(nullptr, &made, nullptr);
            if (FAILED(sounds)) return CloseDown(), sounds;
            made->SetCooperativeLevel(hwnd, DSSCL_PRIORITY);
            *sound = reinterpret_cast<LPDIRECTSOUND>(made);
        }
        if (path) default_ = new Path(band_, true);
        return S_OK;
    }
    STDMETHODIMP CloseDown() override
    {
        if (!stream_) return S_OK;
        std::vector<std::unique_ptr<Voice>> all;
        {
            Turn turn(band_->turn);
            band_->closed = true;
            forget(band_->voices);
            all.swap(band_->voices);
        }
        SDL_SetAudioStreamGetCallback(stream_, nullptr, nullptr);
        kit_sound_end(stream_);
        stream_ = nullptr;
        if (default_) default_->Release(), default_ = nullptr;
        return S_OK;
    }

    STDMETHODIMP PlaySegment(IDirectMusicSegment8 *segment, DWORD flags, LONGLONG start, IDirectMusicSegmentState **state) override
    {
        return PlaySegmentEx(segment, nullptr, nullptr, flags, start, state, nullptr, nullptr);
    }
    STDMETHODIMP PlaySegmentEx(IUnknown *source, WCHAR *, IUnknown *transition, DWORD flags, LONGLONG at, IDirectMusicSegmentState **state, IUnknown *from, IUnknown *path) override
    {
        if (state) *state = nullptr;
        if (!source) return E_POINTER;
        if (!stream_) return E_FAIL;
        if (transition) return E_NOTIMPL;
        auto segment = dynamic_cast<Segment *>(source);
        if (!segment || !segment->music) return E_FAIL;
        auto voice = std::make_unique<Voice>(segment);
        const Music &music = *voice->music;
        if (music.song && !(voice->synth = rr95_midi_synth_open(nullptr))) return E_FAIL;
        if (auto chosen = path ? static_cast<Path *>(static_cast<IDirectMusicAudioPath *>(path)) : default_) voice->level = chosen->level;
        else voice->level = std::make_shared<Level>();
        if (flags & DMUS_SEGF_DEFAULT) flags = (flags & ~static_cast<DWORD>(DMUS_SEGF_DEFAULT)) | segment->resolution;
        voice->primary = !(flags & (DMUS_SEGF_SECONDARY | DMUS_SEGF_CONTROL)), voice->queued = flags & DMUS_SEGF_QUEUE && voice->primary;
        voice->loop_start = music.frame_of(segment->loop_start);
        voice->loop_end = segment->loop_end && segment->loop_end < segment->length ? music.frame_of(segment->loop_end) : music.frames();
        if (voice->loop_end - voice->loop_start < 1) voice->repeats = 0;
        if (voice->synth) midi_player_start(&voice->player, music.song, voice->synth);
        voice->go_to(music.frame_of(segment->start));

        std::vector<std::unique_ptr<Voice>> gone, stopped;
        Turn turn(band_->turn);
        gone = finished();
        voice->wait = voice->queued ? 0 : frames_until(at, flags);
        if (from) end_all(from);
        if (state) *state = new State(band_, voice.get());
        band_->voices.push_back(std::move(voice));
        return S_OK;
    }
    STDMETHODIMP Stop(IDirectMusicSegment8 *segment, IDirectMusicSegmentState *state, MUSIC_TIME time, DWORD flags) override
    {
        if (!segment && !state) return StopEx(nullptr, time, flags);
        const HRESULT one = segment ? StopEx(segment, time, flags) : S_OK;
        return state ? StopEx(state, time, flags) : one;
    }
    STDMETHODIMP StopEx(IUnknown *object, LONGLONG time, DWORD flags) override
    {
        std::vector<std::unique_ptr<Voice>> gone;
        Turn turn(band_->turn);
        gone = finished();
        const double wait = frames_until(time, flags);
        for (const auto &voice : band_->voices) {
            if (!is(*voice, object)) continue;
            if (wait > 0) voice->stop = wait;
            else voice->end();
        }
        return S_OK;
    }
    STDMETHODIMP IsPlaying(IDirectMusicSegment8 *segment, IDirectMusicSegmentState *state) override
    {
        if (!segment && !state) return E_POINTER;
        Turn turn(band_->turn);
        for (const auto &voice : band_->voices) {
            if (!voice->done && ((segment && is(*voice, segment)) || (state && is(*voice, state)))) return S_OK;
        }
        return S_FALSE;
    }
    STDMETHODIMP GetSegmentState(IDirectMusicSegmentState **out, MUSIC_TIME) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        Turn turn(band_->turn);
        Voice *voice = band_->current();
        if (!voice) return DMUS_E_NOT_FOUND;
        if (voice->state) voice->state->AddRef(), *out = voice->state;
        else *out = new State(band_, voice);
        return S_OK;
    }

    STDMETHODIMP GetTime(REFERENCE_TIME *now, MUSIC_TIME *music) override
    {
        Turn turn(band_->turn);
        if (now) *now = reference();
        if (music) *music = static_cast<MUSIC_TIME>(lround(band_->music));
        return S_OK;
    }
    STDMETHODIMP MusicToReferenceTime(MUSIC_TIME time, REFERENCE_TIME *out) override
    {
        if (!out) return E_POINTER;
        Turn turn(band_->turn);
        return *out = reference() + llround((time - band_->music) / band_->ticks_in_a_frame() * REFERENCES), S_OK;
    }
    STDMETHODIMP ReferenceToMusicTime(REFERENCE_TIME time, MUSIC_TIME *out) override
    {
        if (!out) return E_POINTER;
        Turn turn(band_->turn);
        return *out = static_cast<MUSIC_TIME>(lround(band_->music + static_cast<double>(time - reference()) / REFERENCES * band_->ticks_in_a_frame())), S_OK;
    }
    STDMETHODIMP GetLatencyTime(REFERENCE_TIME *out) override { return out ? (*out = reference(), S_OK) : E_POINTER; }
    STDMETHODIMP GetQueueTime(REFERENCE_TIME *out) override { return out ? (*out = reference(), S_OK) : E_POINTER; }
    STDMETHODIMP GetResolvedTime(REFERENCE_TIME time, REFERENCE_TIME *out, DWORD) override { return out ? (*out = time, S_OK) : E_POINTER; }
    STDMETHODIMP AdjustTime(REFERENCE_TIME) override { return E_NOTIMPL; }
    STDMETHODIMP SetPrepareTime(DWORD value) override { return prepare_ = value, S_OK; }
    STDMETHODIMP GetPrepareTime(DWORD *out) override { return out ? (*out = prepare_, S_OK) : E_POINTER; }
    STDMETHODIMP SetBumperLength(DWORD value) override { return bumper_ = value, S_OK; }
    STDMETHODIMP GetBumperLength(DWORD *out) override { return out ? (*out = bumper_, S_OK) : E_POINTER; }

    STDMETHODIMP SetGlobalParam(REFGUID type, void *param, DWORD size) override
    {
        if (!param || size < 4) return E_INVALIDARG;
        Turn turn(band_->turn);
        if (type == GUID_PerfMasterVolume) return memcpy(&volume_, param, 4), band_->volume = loudness(volume_), S_OK;
        if (type != GUID_PerfMasterTempo) return E_NOTIMPL;
        float tempo;
        memcpy(&tempo, param, 4);
        return tempo >= 0.01f && tempo <= 100 ? (band_->tempo = tempo, S_OK) : E_INVALIDARG;
    }
    STDMETHODIMP GetGlobalParam(REFGUID type, void *param, DWORD size) override
    {
        if (!param || size < 4) return E_INVALIDARG;
        Turn turn(band_->turn);
        if (type == GUID_PerfMasterVolume) return memcpy(param, &volume_, 4), S_OK;
        return type == GUID_PerfMasterTempo ? (memcpy(param, &band_->tempo, 4), S_OK) : E_NOTIMPL;
    }

    STDMETHODIMP CreateStandardAudioPath(DWORD type, DWORD, BOOL activate, IDirectMusicAudioPath **out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (type != DMUS_APATH_SHARED_STEREOPLUSREVERB && (type < DMUS_APATH_DYNAMIC_3D || type > DMUS_APATH_DYNAMIC_STEREO)) return E_INVALIDARG;
        return *out = new Path(band_, activate), S_OK;
    }
    STDMETHODIMP CreateAudioPath(IUnknown *, BOOL, IDirectMusicAudioPath **out) override { return none(out, E_NOTIMPL); } // from a Producer's file
    STDMETHODIMP SetDefaultAudioPath(IDirectMusicAudioPath *path) override
    {
        if (path) path->AddRef();
        if (default_) default_->Release();
        return default_ = static_cast<Path *>(path), S_OK;
    }
    STDMETHODIMP GetDefaultAudioPath(IDirectMusicAudioPath **out) override
    {
        if (!out || !default_) return none(out, DMUS_E_NOT_FOUND);
        return default_->AddRef(), *out = default_, S_OK;
    }

    // There is one synthesizer, and no choice of ports. A program that adds the usual one, NULL, has it already.
    STDMETHODIMP AddPort(IDirectMusicPort *port) override { return port ? E_NOTIMPL : S_OK; }
    STDMETHODIMP RemovePort(IDirectMusicPort *) override { return S_OK; }
    STDMETHODIMP AssignPChannelBlock(DWORD, IDirectMusicPort *port, DWORD) override { return port ? E_NOTIMPL : S_OK; }
    STDMETHODIMP AssignPChannel(DWORD, IDirectMusicPort *, DWORD, DWORD) override { return E_NOTIMPL; }
    STDMETHODIMP PChannelInfo(DWORD, IDirectMusicPort **, DWORD *, DWORD *) override { return E_NOTIMPL; }
    STDMETHODIMP DownloadInstrument(IUnknown *, DWORD, IUnknown **, void *, DWORD, IDirectMusicPort **, DWORD *, DWORD *) override { return E_NOTIMPL; }
    STDMETHODIMP Invalidate(MUSIC_TIME, DWORD) override { return S_OK; }

    // Messages, tools and notices: a program is told that it gets none, and does not wait for them.
    STDMETHODIMP SendPMsg(DMUS_PMSG *) override { return E_NOTIMPL; }
    STDMETHODIMP AllocPMsg(ULONG, DMUS_PMSG **out) override { return none(out, E_NOTIMPL); }
    STDMETHODIMP FreePMsg(DMUS_PMSG *) override { return E_NOTIMPL; }
    STDMETHODIMP ClonePMsg(DMUS_PMSG *, DMUS_PMSG **out) override { return none(out, E_NOTIMPL); }
    STDMETHODIMP GetGraph(IDirectMusicGraph **out) override { return none(out, DMUS_E_NOT_FOUND); }
    STDMETHODIMP SetGraph(IDirectMusicGraph *) override { return E_NOTIMPL; }
    STDMETHODIMP SetNotificationHandle(HANDLE, REFERENCE_TIME) override { return E_NOTIMPL; }
    STDMETHODIMP GetNotificationPMsg(DMUS_PMSG **out) override { return none(out, S_FALSE); }
    STDMETHODIMP AddNotificationType(REFGUID) override { return E_NOTIMPL; }
    STDMETHODIMP RemoveNotificationType(REFGUID) override { return E_NOTIMPL; }
    STDMETHODIMP GetParam(REFGUID, DWORD, DWORD, MUSIC_TIME, MUSIC_TIME *, void *) override { return E_NOTIMPL; }
    STDMETHODIMP GetParamEx(REFGUID, DWORD, DWORD, DWORD, MUSIC_TIME, MUSIC_TIME *, void *) override { return E_NOTIMPL; }
    STDMETHODIMP SetParam(REFGUID, DWORD, DWORD, MUSIC_TIME, void *) override { return E_NOTIMPL; }
    STDMETHODIMP MIDIToMusic(BYTE, void *, BYTE, BYTE, WORD *) override { return E_NOTIMPL; }
    STDMETHODIMP MusicToMIDI(WORD, void *, BYTE, BYTE, BYTE *) override { return E_NOTIMPL; }
    STDMETHODIMP TimeToRhythm(MUSIC_TIME, void *, WORD *, BYTE *, BYTE *, short *) override { return E_NOTIMPL; }
    STDMETHODIMP RhythmToTime(WORD, BYTE, BYTE, short, void *, MUSIC_TIME *) override { return E_NOTIMPL; }

  private:
    ~Performance() override { CloseDown(); }
    bool knows(REFIID iid) const override { return music_interface(iid, 'p'); }
    template <class T> static HRESULT none(T **out, HRESULT result) { return out ? (*out = nullptr, result) : E_POINTER; }
    static REFERENCE_TIME reference()
    {
        LARGE_INTEGER now, each;
        QueryPerformanceCounter(&now), QueryPerformanceFrequency(&each);
        return static_cast<REFERENCE_TIME>(static_cast<double>(now.QuadPart) * 1e7 / static_cast<double>(each.QuadPart));
    }
    HRESULT start()
    {
        if (stream_) return E_FAIL; // it has started
        const SDL_AudioSpec spec = {SDL_AUDIO_F32, 2, MIDI_RATE};
        if (!kit_sound_there() || !(stream_ = SDL_CreateAudioStream(&spec, nullptr))) return DSERR_NODRIVER;
        {
            Turn turn(band_->turn);
            band_->closed = false;
        }
        if (SDL_SetAudioStreamGetCallback(stream_, feed, band_.get()) && kit_sound_play(stream_)) return S_OK;
        SDL_SetAudioStreamGetCallback(stream_, nullptr, nullptr);
        kit_sound_end(stream_);
        return stream_ = nullptr, DSERR_NODRIVER;
    }

    // These have the turn.
    static void forget(const std::vector<std::unique_ptr<Voice>> &voices)
    {
        for (const auto &voice : voices) {
            if (voice->state) voice->state->forget(), voice->state = nullptr;
        }
    }
    std::vector<std::unique_ptr<Voice>> finished()
    {
        auto gone = band_->take_finished();
        return forget(gone), std::move(gone);
    }
    static bool is(const Voice &voice, const IUnknown *object)
    {
        if (!object || object == voice.segment || (voice.state && object == voice.state)) return true;
        return voice.level.use_count() > 1 && path_level(object) == voice.level.get();
    }
    static const Level *path_level(const IUnknown *object)
    {
        auto path = dynamic_cast<const Path *>(object);
        return path ? path->level.get() : nullptr;
    }
    void end_all(const IUnknown *object)
    {
        for (const auto &voice : band_->voices) {
            if (is(*voice, object)) voice->end();
        }
    }
    // Time 0 is now, or the next beat or measure of what plays. A measure has four beats here: a MIDI file's time signature is not read.
    double frames_until(LONGLONG time, DWORD flags) const
    {
        const double ticks = band_->ticks_in_a_frame();
        if (time) return std::max(0.0, flags & DMUS_SEGF_REFTIME ? static_cast<double>(time - reference()) / REFERENCES : (static_cast<double>(time) - band_->music) / ticks);
        const Voice *leader = band_->current();
        if (!(flags & LATER) || !leader) return 0;
        const double unit = flags & DMUS_SEGF_MEASURE ? 4 * DMUS_PPQ : flags & DMUS_SEGF_BEAT ? DMUS_PPQ : DMUS_PPQ / 4, place = leader->music->time_of(leader->place);
        return (ceil(place / unit) * unit - place) / ticks;
    }

    std::shared_ptr<Band> band_ = std::make_shared<Band>();
    SDL_AudioStream *stream_ = nullptr;
    Path *default_ = nullptr;
    LONG volume_ = 0;
    DWORD prepare_ = 1000, bumper_ = 50;
};

extern "C" HRESULT kit_make_music_performance(const GUID *iid, IUnknown *outer, void **out, const char **type)
{
    if (type) *type = "IDirectMusicPerformance8";
    if (outer) return CLASS_E_NOAGGREGATION;
    auto performance = new Performance;
    const HRESULT result = performance->QueryInterface(*iid, out);
    return performance->Release(), result;
}
