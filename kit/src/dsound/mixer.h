/* Mixes playing sounds to stereo. From rr95's src/audio/mixer.h. */
#ifndef KIT_DSOUND_MIXER_H
#define KIT_DSOUND_MIXER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define RR_VOLUME_MIN (-10000)
#define RR_PAN_LEFT (-10000)
#define RR_PAN_RIGHT 10000
#define RR_FREQUENCY_MIN 100u
#define RR_FREQUENCY_MAX 100000u

typedef struct RRMixer RRMixer;
typedef struct RRSound RRSound;

typedef struct RRSoundFormat {
    uint32_t rate;
    uint16_t channels;
    uint16_t bits;
} RRSoundFormat;

typedef struct RRMixerLock {
    void (*lock)(void *user);
    void (*unlock)(void *user);
    void *user;
} RRMixerLock;

float rr_audio_attenuation_gain(int32_t hundredths_db);
void rr_audio_pan_gains(int32_t pan, float *left, float *right);
float rr_audio_sample_u8(uint8_t sample);
float rr_audio_sample_s16(int16_t sample);
bool rr_audio_format_valid(const RRSoundFormat *format);
bool rr_audio_lock_span(uint32_t size, uint32_t offset, uint32_t bytes, uint32_t *first, uint32_t *second);

/* lock may be NULL when every call comes from one thread. */
RRMixer *rr_mixer_create(uint32_t output_rate, const RRMixerLock *lock);
void rr_mixer_destroy(RRMixer *mixer);
void rr_mixer_mix(RRMixer *mixer, float *stereo, uint32_t frames);
uint32_t rr_mixer_playing(RRMixer *mixer);

/* Where the memory of the sounds made from now on comes from. NULL is malloc and free again. */
void rr_sound_use_memory(void *(*take)(uint32_t bytes), void (*give)(void *memory));
RRSound *rr_sound_create(RRMixer *mixer, const RRSoundFormat *format, uint32_t bytes);
RRSound *rr_sound_duplicate(RRSound *sound);
void rr_sound_release(RRSound *sound);
uint8_t *rr_sound_data(RRSound *sound);
uint32_t rr_sound_bytes(const RRSound *sound);
RRSoundFormat rr_sound_format(const RRSound *sound);

void rr_sound_play(RRSound *sound, bool looping);
void rr_sound_stop(RRSound *sound);
bool rr_sound_playing(RRSound *sound, bool *looping);
bool rr_sound_set_position(RRSound *sound, uint32_t byte_offset);
void rr_sound_position(RRSound *sound, uint32_t *play, uint32_t *write);
/* Places in a sound: `reached` is told, with the mark's own word, when the byte at `offset` is played, or when the sound stops. It is
 * called while the mixer is locked, so it must not call the mixer. New marks take the place of the old ones, and none are left once
 * this has returned. The marks are copied. */
#define RR_MARK_STOP 0xffffffffu
typedef struct RRMark {
    uint32_t offset;
    void *word;
} RRMark;
bool rr_sound_set_marks(RRSound *sound, const RRMark *marks, uint32_t count, void (*reached)(void *word));

void rr_sound_set_volume(RRSound *sound, int32_t hundredths_db);
void rr_sound_set_pan(RRSound *sound, int32_t pan);
void rr_sound_set_frequency(RRSound *sound, uint32_t hz);
int32_t rr_sound_volume(RRSound *sound);
int32_t rr_sound_pan(RRSound *sound);
uint32_t rr_sound_frequency(RRSound *sound);

#ifdef __cplusplus
}
#endif

#endif
