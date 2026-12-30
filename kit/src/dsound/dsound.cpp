/* DirectSound: buffers played by a software mixer into one SDL audio stream. The behaviour follows rr95's shim. */
#include <dsound.h>

#include "../window/clock.h"
#include "../window/settings.h"
#include "../window/sound_shared.h"
#include "mixer.h"
#include "notify.h"
#include "spatial.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <stdio.h>

extern "C" void kit_trace(const char *kind, const char *format, ...) __attribute__((format(printf, 2, 3)));

static const int OUTPUT_RATE = 44100;
enum { SHORT_MS = 70 }; /* three of the usual pieces */
static RRMixer *mixer;

static void SDLCALL feed(void *, SDL_AudioStream *stream, int wanted, int)
{
    using Clock = std::chrono::steady_clock;
    static int calls, max_wanted, total_frames;
    static double total_mix, longest_mix;
    float block[512 * 2];
    int asked = wanted;
    while (wanted > 0) {
        int frames = std::min(wanted / (int)(2 * sizeof(float)) + 1, 512);
        auto started = Clock::now();
        rr_mixer_mix(mixer, block, (uint32_t)frames);
        double mix = std::chrono::duration<double, std::milli>(Clock::now() - started).count();
        total_mix += mix, longest_mix = std::max(longest_mix, mix);
        total_frames += frames;
        SDL_PutAudioStreamData(stream, block, frames * 2 * (int)sizeof(float));
        wanted -= frames * 2 * (int)sizeof(float);
    }
    ++calls, max_wanted = std::max(max_wanted, asked);
    if (calls >= 43) {
        kit_trace("audio", "%d feeds frames=%d wanted max=%d mix avg=%.2f max=%.2f playing=%u", calls, total_frames, max_wanted,
            total_mix / calls, longest_mix, rr_mixer_playing(mixer));
        calls = max_wanted = total_frames = 0, total_mix = longest_mix = 0;
    }
}

static SDL_AudioStream *output;

/* A converted program on a virtual clock gets no device: the sound is as far as that clock, and is heard by nobody. */
static bool by_clock(void) { return kit_sound_by_clock(); }
static void up_to_now(void)
{
    static uint64_t mixed;
    float block[512 * 2];
    if (!by_clock() || !mixer) return;
    for (const uint64_t now = kit_ticks() * OUTPUT_RATE / 1000; mixed < now;) {
        const uint32_t frames = (uint32_t)std::min<uint64_t>(now - mixed, 512);
        mixed += frames;
        rr_mixer_mix(mixer, block, frames);
    }
}

/* SDL takes 1024 samples at once, 23 ms, unless it is asked for shorter pieces. */
static bool open_stream(bool short_pieces)
{
    const SDL_AudioSpec spec = {SDL_AUDIO_F32, 2, OUTPUT_RATE};
    if (short_pieces) SDL_SetHintWithPriority(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "256", SDL_HINT_DEFAULT);
    output = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, feed, NULL);
    if (short_pieces) SDL_ResetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES);
    if (!output) return false;
    const SDL_AudioDeviceID device = SDL_GetAudioStreamDevice(output);
    int frames = 0;
    SDL_AudioSpec real;
    if (SDL_GetAudioDeviceFormat(device, &real, &frames)) kit_trace("audio", "%d samples at once, %d a second", frames, real.freq);
    kit_settings_sound(device);
    return SDL_ResumeAudioStreamDevice(output);
}

/* A program that fills a short buffer round and round, as OpenAL Soft does with 32 ms, would hear parts of it twice when 23 ms are taken
 * at once. The device keeps its size when the kit's other sounds have opened it already. */
static void play_short_buffer(void)
{
    static std::atomic_flag done = ATOMIC_FLAG_INIT;
    if (by_clock() || done.test_and_set()) return;
    SDL_DestroyAudioStream(output);
    if (!open_stream(true)) fprintf(stderr, "no sound any more: %s\n", SDL_GetError());
}

/* Opened with the first buffer and kept until the program ends. */
static bool open_output(void)
{
    if (mixer) return true;
    static SDL_Mutex *guard = SDL_CreateMutex();
    const RRMixerLock lock = {[](void *user) { SDL_LockMutex((SDL_Mutex *)user); }, [](void *user) { SDL_UnlockMutex((SDL_Mutex *)user); }, guard};
    if (!(mixer = rr_mixer_create((uint32_t)OUTPUT_RATE, &lock))) return false;
    if (by_clock()) {
        kit_sound_unheard(), up_to_now(), kit_clock_tells(up_to_now);
        return true;
    }
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) && open_stream(false)) return true;
    fprintf(stderr, "no sound: %s\n", SDL_GetError());
    rr_mixer_destroy(mixer);
    mixer = NULL;
    return false;
}

template <class Interface> class Counted : public Interface {
  public:
    STDMETHODIMP_(ULONG) AddRef() override { return ++references_; }
    STDMETHODIMP_(ULONG) Release() override
    {
        ULONG left = --references_;
        if (!left) delete this;
        return left;
    }

  protected:
    virtual ~Counted() {}
    HRESULT query(REFIID wanted, REFIID own, REFIID newer, void **out)
    {
        if (!out) return DSERR_INVALIDPARAM;
        bool known = wanted == own || wanted == newer || wanted == IID_IUnknown;
        *out = known ? static_cast<Interface *>(this) : NULL;
        if (known) AddRef();
        return known ? DS_OK : DSERR_NOINTERFACE;
    }

    std::atomic<ULONG> references_{1};
};

static bool pcm_format(LPCWAVEFORMATEX format, RRSoundFormat *out)
{
    if (!format || format->wFormatTag != WAVE_FORMAT_PCM) return false;
    *out = {format->nSamplesPerSec, format->nChannels, format->wBitsPerSample};
    return rr_audio_format_valid(out) && format->nBlockAlign == out->channels * out->bits / 8;
}

class Buffer final : public Counted<IDirectSoundBuffer8>, private Placed {
  public:
    /* `sound` is NULL for the primary buffer, which stands for the whole mix. */
    Buffer(DWORD flags, RRSound *sound, const WAVEFORMATEX &format)
        : flags_(flags), sound_(sound), format_(format), frequency_(format.nSamplesPerSec)
    {
        format_.cbSize = 0;
        if (sound_ && flags_ & DSBCAPS_CTRL3D) place_ = new SoundPlace(this, *this);
        if (sound_ && flags_ & DSBCAPS_CTRLPOSITIONNOTIFY) marks_ = new SoundMarks(this, sound_);
    }
    ~Buffer() override
    {
        delete place_;
        delete marks_;
        rr_sound_release(sound_);
    }
    /* The primary buffer belongs to the sound card: it stays when a program lets go of it, even once too often. */
    STDMETHODIMP_(ULONG) Release() override
    {
        if (sound_) return Counted::Release();
        return references_ ? --references_ : 0;
    }
    static Buffer *primary(DWORD flags)
    {
        static Buffer *only = new Buffer(0, NULL, {WAVE_FORMAT_PCM, 2, 22050, 44100, 2, 8, 0});
        static bool made;
        if (made) only->AddRef();
        made = true, only->flags_ = flags;
        return only;
    }
    Buffer *duplicate() const
    {
        RRSound *copy = rr_sound_duplicate(sound_);
        if (!copy) return NULL;
        Buffer *buffer = new Buffer(flags_, copy, format_);
        buffer->volume_ = volume_, buffer->pan_ = pan_, buffer->frequency_ = frequency_;
        if (place_) buffer->place_->copy(*place_);
        return buffer;
    }

    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (out && iid == IID_IDirectSound3DBuffer && place_) return AddRef(), *out = place_, DS_OK;
        if (out && iid == IID_IDirectSoundNotify && marks_) return AddRef(), *out = marks_, DS_OK;
        if (out && iid == IID_IDirectSound3DListener && !sound_ && flags_ & DSBCAPS_CTRL3D) return *out = new_sound_listener(this), DS_OK;
        return query(iid, IID_IDirectSoundBuffer, IID_IDirectSoundBuffer8, out);
    }
    STDMETHODIMP GetCaps(LPDSBCAPS caps) override
    {
        if (!caps || caps->dwSize < sizeof *caps) return DSERR_INVALIDPARAM;
        caps->dwFlags = flags_ | DSBCAPS_LOCSOFTWARE;
        caps->dwBufferBytes = sound_ ? rr_sound_bytes(sound_) : 0;
        caps->dwUnlockTransferRate = caps->dwPlayCpuOverhead = 0;
        return DS_OK;
    }
    STDMETHODIMP GetCurrentPosition(LPDWORD play, LPDWORD write) override
    {
        if (!sound_) return DSERR_PRIOLEVELNEEDED;
        uint32_t playing, writing;
        up_to_now();
        rr_sound_position(sound_, &playing, &writing);
        if (play) *play = playing;
        if (write) *write = writing;
        return DS_OK;
    }
    STDMETHODIMP GetFormat(LPWAVEFORMATEX format, DWORD size, LPDWORD written) override
    {
        if (!format && !written) return DSERR_INVALIDPARAM;
        DWORD bytes = format ? std::min(size, (DWORD)sizeof format_) : (DWORD)sizeof format_;
        if (format) memcpy(format, &format_, bytes);
        if (written) *written = bytes;
        return DS_OK;
    }
    STDMETHODIMP GetVolume(LPLONG volume) override
    {
        if (!volume) return DSERR_INVALIDPARAM;
        if (!controls(DSBCAPS_CTRLVOLUME)) return DSERR_CONTROLUNAVAIL;
        *volume = volume_;
        return DS_OK;
    }
    STDMETHODIMP GetPan(LPLONG pan) override
    {
        if (!pan) return DSERR_INVALIDPARAM;
        if (!controls(DSBCAPS_CTRLPAN)) return DSERR_CONTROLUNAVAIL;
        *pan = pan_;
        return DS_OK;
    }
    STDMETHODIMP GetFrequency(LPDWORD frequency) override
    {
        if (!frequency) return DSERR_INVALIDPARAM;
        if (!controls(DSBCAPS_CTRLFREQUENCY)) return DSERR_CONTROLUNAVAIL;
        *frequency = frequency_;
        return DS_OK;
    }
    STDMETHODIMP GetStatus(LPDWORD status) override
    {
        if (!status) return DSERR_INVALIDPARAM;
        up_to_now();
        bool looping = primary_playing_, playing = sound_ ? rr_sound_playing(sound_, &looping) : primary_playing_;
        *status = (playing ? DSBSTATUS_PLAYING : 0) | (looping ? DSBSTATUS_LOOPING : 0);
        return DS_OK;
    }
    STDMETHODIMP Initialize(LPDIRECTSOUND, LPCDSBUFFERDESC) override { return DSERR_ALREADYINITIALIZED; }
    STDMETHODIMP Lock(DWORD offset, DWORD bytes, LPVOID *first, LPDWORD first_bytes, LPVOID *second, LPDWORD second_bytes, DWORD flags) override
    {
        if (!sound_) return DSERR_PRIOLEVELNEEDED;
        if (!first || !first_bytes) return DSERR_INVALIDPARAM;
        uint32_t size = rr_sound_bytes(sound_), length1, length2;
        up_to_now();
        if (flags & DSBLOCK_FROMWRITECURSOR) rr_sound_position(sound_, NULL, &offset);
        if (flags & DSBLOCK_ENTIREBUFFER) bytes = size;
        if (!rr_audio_lock_span(size, offset, bytes, &length1, &length2) || (length2 && (!second || !second_bytes))) return DSERR_INVALIDPARAM;
        uint8_t *data = rr_sound_data(sound_);
        *first = data + offset;
        *first_bytes = length1;
        if (second) *second = length2 ? data : NULL;
        if (second_bytes) *second_bytes = length2;
        return DS_OK;
    }
    STDMETHODIMP Play(DWORD, DWORD, DWORD flags) override
    {
        up_to_now();
        if (sound_ && flags & DSBPLAY_LOOPING && rr_sound_bytes(sound_) < format_.nSamplesPerSec * format_.nBlockAlign / 1000 * SHORT_MS) play_short_buffer();
        if (sound_) rr_sound_play(sound_, (flags & DSBPLAY_LOOPING) != 0);
        else if (!(flags & DSBPLAY_LOOPING)) return DSERR_INVALIDPARAM;
        else primary_playing_ = true;
        return DS_OK;
    }
    STDMETHODIMP SetCurrentPosition(DWORD position) override
    {
        if (!sound_) return DSERR_INVALIDCALL;
        up_to_now();
        return rr_sound_set_position(sound_, position) ? DS_OK : DSERR_INVALIDPARAM;
    }
    STDMETHODIMP SetFormat(LPCWAVEFORMATEX format) override
    {
        RRSoundFormat parsed;
        if (sound_) return DSERR_INVALIDCALL;
        if (!pcm_format(format, &parsed)) return DSERR_BADFORMAT;
        memcpy(&format_, format, offsetof(WAVEFORMATEX, cbSize)); /* the output stays at its own rate */
        return DS_OK;
    }
    STDMETHODIMP SetVolume(LONG volume) override
    {
        if (!controls(DSBCAPS_CTRLVOLUME)) return DSERR_CONTROLUNAVAIL;
        if (volume > DSBVOLUME_MAX || volume < DSBVOLUME_MIN) return DSERR_INVALIDPARAM;
        volume_ = volume;
        place_changed();
        return DS_OK;
    }
    STDMETHODIMP SetPan(LONG pan) override
    {
        if (!controls(DSBCAPS_CTRLPAN)) return DSERR_CONTROLUNAVAIL;
        if (pan > DSBPAN_RIGHT || pan < DSBPAN_LEFT) return DSERR_INVALIDPARAM;
        pan_ = pan;
        place_changed();
        return DS_OK;
    }
    STDMETHODIMP SetFrequency(DWORD frequency) override
    {
        if (!controls(DSBCAPS_CTRLFREQUENCY)) return DSERR_CONTROLUNAVAIL;
        if (frequency != DSBFREQUENCY_ORIGINAL && (frequency < DSBFREQUENCY_MIN || frequency > DSBFREQUENCY_MAX)) return DSERR_INVALIDPARAM;
        frequency_ = frequency ? frequency : format_.nSamplesPerSec;
        place_changed();
        return DS_OK;
    }
    STDMETHODIMP Stop() override
    {
        up_to_now();
        if (sound_) rr_sound_stop(sound_);
        primary_playing_ = false;
        return DS_OK;
    }
    STDMETHODIMP Unlock(LPVOID first, DWORD first_bytes, LPVOID second, DWORD second_bytes) override
    {
        if (!sound_) return DSERR_PRIOLEVELNEEDED;
        const uint8_t *data = rr_sound_data(sound_), *start = (const uint8_t *)first;
        uint32_t size = rr_sound_bytes(sound_);
        bool good = start && start >= data && start + first_bytes <= data + size && (!second_bytes || (second == data && second_bytes <= size));
        return good ? DS_OK : DSERR_INVALIDPARAM;
    }
    STDMETHODIMP Restore() override { return DS_OK; }
    STDMETHODIMP SetFX(DWORD count, LPDSEFFECTDESC, LPDWORD) override { return count ? DSERR_CONTROLUNAVAIL : DS_OK; }
    STDMETHODIMP AcquireResources(DWORD, DWORD, LPDWORD) override { return DS_OK; }
    STDMETHODIMP GetObjectInPath(REFGUID, DWORD, REFGUID, LPVOID *) override { return DSERR_OBJECTNOTFOUND; }

  private:
    /* The buffer's own settings, and on top of them where the sound is. */
    void place_changed() override
    {
        Heard heard = place_ ? place_->heard((flags_ & DSBCAPS_MUTE3DATMAXDISTANCE) != 0) : Heard{};
        rr_sound_set_volume(sound_, std::max(volume_ + heard.volume, (LONG)DSBVOLUME_MIN));
        rr_sound_set_pan(sound_, place_ ? heard.pan : pan_);
        rr_sound_set_frequency(sound_, (uint32_t)std::clamp((float)frequency_ * heard.pitch, (float)DSBFREQUENCY_MIN, (float)DSBFREQUENCY_MAX));
    }
    bool controls(DWORD flag) const { return sound_ && flags_ & flag; }

    DWORD flags_;
    RRSound *sound_;
    WAVEFORMATEX format_;
    SoundPlace *place_ = NULL;
    SoundMarks *marks_ = NULL;
    LONG volume_ = 0, pan_ = 0;
    DWORD frequency_;
    bool primary_playing_ = false;
};

class DirectSound final : public Counted<IDirectSound8> {
  public:
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override { return query(iid, IID_IDirectSound, IID_IDirectSound8, out); }
    STDMETHODIMP CreateSoundBuffer(LPCDSBUFFERDESC desc, LPDIRECTSOUNDBUFFER *out, LPUNKNOWN outer) override
    {
        if (!out || !desc || desc->dwSize < sizeof(DSBUFFERDESC1)) return DSERR_INVALIDPARAM;
        *out = NULL;
        if (outer) return DSERR_NOAGGREGATION;
        if (!level_) return DSERR_PRIOLEVELNEEDED;
        if ((desc->dwFlags & (DSBCAPS_CTRL3D | DSBCAPS_CTRLPAN)) == (DSBCAPS_CTRL3D | DSBCAPS_CTRLPAN)) return DSERR_INVALIDPARAM;
        if (desc->dwFlags & DSBCAPS_CTRLFX) return DSERR_CONTROLUNAVAIL;
        if (desc->dwFlags & DSBCAPS_PRIMARYBUFFER) {
            if (desc->dwBufferBytes || desc->lpwfxFormat) return DSERR_INVALIDPARAM;
            *out = Buffer::primary(desc->dwFlags);
            return DS_OK;
        }
        RRSoundFormat format;
        if (!pcm_format(desc->lpwfxFormat, &format)) return DSERR_BADFORMAT;
        if (desc->dwBufferBytes < DSBSIZE_MIN || desc->dwBufferBytes > DSBSIZE_MAX) return DSERR_INVALIDPARAM;
        RRSound *sound = open_output() ? rr_sound_create(mixer, &format, desc->dwBufferBytes) : NULL;
        if (!sound) return mixer ? DSERR_OUTOFMEMORY : DSERR_NODRIVER;
        /* A PCM program may give a PCMWAVEFORMAT, which ends before cbSize. */
        WAVEFORMATEX given = {};
        memcpy(&given, desc->lpwfxFormat, offsetof(WAVEFORMATEX, cbSize));
        *out = new Buffer(desc->dwFlags, sound, given);
        return DS_OK;
    }
    STDMETHODIMP GetCaps(LPDSCAPS caps) override
    {
        if (!caps || caps->dwSize != sizeof *caps) return DSERR_INVALIDPARAM;
        *caps = {};
        caps->dwSize = sizeof *caps;
        caps->dwFlags = DSCAPS_PRIMARYMONO | DSCAPS_PRIMARYSTEREO | DSCAPS_PRIMARY8BIT | DSCAPS_PRIMARY16BIT | DSCAPS_CONTINUOUSRATE |
                        DSCAPS_SECONDARYMONO | DSCAPS_SECONDARYSTEREO | DSCAPS_SECONDARY8BIT | DSCAPS_SECONDARY16BIT;
        caps->dwMinSecondarySampleRate = RR_FREQUENCY_MIN;
        caps->dwMaxSecondarySampleRate = RR_FREQUENCY_MAX;
        caps->dwPrimaryBuffers = 1;
        return DS_OK;
    }
    STDMETHODIMP DuplicateSoundBuffer(LPDIRECTSOUNDBUFFER original, LPDIRECTSOUNDBUFFER *duplicate) override
    {
        if (!original || !duplicate) return DSERR_INVALIDPARAM;
        *duplicate = static_cast<Buffer *>(original)->duplicate();
        return *duplicate ? DS_OK : DSERR_INVALIDCALL;
    }
    STDMETHODIMP SetCooperativeLevel(HWND hwnd, DWORD level) override
    {
        (void)hwnd; // may be null: GetDesktopWindow gives that here, and SDL2 passes it on
        if (level < DSSCL_NORMAL || level > DSSCL_WRITEPRIMARY) return DSERR_INVALIDPARAM;
        if (level == DSSCL_WRITEPRIMARY) return DSERR_UNSUPPORTED;
        level_ = level;
        return DS_OK;
    }
    STDMETHODIMP Compact() override { return level_ >= DSSCL_PRIORITY ? DS_OK : DSERR_PRIOLEVELNEEDED; }
    STDMETHODIMP GetSpeakerConfig(LPDWORD config) override
    {
        if (!config) return DSERR_INVALIDPARAM;
        *config = DSSPEAKER_STEREO;
        return DS_OK;
    }
    STDMETHODIMP SetSpeakerConfig(DWORD) override { return DS_OK; }
    STDMETHODIMP Initialize(LPCGUID) override { return DSERR_ALREADYINITIALIZED; }
    STDMETHODIMP VerifyCertification(LPDWORD certified) override { return certified ? (*certified = 1 /* DS_UNCERTIFIED */, DS_OK) : DSERR_INVALIDPARAM; }

  private:
    DWORD level_ = 0;
};

HRESULT WINAPI DirectSoundCreate(LPCGUID, LPDIRECTSOUND *out, LPUNKNOWN outer)
{
    if (!out) return DSERR_INVALIDPARAM;
    *out = NULL;
    if (outer) return DSERR_NOAGGREGATION;
    *out = new DirectSound;
    return DS_OK;
}

HRESULT WINAPI DirectSoundCreate8(LPCGUID, LPDIRECTSOUND8 *out, LPUNKNOWN outer)
{
    if (!out) return DSERR_INVALIDPARAM;
    *out = NULL;
    if (outer) return DSERR_NOAGGREGATION;
    *out = new DirectSound;
    return DS_OK;
}
