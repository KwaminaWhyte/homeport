/* Wave format parsing shared by waveOut and waveIn, following the WAVEFORMATEX and
 * WAVEFORMATEXTENSIBLE layouts from Microsoft's documentation. */
#include "wave_common.h"

#include <string.h>

const GUID KSDATAFORMAT_SUBTYPE_PCM = {0x00000001, 0x0000, 0x0010,
                                       {0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71}};
const GUID KSDATAFORMAT_SUBTYPE_IEEE_FLOAT = {0x00000003, 0x0000, 0x0010,
                                              {0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71}};

static bool same_guid(const GUID *a, const GUID *b)
{
    return a->Data1 == b->Data1 && a->Data2 == b->Data2 && a->Data3 == b->Data3 &&
           memcmp(a->Data4, b->Data4, sizeof a->Data4) == 0;
}

bool kit_wave_parse_format(LPCWAVEFORMATEX format, KitWaveFormat *into)
{
    if (!format) return false;
    WORD tag = format->wFormatTag, channels = format->nChannels, bits = format->wBitsPerSample;
    bool is_float = false, packed24 = false;
    if (channels < 1 || channels > 8) return false;
    if (format->nSamplesPerSec < 100 || format->nSamplesPerSec > 192000) return false;
    if (tag == WAVE_FORMAT_EXTENSIBLE) {
        if (format->cbSize < 22) return false;
        const WAVEFORMATEXTENSIBLE *ext = (const WAVEFORMATEXTENSIBLE *)format;
        WORD valid = ext->Samples.wValidBitsPerSample;
        if (valid && valid > bits) return false;
        if (same_guid(&ext->SubFormat, &KSDATAFORMAT_SUBTYPE_PCM)) tag = WAVE_FORMAT_PCM;
        else if (same_guid(&ext->SubFormat, &KSDATAFORMAT_SUBTYPE_IEEE_FLOAT)) tag = WAVE_FORMAT_IEEE_FLOAT;
        else return false;
        /* A container wider than the valid bits is not converted, so only whole samples are accepted. */
        if (valid && valid != bits) return false;
    }
    if (tag == WAVE_FORMAT_PCM) {
        if (bits != 8 && bits != 16 && bits != 24 && bits != 32) return false;
        packed24 = bits == 24;
    } else if (tag == WAVE_FORMAT_IEEE_FLOAT) {
        if (bits != 32) return false;
        is_float = true;
    } else {
        return false;
    }
    uint32_t block = (uint32_t)channels * (uint32_t)(bits / 8);
    if (format->nBlockAlign != block) return false;
    if (into) {
        into->rate = format->nSamplesPerSec;
        into->channels = channels;
        into->bits = bits;
        into->block = block;
        into->bytes_per_sec = format->nSamplesPerSec * block;
        into->is_float = is_float;
        into->packed24 = packed24;
    }
    return true;
}

DWORD kit_wave_formats(void)
{
    return WAVE_FORMAT_1M08 | WAVE_FORMAT_1S08 | WAVE_FORMAT_1M16 | WAVE_FORMAT_1S16 |
           WAVE_FORMAT_2M08 | WAVE_FORMAT_2S08 | WAVE_FORMAT_2M16 | WAVE_FORMAT_2S16 |
           WAVE_FORMAT_4M08 | WAVE_FORMAT_4S08 | WAVE_FORMAT_4M16 | WAVE_FORMAT_4S16 |
           WAVE_FORMAT_48M08 | WAVE_FORMAT_48S08 | WAVE_FORMAT_48M16 | WAVE_FORMAT_48S16 |
           WAVE_FORMAT_96M08 | WAVE_FORMAT_96S08 | WAVE_FORMAT_96M16 | WAVE_FORMAT_96S16;
}

SDL_AudioFormat kit_wave_sdl_format(const KitWaveFormat *format)
{
    if (format->is_float) return SDL_AUDIO_F32LE;
    switch (format->bits) {
    case 8: return SDL_AUDIO_U8;
    case 16: return SDL_AUDIO_S16LE;
    default: return SDL_AUDIO_S32LE; /* 32-bit PCM, and 24-bit PCM carried in 32 bits */
    }
}

/* Packed signed 24-bit little-endian samples to signed 32-bit, keeping their top bits. */
int kit_wave_pcm24_to_s32(const uint8_t *in, int bytes, uint8_t *out, int room)
{
    int samples = bytes / 3, written = 0;
    for (int i = 0; i < samples && written + 4 <= room; ++i) {
        uint32_t value = (uint32_t)in[i * 3] << 8 | (uint32_t)in[i * 3 + 1] << 16 | (uint32_t)in[i * 3 + 2] << 24;
        memcpy(out + written, &value, sizeof value);
        written += 4;
    }
    return written;
}

int kit_wave_s32_to_pcm24(const uint8_t *in, int bytes, uint8_t *out, int room)
{
    int samples = bytes / 4, written = 0;
    for (int i = 0; i < samples && written + 3 <= room; ++i) {
        uint32_t value;
        memcpy(&value, in + i * 4, sizeof value);
        out[written++] = (uint8_t)(value >> 8);
        out[written++] = (uint8_t)(value >> 16);
        out[written++] = (uint8_t)(value >> 24);
    }
    return written;
}
