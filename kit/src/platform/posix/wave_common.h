/* Wave format parsing shared by waveOut (wave.c) and waveIn (wavein.c). */
#ifndef KIT_WAVE_COMMON_H
#define KIT_WAVE_COMMON_H

#include <SDL3/SDL.h>
#include <mmsystem.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct KitWaveFormat {
    uint32_t rate, block, bytes_per_sec;
    uint16_t channels, bits;
    bool is_float;
    bool packed24; /* 24-bit PCM, stored as packed 3-byte samples; SDL's stream uses S32LE */
} KitWaveFormat;

/* Reads a WAVEFORMATEX, including WAVEFORMATEXTENSIBLE (the first 16 bytes and its cbSize extension). */
bool kit_wave_parse_format(LPCWAVEFORMATEX format, KitWaveFormat *out);
DWORD kit_wave_formats(void); /* the WAVEOUTCAPS/WAVEINCAPS dwFormats bit mask */
SDL_AudioFormat kit_wave_sdl_format(const KitWaveFormat *format);
int kit_wave_pcm24_to_s32(const uint8_t *in, int bytes, uint8_t *out, int room);
int kit_wave_s32_to_pcm24(const uint8_t *in, int bytes, uint8_t *out, int room);

#ifdef __cplusplus
}
#endif

#endif
