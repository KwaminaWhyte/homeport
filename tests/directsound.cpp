/* DirectSound buffers: locks that wrap, positions, controls, and the mixed result. */
#include <dsound.h>
#include <stdio.h>
#include <string.h>

#include "../kit/src/dsound/mixer.h"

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

int main(void)
{
    if (mixing()) return 1;
    IDirectSound *sound = NULL;
    IDirectSoundBuffer *buffer = NULL, *twin = NULL;
    WAVEFORMATEX format = {WAVE_FORMAT_PCM, 1, 22050, 44100, 2, 16, 0};
    DSBUFFERDESC desc = {};
    desc.dwSize = sizeof desc;
    desc.dwBufferBytes = 1000;
    desc.lpwfxFormat = &format;
    CHECK(DirectSoundCreate(NULL, &sound, NULL) == DS_OK);
    CHECK(sound->CreateSoundBuffer(&desc, &buffer, NULL) == DSERR_PRIOLEVELNEEDED);
    CHECK(sound->SetCooperativeLevel((HWND)(UINT_PTR)1, DSSCL_NORMAL) == DS_OK);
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
    CHECK(buffer->Release() == 0 && twin->Release() == 0 && sound->Release() == 0);
    return 0;
}
