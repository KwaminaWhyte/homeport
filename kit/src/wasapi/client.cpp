/* A client of WASAPI: the program writes into a buffer, and the Mac's device, or a virtual clock, takes from it. As in Windows'
 * shared mode the device keeps its own rate and channels, unless the program asks for a conversion. */
#include "wasapi.h"

#include "../window/clock.h"
#include "../window/kit.h"
#include "../window/settings.h"
#include "../window/sound_shared.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

using namespace wasapi;

namespace {

const REFERENCE_TIME SECOND = 10000000;

/* What SDL calls a format, or SDL_AUDIO_UNKNOWN. */
SDL_AudioFormat kind_of(const WAVEFORMATEX &f)
{
    bool real = f.wFormatTag == WAVE_FORMAT_IEEE_FLOAT, whole = f.wFormatTag == WAVE_FORMAT_PCM;
    if (f.wFormatTag == WAVE_FORMAT_EXTENSIBLE && f.cbSize >= sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX)) {
        const auto &more = reinterpret_cast<const WAVEFORMATEXTENSIBLE &>(f);
        real = more.SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT, whole = more.SubFormat == KSDATAFORMAT_SUBTYPE_PCM;
    }
    if (!f.nChannels || f.nChannels > 8 || f.nBlockAlign != f.nChannels * f.wBitsPerSample / 8 || f.nSamplesPerSec < 1000 || f.nSamplesPerSec > 384000) return SDL_AUDIO_UNKNOWN;
    if (real) return f.wBitsPerSample == 32 ? SDL_AUDIO_F32 : SDL_AUDIO_UNKNOWN;
    return !whole ? SDL_AUDIO_UNKNOWN : f.wBitsPerSample == 8 ? SDL_AUDIO_U8 : f.wBitsPerSample == 16 ? SDL_AUDIO_S16 : f.wBitsPerSample == 32 ? SDL_AUDIO_S32 : SDL_AUDIO_UNKNOWN;
}
bool as_the_device(const WAVEFORMATEX &f)
{
    const Mix now = mix();
    return kind_of(f) != SDL_AUDIO_UNKNOWN && static_cast<int>(f.nSamplesPerSec) == now.rate && f.nChannels == now.channels;
}

class Client;
std::mutex &playing_mutex = *new std::mutex; /* the sound may go on while the program ends */
std::vector<Client *> &playing = *new std::vector<Client *>; /* only by the clock */

/* Its services are parts of it, as in Windows: they live as long as it does, and it as long as one of them is held. */
class Client final : public IAudioClient3, public IAudioRenderClient, public IAudioClock, public ISimpleAudioVolume, public Counted {
  public:
    ~Client()
    {
        Stop();
        if (stream_) SDL_DestroyAudioStream(stream_);
        if (event_) CloseHandle(event_);
        if (taken_memory_) kit_give_memory(lent_, room_);
        else std::free(lent_);
    }
    COUNTED(Client)
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        const bool known = iid == IID_IUnknown || iid == IID_IAudioClient || iid == IID_IAudioClient2 || iid == IID_IAudioClient3;
        *out = known ? static_cast<IAudioClient3 *>(this) : nullptr;
        return known ? (AddRef(), S_OK) : E_NOINTERFACE;
    }

    STDMETHODIMP Initialize(AUDCLNT_SHAREMODE mode, DWORD flags, REFERENCE_TIME duration, REFERENCE_TIME, const WAVEFORMATEX *format, const GUID *) override
    {
        if (!format) return E_POINTER;
        if (frames_) return AUDCLNT_E_ALREADY_INITIALIZED;
        if (mode == AUDCLNT_SHAREMODE_EXCLUSIVE) return AUDCLNT_E_EXCLUSIVE_MODE_NOT_ALLOWED;
        if (mode != AUDCLNT_SHAREMODE_SHARED) return E_INVALIDARG;
        if (flags & AUDCLNT_STREAMFLAGS_LOOPBACK) return E_NOTIMPL; /* to record what is played */
        const SDL_AudioFormat kind = kind_of(*format);
        if (kind == SDL_AUDIO_UNKNOWN || (!(flags & AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM) && !as_the_device(*format))) return AUDCLNT_E_UNSUPPORTED_FORMAT;
        rate_ = static_cast<int>(format->nSamplesPerSec), frame_ = format->nBlockAlign, quiet_ = kind == SDL_AUDIO_U8 ? 0x80 : 0;
        by_event_ = flags & AUDCLNT_STREAMFLAGS_EVENTCALLBACK, piece_ = rate_ / PERIODS;
        if (kit_sound_by_clock()) kit_sound_unheard(), kit_clock_tells(up_to_now);
        else if (!open({kind, format->nChannels, rate_})) return AUDCLNT_E_ENDPOINT_CREATE_FAILED;
        /* At least two pieces, or the device would run dry while the program writes one. A second is enough for all. */
        const REFERENCE_TIME wanted = std::clamp<REFERENCE_TIME>(duration, 0, 2 * SECOND);
        const UINT32 frames = std::max(static_cast<UINT32>((wanted * rate_ + SECOND - 1) / SECOND), static_cast<UINT32>(2 * piece_));
        room_ = static_cast<size_t>(frames) * frame_;
        if (!lent_ && kit_take_memory) taken_memory_ = (lent_ = static_cast<BYTE *>(kit_take_memory(room_))) != nullptr;
        if (!lent_ && !(lent_ = static_cast<BYTE *>(std::calloc(1, room_)))) return E_OUTOFMEMORY;
        ring_.assign(room_, quiet_);
        return frames_ = frames, S_OK;
    }
    STDMETHODIMP GetBufferSize(UINT32 *frames) override { return give(frames, frames_); }
    STDMETHODIMP GetStreamLatency(REFERENCE_TIME *latency) override { return give(latency, rate_ ? SECOND * piece_ / rate_ : 0); }
    STDMETHODIMP GetCurrentPadding(UINT32 *frames) override
    {
        const std::lock_guard lock(mutex_);
        return give(frames, filled_);
    }
    STDMETHODIMP IsFormatSupported(AUDCLNT_SHAREMODE mode, const WAVEFORMATEX *format, WAVEFORMATEX **closest) override
    {
        if (closest) *closest = nullptr;
        if (!format || (mode == AUDCLNT_SHAREMODE_SHARED && !closest)) return E_POINTER;
        if (mode == AUDCLNT_SHAREMODE_EXCLUSIVE) return AUDCLNT_E_UNSUPPORTED_FORMAT;
        if (mode != AUDCLNT_SHAREMODE_SHARED) return E_INVALIDARG;
        if (as_the_device(*format)) return S_OK;
        return (*closest = lasting(mix_format())) ? S_FALSE : E_OUTOFMEMORY;
    }
    STDMETHODIMP GetMixFormat(WAVEFORMATEX **format) override { return !format ? E_POINTER : (*format = lasting(mix_format())) ? S_OK : E_OUTOFMEMORY; }
    STDMETHODIMP GetDevicePeriod(REFERENCE_TIME *usual, REFERENCE_TIME *least) override
    {
        if (!usual && !least) return E_POINTER;
        if (usual) *usual = SECOND / PERIODS;
        if (least) *least = SECOND / PERIODS;
        return S_OK;
    }
    STDMETHODIMP Start() override
    {
        if (!frames_) return AUDCLNT_E_NOT_INITIALIZED;
        {
            const std::lock_guard lock(mutex_);
            if (by_event_ && !event_) return AUDCLNT_E_EVENTHANDLE_NOT_SET;
            if (runs_) return AUDCLNT_E_NOT_STOPPED;
            runs_ = true, since_ = kit_ticks_ns(), taken_before_ = taken_, clock_at_ = kit_ticks(), clock_taken_ = 0;
        }
        if (stream_) SDL_ResumeAudioStreamDevice(stream_);
        else {
            const std::lock_guard lock(playing_mutex);
            playing.push_back(this);
            if (by_event_) kit_clock_step = 5; /* a thread that waits for a piece wakes soon after it */
        }
        return S_OK;
    }
    STDMETHODIMP Stop() override
    {
        if (!frames_) return AUDCLNT_E_NOT_INITIALIZED;
        {
            const std::lock_guard lock(mutex_);
            if (!runs_) return S_FALSE;
            runs_ = false, taken_before_ = taken_;
        }
        if (stream_) SDL_PauseAudioStreamDevice(stream_);
        else {
            const std::lock_guard lock(playing_mutex);
            playing.erase(std::remove(playing.begin(), playing.end(), this), playing.end());
        }
        return S_OK;
    }
    STDMETHODIMP Reset() override
    {
        if (!frames_) return AUDCLNT_E_NOT_INITIALIZED;
        {
            const std::lock_guard lock(mutex_);
            if (runs_) return AUDCLNT_E_NOT_STOPPED;
            if (asked_) return AUDCLNT_ERR(0x00b); /* AUDCLNT_E_BUFFER_OPERATION_PENDING */
            first_ = filled_ = 0, taken_ = taken_before_ = 0;
        }
        if (stream_) SDL_ClearAudioStream(stream_);
        return S_OK;
    }
    STDMETHODIMP SetEventHandle(HANDLE event) override
    {
        if (!event) return E_INVALIDARG;
        if (!frames_) return AUDCLNT_E_NOT_INITIALIZED;
        if (!by_event_) return AUDCLNT_E_EVENTHANDLE_NOT_EXPECTED;
        HANDLE own = nullptr; /* the program may close its own before the device is done */
        if (!DuplicateHandle(GetCurrentProcess(), event, GetCurrentProcess(), &own, 0, FALSE, DUPLICATE_SAME_ACCESS)) return E_INVALIDARG;
        const std::lock_guard lock(mutex_);
        if (event_) CloseHandle(event_);
        return event_ = own, S_OK;
    }
    STDMETHODIMP GetService(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (!frames_) return AUDCLNT_E_NOT_INITIALIZED;
        if (iid == IID_IAudioRenderClient) *out = static_cast<IAudioRenderClient *>(this);
        else if (iid == IID_IAudioClock) *out = static_cast<IAudioClock *>(this);
        else if (iid == IID_ISimpleAudioVolume) *out = static_cast<ISimpleAudioVolume *>(this);
        return *out ? (AddRef(), S_OK) : E_NOINTERFACE;
    }

    STDMETHODIMP IsOffloadCapable(int, BOOL *capable) override { return capable ? *capable = FALSE, S_OK : E_POINTER; }
    STDMETHODIMP SetClientProperties(const void *properties) override { return properties ? S_OK : E_POINTER; }
    STDMETHODIMP GetBufferSizeLimits(const WAVEFORMATEX *, BOOL, REFERENCE_TIME *, REFERENCE_TIME *) override { return AUDCLNT_ERR(0x022); } /* only for offloaded sound */
    STDMETHODIMP GetSharedModeEnginePeriod(const WAVEFORMATEX *format, UINT32 *usual, UINT32 *step, UINT32 *least, UINT32 *most) override
    {
        if (!format || !usual || !step || !least || !most) return E_POINTER;
        if (!as_the_device(*format)) return AUDCLNT_E_UNSUPPORTED_FORMAT;
        return *usual = *step = *least = *most = format->nSamplesPerSec / PERIODS, S_OK;
    }
    STDMETHODIMP GetCurrentSharedModeEnginePeriod(WAVEFORMATEX **format, UINT32 *frames) override
    {
        if (!format || !frames) return E_POINTER;
        *frames = static_cast<UINT32>(mix().rate / PERIODS);
        return GetMixFormat(format);
    }
    STDMETHODIMP InitializeSharedAudioStream(DWORD flags, UINT32 period, const WAVEFORMATEX *format, const GUID *session) override
    {
        if (!format) return E_POINTER;
        if (period != format->nSamplesPerSec / PERIODS) return AUDCLNT_E_INVALID_DEVICE_PERIOD;
        return Initialize(AUDCLNT_SHAREMODE_SHARED, flags, 0, 0, format, session);
    }

    STDMETHODIMP GetBuffer(UINT32 frames, BYTE **data) override
    {
        if (!data) return E_POINTER;
        *data = nullptr;
        const std::lock_guard lock(mutex_);
        if (asked_) return AUDCLNT_E_OUT_OF_ORDER;
        if (frames > frames_ - filled_) return AUDCLNT_E_BUFFER_TOO_LARGE;
        if (frames) asked_ = frames, *data = lent_;
        return S_OK;
    }
    STDMETHODIMP ReleaseBuffer(UINT32 frames, DWORD flags) override
    {
        const std::lock_guard lock(mutex_);
        if (!frames) return asked_ = 0, S_OK;
        if (!asked_) return AUDCLNT_E_OUT_OF_ORDER;
        if (frames > asked_) return AUDCLNT_E_INVALID_SIZE;
        if (flags & AUDCLNT_BUFFERFLAGS_SILENT) std::memset(lent_, quiet_, static_cast<size_t>(frames) * frame_);
        for (UINT32 done = 0; done < frames;) {
            const UINT32 at = (first_ + filled_) % frames_, part = std::min(frames - done, frames_ - at);
            std::memcpy(&ring_[static_cast<size_t>(at) * frame_], &lent_[static_cast<size_t>(done) * frame_], static_cast<size_t>(part) * frame_);
            done += part, filled_ += part;
        }
        return asked_ = 0, S_OK;
    }

    STDMETHODIMP GetFrequency(UINT64 *frequency) override { return give(frequency, static_cast<UINT64>(rate_)); }
    /* The device takes a piece at once; the place moves on through it. */
    STDMETHODIMP GetPosition(UINT64 *position, UINT64 *when) override
    {
        if (!position) return E_POINTER;
        const std::lock_guard lock(mutex_);
        const UINT64 since = runs_ ? (kit_ticks_ns() - since_) * static_cast<UINT64>(rate_) / 1000000000u : 0;
        *position = std::min(taken_, taken_before_ + since);
        LARGE_INTEGER now;
        if (when) QueryPerformanceCounter(&now), *when = static_cast<UINT64>(now.QuadPart); /* the kit's counts 100 nanoseconds */
        return S_OK;
    }
    STDMETHODIMP GetCharacteristics(DWORD *out) override { return out ? *out = 1, S_OK : E_POINTER; } /* AUDIOCLOCK_CHARACTERISTIC_FIXED_FREQ */

    STDMETHODIMP SetMasterVolume(float level, const GUID *) override
    {
        if (!(level >= 0 && level <= 1)) return E_INVALIDARG;
        return level_ = level, loud(), S_OK;
    }
    STDMETHODIMP GetMasterVolume(float *level) override { return level ? *level = level_, S_OK : E_POINTER; }
    STDMETHODIMP SetMute(BOOL mute, const GUID *) override { return mute_ = mute != FALSE, loud(), S_OK; }
    STDMETHODIMP GetMute(BOOL *mute) override { return mute ? *mute = mute_, S_OK : E_POINTER; }

  private:
    template <class T, class V> HRESULT give(T *out, V value) { return !out ? E_POINTER : !frames_ ? AUDCLNT_E_NOT_INITIALIZED : (*out = static_cast<T>(value), S_OK); }
    void loud() { if (stream_) SDL_SetAudioStreamGain(stream_, mute_ ? 0.0f : level_.load()); }

    bool open(const SDL_AudioSpec &spec)
    {
        const std::string pieces = std::to_string(mix().rate / PERIODS);
        SDL_SetHintWithPriority(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, pieces.c_str(), SDL_HINT_DEFAULT);
        stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, feed, this);
        SDL_ResetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES);
        if (!stream_) return fprintf(stderr, "no sound: %s\n", SDL_GetError()), false;
        const SDL_AudioDeviceID device = SDL_GetAudioStreamDevice(stream_);
        SDL_AudioSpec real;
        int frames = 0;
        if (SDL_GetAudioDeviceFormat(device, &real, &frames) && real.freq > 0) piece_ = std::max(piece_, static_cast<int>(static_cast<int64_t>(frames) * rate_ / real.freq));
        kit_settings_sound(device), loud();
        return true;
    }
    /* Takes up to so many frames out of the buffer, for `stream` or for nobody. */
    void take(UINT32 frames, SDL_AudioStream *stream)
    {
        for (UINT32 left = std::min(frames, filled_); left;) {
            const UINT32 part = std::min(left, frames_ - first_);
            if (stream) SDL_PutAudioStreamData(stream, &ring_[static_cast<size_t>(first_) * frame_], static_cast<int>(part * frame_));
            first_ = (first_ + part) % frames_, filled_ -= part, left -= part, taken_ += part;
        }
    }
    static void SDLCALL feed(void *user, SDL_AudioStream *stream, int wanted, int)
    {
        auto me = static_cast<Client *>(user);
        const std::lock_guard lock(me->mutex_);
        if (!me->runs_) return;
        me->taken_before_ = me->taken_, me->since_ = kit_ticks_ns();
        me->take((static_cast<UINT32>(std::max(wanted, 0)) + me->frame_ - 1) / me->frame_, stream);
        if (me->event_) SetEvent(me->event_);
    }
    /* A virtual clock instead of the device: it takes a piece every 10 ms. */
    static void up_to_now()
    {
        const std::lock_guard all(playing_mutex);
        for (Client *me : playing) {
            const std::lock_guard lock(me->mutex_);
            const uint64_t due = (kit_ticks() - me->clock_at_) * static_cast<uint64_t>(me->rate_) / 1000 / static_cast<uint64_t>(me->piece_) * static_cast<uint64_t>(me->piece_);
            if (due <= me->clock_taken_) continue;
            me->taken_before_ = me->taken_, me->since_ = kit_ticks_ns();
            me->take(static_cast<UINT32>(due - me->clock_taken_), nullptr), me->clock_taken_ = due;
            if (me->event_) SetEvent(me->event_);
        }
    }

    std::mutex mutex_; /* what the device's thread also touches: from ring_ to clock_taken_ */
    std::vector<BYTE> ring_;
    UINT32 frames_ = 0, first_ = 0, filled_ = 0, asked_ = 0;
    bool runs_ = false;
    HANDLE event_ = nullptr;
    UINT64 taken_ = 0, taken_before_ = 0, since_ = 0;
    uint64_t clock_at_ = 0, clock_taken_ = 0;

    BYTE *lent_ = nullptr; /* where the program writes its next piece: a converted one cannot reach all memory */
    size_t room_ = 0;
    bool taken_memory_ = false;
    SDL_AudioStream *stream_ = nullptr;
    int rate_ = 0, piece_ = 0;
    UINT32 frame_ = 0;
    BYTE quiet_ = 0;
    bool by_event_ = false;
    std::atomic<float> level_{1};
    std::atomic<bool> mute_{false};
};

}

HRESULT wasapi::make_client(REFIID iid, void **out)
{
    auto made = new Client;
    const HRESULT result = made->QueryInterface(iid, out);
    made->Release();
    return result;
}
