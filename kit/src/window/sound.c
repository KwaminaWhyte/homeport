/* PlaySound and sndPlaySound: one sound at a time, over SDL's audio.
 * The Mac has no Windows sound scheme, so names of system sounds are never found and there is no default sound. */
#include "kit.h"
#include "settings.h"
#include "sound_shared.h"

#include <mmsystem.h>
#include <pthread.h>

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

static void stop(void)
{
    if (playing) SDL_DestroyAudioStream(playing);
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
    SDL_AudioDeviceID output = ready ? kit_sound_output() : 0;
    ready = ready && output && (playing = SDL_CreateAudioStream(&spec, NULL));
    bool loop = (flags & (SND_LOOP | SND_ASYNC)) == (SND_LOOP | SND_ASYNC);
    if (ready && loop) SDL_SetAudioStreamGetCallback(playing, play_again, NULL);
    ready = ready && playing && SDL_BindAudioStream(output, playing);
    if (ready && !loop) ready = SDL_PutAudioStreamData(playing, samples, (int)sample_bytes) && SDL_FlushAudioStream(playing);
    if (!ready) stop();
    unsigned number = ++sound_count;
    pthread_mutex_unlock(&mutex);

    /* SND_SYNC returns when the sound ends, or when another thread stops it. */
    for (bool wait = ready && !(flags & SND_ASYNC); wait;) {
        SDL_Delay(5);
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
