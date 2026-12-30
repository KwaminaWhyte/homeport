/* PlaySound and sndPlaySound: one sound at a time, over SDL's audio.
 * The Mac has no Windows sound scheme, so names of system sounds are never found and there is no default sound. */
#include "clock.h"
#include "kit.h"
#include "settings.h"
#include "sound_shared.h"

#include <mmsystem.h>
#include <pthread.h>
#include <stdatomic.h>

static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t device_mutex = PTHREAD_MUTEX_INITIALIZER;
static SDL_AudioDeviceID device;
static SDL_AudioStream *playing;
static Uint8 *samples;
static Uint32 sample_bytes;
static unsigned sound_count;

static void SDLCALL play_again(void *data, SDL_AudioStream *stream, int needed, int total)
{
    (void)data, (void)total;
    for (; needed > 0; needed -= (int)sample_bytes) {
        if (!SDL_PutAudioStreamData(stream, samples, (int)sample_bytes)) return;
    }
}

void rr95_sleep_ms(DWORD milliseconds);
extern BOOL kit_post_thread_message(DWORD thread, UINT message, WPARAM wparam, LPARAM lparam);

BOOL kit_sound_post_thread_message(DWORD thread, UINT message, WPARAM wparam, LPARAM lparam)
{
    return kit_post_thread_message(thread, message, wparam, lparam);
}

SDL_AudioDeviceID kit_sound_output(void)
{
    pthread_mutex_lock(&device_mutex);
    if (!device && SDL_InitSubSystem(SDL_INIT_AUDIO)) kit_settings_sound(device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, NULL));
    SDL_AudioDeviceID result = device;
    pthread_mutex_unlock(&device_mutex);
    return result;
}

bool kit_sound_by_clock(void) { return kit_threads_take_turns && kit_clock_is_virtual(); }

void kit_sound_unheard(void)
{
    static atomic_flag said = ATOMIC_FLAG_INIT;
    const char *driver = SDL_GetHint(SDL_HINT_AUDIO_DRIVER);
    if (!driver || strcmp(driver, "disk") || atomic_flag_test_and_set(&said)) return;
    fprintf(stderr, "with --clock virtual this program's sound is not written to the file: to record it, run with the real clock\n");
}

typedef struct Playing { SDL_AudioStream *stream; struct Playing *next; } Playing;
static pthread_mutex_t streams_mutex = PTHREAD_MUTEX_INITIALIZER;
static Playing *streams; /* only by the clock */

void kit_sound_up_to_now(void)
{
    enum { RATE = 48000, STEP = 10 };
    static uint64_t played;
    Sint16 unheard[RATE / 1000 * STEP * 2];
    if (!kit_sound_by_clock()) return;
    pthread_mutex_lock(&streams_mutex);
    const uint64_t now = kit_ticks();
    if (!streams) played = now;
    while (played < now) {
        const int part = (int)SDL_min(now - played, STEP);
        played += (uint64_t)part;
        for (Playing *p = streams; p; p = p->next) SDL_GetAudioStreamData(p->stream, unheard, part * (RATE / 1000) * 2 * (int)sizeof *unheard);
    }
    pthread_mutex_unlock(&streams_mutex);
}

bool kit_sound_there(void) { return kit_sound_by_clock() || kit_sound_output(); }

bool kit_sound_play(SDL_AudioStream *stream)
{
    if (!kit_sound_by_clock()) {
        const SDL_AudioDeviceID output = kit_sound_output();
        return output && SDL_BindAudioStream(output, stream);
    }
    const SDL_AudioSpec to = {SDL_AUDIO_S16, 2, 48000};
    Playing *one = malloc(sizeof *one);
    if (!one || !SDL_SetAudioStreamFormat(stream, NULL, &to)) return free(one), false;
    kit_sound_unheard();
    kit_sound_up_to_now();
    pthread_mutex_lock(&streams_mutex);
    *one = (Playing){stream, streams};
    streams = one;
    pthread_mutex_unlock(&streams_mutex);
    kit_clock_step = 5; /* a thread that waits for the end of a part wakes soon after it */
    kit_clock_tells(kit_sound_up_to_now);
    return true;
}

void kit_sound_end(SDL_AudioStream *stream)
{
    Playing *gone = NULL;
    pthread_mutex_lock(&streams_mutex);
    for (Playing **p = &streams; *p && !gone; ) {
        if ((*p)->stream == stream) gone = *p, *p = gone->next;
        else p = &(*p)->next;
    }
    pthread_mutex_unlock(&streams_mutex);
    free(gone);
    if (stream) SDL_DestroyAudioStream(stream);
}

static void stop(void)
{
    kit_sound_end(playing);
    SDL_free(samples);
    playing = NULL, samples = NULL;
}

static SDL_IOStream *open_sound(LPCSTR sound, HMODULE module, DWORD flags)
{
    if ((flags & SND_RESOURCE) == SND_RESOURCE) {
        HRSRC found = FindResourceA(module, sound, "WAVE");
        return found ? SDL_IOFromConstMem(LockResource(LoadResource(module, found)), SizeofResource(module, found)) : NULL;
    }
    if (flags & SND_MEMORY) {
        /* Only the RIFF header says how long the sound is. */
        Uint32 length;
        memcpy(&length, sound + 4, sizeof length);
        return memcmp(sound, "RIFF", 4) || length > INT32_MAX ? NULL : SDL_IOFromConstMem(sound, (size_t)length + 8);
    }
    return flags & (SND_ALIAS | SND_APPLICATION) ? NULL : SDL_IOFromFile(sound, "rb");
}

BOOL WINAPI PlaySoundA(LPCSTR sound, HMODULE module, DWORD flags)
{
    pthread_mutex_lock(&mutex);
    bool busy = playing && SDL_GetAudioStreamAvailable(playing) > 0;
    if (sound && busy && flags & SND_NOSTOP) return pthread_mutex_unlock(&mutex), FALSE;
    if (!sound || flags & SND_PURGE) return stop(), pthread_mutex_unlock(&mutex), TRUE;

    SDL_AudioSpec spec;
    Uint8 *loaded = NULL;
    SDL_IOStream *file = open_sound(sound, module, flags);
    bool ready = file && SDL_LoadWAV_IO(file, true, &spec, &loaded, &sample_bytes) && sample_bytes;
    stop();
    samples = loaded;
    ready = ready && kit_sound_there() && (playing = SDL_CreateAudioStream(&spec, NULL));
    bool loop = (flags & (SND_LOOP | SND_ASYNC)) == (SND_LOOP | SND_ASYNC);
    if (ready && loop) SDL_SetAudioStreamGetCallback(playing, play_again, NULL);
    ready = ready && playing && kit_sound_play(playing);
    if (ready && !loop) ready = SDL_PutAudioStreamData(playing, samples, (int)sample_bytes) && SDL_FlushAudioStream(playing);
    if (!ready) stop();
    unsigned number = ++sound_count;
    pthread_mutex_unlock(&mutex);

    /* SND_SYNC returns when the sound ends, or when another thread stops it. */
    for (bool wait = ready && !(flags & SND_ASYNC); wait;) {
        if (kit_sound_by_clock()) rr95_sleep_ms(5);
        else SDL_Delay(5);
        pthread_mutex_lock(&mutex);
        wait = number == sound_count && playing && SDL_GetAudioStreamAvailable(playing) > 0;
        pthread_mutex_unlock(&mutex);
    }
    return ready;
}

BOOL WINAPI sndPlaySoundA(LPCSTR sound, UINT flags)
{
    return PlaySoundA(sound, NULL, flags & (SND_ASYNC | SND_NODEFAULT | SND_MEMORY | SND_LOOP | SND_NOSTOP));
}

BOOL WINAPI PlaySoundW(LPCWSTR sound, HMODULE module, DWORD flags)
{
    char name[MAX_PATH * 2];
    if (IS_INTRESOURCE(sound) || (flags & SND_RESOURCE) == SND_MEMORY) return PlaySoundA((LPCSTR)sound, module, flags);
    return WideCharToMultiByte(CP_ACP, 0, sound, -1, name, sizeof name, NULL, NULL) && PlaySoundA(name, module, flags);
}

BOOL WINAPI sndPlaySoundW(LPCWSTR sound, UINT flags)
{
    return PlaySoundW(sound, NULL, flags & (SND_ASYNC | SND_NODEFAULT | SND_MEMORY | SND_LOOP | SND_NOSTOP));
}
