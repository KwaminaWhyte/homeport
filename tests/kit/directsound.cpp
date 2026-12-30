/* DirectSound buffers: locks that wrap, positions, controls, and the mixed result. */
#include <dsound.h>
#include <stdio.h>
#include <string.h>

#include "../../kit/src/dsound/mixer.h"

extern "C" const char kit_program_name[] = "directsound_test";

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "line %d: %s\n", __LINE__, #condition); return 1; } } while (0)

static bool close_to(float a, float b) { return a - b < 0.001f && b - a < 0.001f; }

static int mixing(void)
{
    RRMixer *mixer = rr_mixer_create(44100, NULL);
    const RRSoundFormat eight = {22050, 1, 8}, sixteen = {44100, 2, 16};
    RRSound *low = rr_sound_create(mixer, &eight, 4), *high = rr_sound_create(mixer, &sixteen, 8);
    const int16_t samples[] = {16384, -16384, 16384, -16384};
    memset(rr_sound_data(low), 192, 4); /* half of full level */
    memcpy(rr_sound_data(high), samples, sizeof samples);
    float out[16 * 2];
    rr_sound_play(low, false);
    rr_mixer_mix(mixer, out, 16);
    CHECK(close_to(out[0], 0.5f) && close_to(out[1], 0.5f) && close_to(out[14], 0.5f)); /* 4 samples at half the rate last 8 */
    CHECK(close_to(out[16], 0) && !rr_sound_playing(low, NULL));
    rr_sound_play(low, true);
    rr_sound_play(high, true);
    rr_mixer_mix(mixer, out, 16);
    CHECK(close_to(out[30], 1.0f) && close_to(out[31], 0.0f));
    rr_sound_stop(low);
    rr_sound_set_volume(high, -10000);
    rr_mixer_mix(mixer, out, 16);
    CHECK(close_to(out[0], 0) && close_to(out[1], 0));
    rr_mixer_destroy(mixer);
    return 0;
}

static int marks(void)
{
    RRMixer *mixer = rr_mixer_create(1000, NULL);
    const RRSoundFormat format = {1000, 1, 16};
    RRSound *sound = rr_sound_create(mixer, &format, 200); /* 100 frames */
    int seen[4] = {};
    const RRMark places[] = {{0, &seen[0]}, {99, &seen[1]}, {199, &seen[2]}, {RR_MARK_STOP, &seen[3]}}; /* frames 0, 49 and 99 */
    const auto count = [](void *word) { ++*(int *)word; };
    float out[2 * 250];
    CHECK(rr_sound_set_marks(sound, places, 4, count));
    rr_mixer_mix(mixer, out, 10);
    CHECK(!seen[0]); /* not played yet */
    rr_sound_play(sound, true);
    rr_mixer_mix(mixer, out, 49);
    CHECK(seen[0] == 1 && !seen[1]);
    rr_mixer_mix(mixer, out, 1);
    CHECK(seen[0] == 1 && seen[1] == 1 && !seen[2]);
    rr_mixer_mix(mixer, out, 100); /* around the end */
    CHECK(seen[0] == 2 && seen[1] == 2 && seen[2] == 1 && !seen[3]);
    rr_sound_stop(sound), rr_sound_stop(sound);
    CHECK(seen[3] == 1); /* it stops once */
    CHECK(rr_sound_set_position(sound, 100));
    rr_sound_play(sound, false);
    rr_mixer_mix(mixer, out, 250);
    CHECK(seen[0] == 2 && seen[1] == 2 && seen[2] == 2 && seen[3] == 2); /* to the end and no further */
    CHECK(rr_sound_set_marks(sound, NULL, 0, NULL));
    rr_sound_play(sound, false);
    rr_mixer_mix(mixer, out, 250);
    CHECK(seen[0] == 2 && seen[3] == 2);
    rr_mixer_destroy(mixer);
    return 0;
}

/* Events at places in a buffer: how OpenAL Soft and others keep one filled. */
static int events(IDirectSound *sound)
{
    WAVEFORMATEX format = {WAVE_FORMAT_PCM, 2, 44100, 176400, 4, 16, 0};
    DSBUFFERDESC desc = {};
    desc.dwSize = sizeof desc, desc.dwBufferBytes = 8192, desc.lpwfxFormat = &format;
    IDirectSoundBuffer *plain = NULL, *buffer = NULL;
    IDirectSoundNotify *notify = NULL;
    CHECK(sound->CreateSoundBuffer(&desc, &plain, NULL) == DS_OK && plain->QueryInterface(IID_IDirectSoundNotify, (void **)&notify) != DS_OK && !notify);
    plain->Release();
    desc.dwFlags = DSBCAPS_CTRLPOSITIONNOTIFY | DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_GLOBALFOCUS;
    CHECK(sound->CreateSoundBuffer(&desc, &buffer, NULL) == DS_OK && buffer->QueryInterface(IID_IDirectSoundNotify, (void **)&notify) == DS_OK && notify);
    HANDLE middle = CreateEventA(NULL, FALSE, FALSE, NULL), stopped = CreateEventA(NULL, FALSE, FALSE, NULL);
    const DSBPOSITIONNOTIFY places[] = {{4095, middle}, {DSBPN_OFFSETSTOP, stopped}}, outside[] = {{8192, middle}};
    CHECK(notify->SetNotificationPositions(1, NULL) == DSERR_INVALIDPARAM && notify->SetNotificationPositions(1, outside) == DSERR_INVALIDPARAM);
    CHECK(notify->SetNotificationPositions(2, places) == DS_OK && buffer->Play(0, 0, DSBPLAY_LOOPING) == DS_OK);
    for (int i = 0; i < 3; ++i) CHECK(WaitForSingleObject(middle, 5000) == WAIT_OBJECT_0);
    CHECK(notify->SetNotificationPositions(0, NULL) == DSERR_INVALIDCALL && WaitForSingleObject(stopped, 0) == WAIT_TIMEOUT);
    CHECK(buffer->Stop() == DS_OK && WaitForSingleObject(stopped, 0) == WAIT_OBJECT_0);
    CHECK(CloseHandle(middle) && CloseHandle(stopped) && buffer->Play(0, 0, DSBPLAY_LOOPING) == DS_OK); /* the buffer has its own handles */
    Sleep(100);
    CHECK(buffer->Release() == 1 && notify->Release() == 0);
    return 0;
}

/* A program that is converted keeps its sounds in its own memory. They must sound the same there. */
static char room[2][4096];
static int rooms_taken, rooms_given;
static void *take_room(uint32_t bytes) { return bytes <= sizeof room[0] && rooms_taken < 2 ? room[rooms_taken++] : NULL; }
static void give_room(void *memory) { rooms_given += memory == room[0] || memory == room[1]; }

static void play_noise(float *out, uint32_t frames)
{
    RRMixer *mixer = rr_mixer_create(44100, NULL);
    const RRSoundFormat format = {22050, 2, 16};
    RRSound *sound = rr_sound_create(mixer, &format, 4000), *twin = rr_sound_duplicate(sound);
    int16_t *samples = (int16_t *)rr_sound_data(sound);
    for (uint32_t i = 0, value = 1; i < 2000; ++i) value = value * 1103515245u + 12345u, samples[i] = (int16_t)((value >> 16 & 0x3fff) - 0x2000);
    rr_sound_set_frequency(twin, 31000), rr_sound_set_pan(twin, -700);
    rr_sound_play(sound, false), rr_sound_play(twin, true);
    rr_mixer_mix(mixer, out, frames);
    rr_mixer_destroy(mixer);
}

static int own_memory(void)
{
    static float before[2 * 6000], after[2 * 6000];
    const RRSoundFormat format = {22050, 1, 8};
    play_noise(before, 6000);
    rr_sound_use_memory(take_room, give_room);
    play_noise(after, 6000);
    CHECK(!memcmp(before, after, sizeof before) && !close_to(before[4000], before[4001]));
    CHECK(rooms_taken == 1 && rooms_given == 1); /* a duplicate has the same */
    RRMixer *mixer = rr_mixer_create(44100, NULL);
    CHECK(!rr_sound_create(mixer, &format, 5000)); /* no room for it */
    RRSound *kept = rr_sound_create(mixer, &format, 100);
    CHECK(kept && (char *)rr_sound_data(kept) == room[1]);
    rr_sound_use_memory(NULL, NULL);
    rr_sound_release(kept); /* goes back to where it came from */
    CHECK(rooms_given == 2);
    rr_mixer_destroy(mixer);
    return 0;
}

/* The smallest step in which the reported place moves, in microseconds: how much the Mac takes at once. */
static unsigned smallest_step(IDirectSound *sound, unsigned milliseconds)
{
    WAVEFORMATEX format = {WAVE_FORMAT_PCM, 2, 48000, 192000, 4, 16, 0};
    DSBUFFERDESC desc = {};
    desc.dwSize = sizeof desc, desc.dwBufferBytes = 192 * milliseconds, desc.lpwfxFormat = &format;
    IDirectSoundBuffer *buffer = NULL;
    if (sound->CreateSoundBuffer(&desc, &buffer, NULL) != DS_OK || buffer->Play(0, 0, DSBPLAY_LOOPING) != DS_OK) return 0;
    unsigned smallest = ~0u;
    DWORD last = 0, now = 0;
    for (int i = 0; i < 400; ++i, last = now) {
        Sleep(1);
        buffer->GetCurrentPosition(&now, NULL);
        const unsigned step = (now + desc.dwBufferBytes - last) % desc.dwBufferBytes;
        if (step && i) smallest = step < smallest ? step : smallest;
    }
    buffer->Release();
    return smallest / 192 * 1000;
}

int main(void)
{
    if (mixing() || marks() || own_memory()) return 1;
    IDirectSound *sound = NULL;
    IDirectSoundBuffer *buffer = NULL, *twin = NULL;
    WAVEFORMATEX format = {WAVE_FORMAT_PCM, 1, 22050, 44100, 2, 16, 0};
    DSBUFFERDESC desc = {};
    desc.dwSize = sizeof desc;
    desc.dwBufferBytes = 1000;
    desc.lpwfxFormat = &format;
    CHECK(DirectSoundCreate(NULL, &sound, NULL) == DS_OK);
    CHECK(sound->CreateSoundBuffer(&desc, &buffer, NULL) == DSERR_PRIOLEVELNEEDED);
    CHECK(sound->SetCooperativeLevel(GetDesktopWindow(), DSSCL_NORMAL) == DS_OK); /* as SDL2 does */
    CHECK(smallest_step(sound, 500) > 8000); /* the usual size */
    CHECK(smallest_step(sound, 32) < 8000 && smallest_step(sound, 500) < 8000); /* less, once a program plays from a short buffer */
    CHECK(sound->CreateSoundBuffer(&desc, &buffer, NULL) == DS_OK);

    void *first, *second;
    DWORD first_bytes, second_bytes, status;
    CHECK(buffer->Lock(900, 200, &first, &first_bytes, &second, &second_bytes, 0) == DS_OK);
    CHECK(first_bytes == 100 && second_bytes == 100 && (char *)first - (char *)second == 900);
    CHECK(buffer->Unlock(first, first_bytes, second, second_bytes) == DS_OK);
    CHECK(buffer->Lock(0, 1001, &first, &first_bytes, &second, &second_bytes, 0) == DSERR_INVALIDPARAM);
    CHECK(buffer->Lock(0, 1000, &first, &first_bytes, NULL, NULL, 0) == DS_OK && first_bytes == 1000);
    CHECK(buffer->SetCurrentPosition(1000) == DSERR_INVALIDPARAM && buffer->SetCurrentPosition(10) == DS_OK);
    CHECK(buffer->SetVolume(-100) == DSERR_CONTROLUNAVAIL);
    CHECK(buffer->Play(0, 0, DSBPLAY_LOOPING) == DS_OK && buffer->GetStatus(&status) == DS_OK);
    CHECK(status == (DSBSTATUS_PLAYING | DSBSTATUS_LOOPING));
    CHECK(sound->DuplicateSoundBuffer(buffer, &twin) == DS_OK && twin->GetStatus(&status) == DS_OK && status == 0);
    CHECK(buffer->Stop() == DS_OK && buffer->GetStatus(&status) == DS_OK && status == 0);
    format.wFormatTag = 2;
    IDirectSoundBuffer *bad = NULL;
    CHECK(sound->CreateSoundBuffer(&desc, &bad, NULL) == DSERR_BADFORMAT && !bad);
    CHECK(buffer->Release() == 0 && twin->Release() == 0);
    if (events(sound)) return 1;
    CHECK(sound->Release() == 0);
    return 0;
}
