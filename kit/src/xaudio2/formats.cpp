/* What a source voice can play: PCM and floats as they are, and the two kinds of ADPCM through the kit's audio codecs (acm.c). */
#include "engine.h"

#include <msacm.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace xaudio2 {

Decoder::~Decoder()
{
    if (codec) acmStreamClose(static_cast<HACMSTREAM>(codec), 0);
}

static HRESULT refuse(const char *what)
{
    fprintf(stderr, "XAudio2: %s\n", what);
    return XAUDIO2_E_INVALID_CALL;
}

HRESULT Decoder::open(const WAVEFORMATEX *format)
{
    WORD tag = format->wFormatTag;
    const WORD bits = format->wBitsPerSample;
    channels = format->nChannels, rate = format->nSamplesPerSec, block = format->nBlockAlign;
    if (!channels || channels > XAUDIO2_MAX_AUDIO_CHANNELS || rate < XAUDIO2_MIN_SAMPLE_RATE || rate > XAUDIO2_MAX_SAMPLE_RATE) return XAUDIO2_E_INVALID_CALL;
    if (tag == WAVE_FORMAT_EXTENSIBLE) {
        if (format->cbSize < 22) return XAUDIO2_E_INVALID_CALL;
        const auto more = reinterpret_cast<const WAVEFORMATEXTENSIBLE *>(format);
        /* A kind of data has the number of its old tag followed by the same twelve bytes. */
        if (std::memcmp(&more->SubFormat.Data2, &KSDATAFORMAT_SUBTYPE_PCM.Data2, 12)) return refuse("a sound in a format that is not known");
        tag = (WORD)more->SubFormat.Data1, mask = more->dwChannelMask;
    }
    switch (tag) {
    case WAVE_FORMAT_PCM: /* 20 bits, and 24 in 32, are at the top of their container */
        if (bits != 8 && bits != 16 && bits != 24 && bits != 32) return XAUDIO2_E_INVALID_CALL;
        kind = bits == 8 ? U8 : bits == 16 ? S16 : bits == 24 ? S24 : S32;
        return block == channels * bits / 8 ? S_OK : XAUDIO2_E_INVALID_CALL;
    case WAVE_FORMAT_IEEE_FLOAT:
        kind = F32;
        return bits == 32 && block == channels * 4 ? S_OK : XAUDIO2_E_INVALID_CALL;
    case WAVE_FORMAT_ADPCM:
    case WAVE_FORMAT_IMA_ADPCM: {
        kind = ADPCM;
        const uint32_t header = (tag == WAVE_FORMAT_ADPCM ? 7 : 4) * channels, first = tag == WAVE_FORMAT_ADPCM ? 2 : 1;
        if (block <= header) return XAUDIO2_E_INVALID_CALL;
        block_frames = (block - header) * 2 / channels + first;
        if (format->cbSize >= 2) {
            WORD said;
            std::memcpy(&said, format + 1, sizeof said);
            if (said > 0 && said < block_frames) block_frames = said;
        }
        WAVEFORMATEX plain = {};
        plain.wFormatTag = WAVE_FORMAT_PCM, plain.nChannels = (WORD)channels, plain.nSamplesPerSec = rate, plain.wBitsPerSample = 16;
        plain.nBlockAlign = (WORD)(channels * 2), plain.nAvgBytesPerSec = rate * channels * 2;
        HACMSTREAM made = nullptr;
        if (acmStreamOpen(&made, nullptr, const_cast<WAVEFORMATEX *>(format), &plain, nullptr, 0, 0, 0)) return XAUDIO2_E_INVALID_CALL;
        codec = made;
        return S_OK;
    }
    case 0x0161: case 0x0162: case 0x0163: case 0x0166:
        return refuse("a sound in xWMA or XMA cannot be played: macOS has no decoder for Windows Media Audio");
    default:
        return refuse("a sound in a format that is not known");
    }
}

void Decoder::read(const BYTE *data, uint32_t frame, uint32_t count, float *out)
{
    const size_t samples = (size_t)count * channels;
    const BYTE *in = data + (size_t)frame * block;
    switch (kind) {
    case U8:
        for (size_t i = 0; i < samples; ++i) out[i] = (float)(in[i] - 128) / 128;
        return;
    case S16:
        for (size_t i = 0; i < samples; ++i) {
            int16_t value;
            std::memcpy(&value, in + i * 2, 2);
            out[i] = (float)value / 32768;
        }
        return;
    case S24:
        for (size_t i = 0; i < samples; ++i, in += 3) out[i] = (float)((int32_t)((uint32_t)in[0] << 8 | (uint32_t)in[1] << 16 | (uint32_t)in[2] << 24) >> 8) / 8388608;
        return;
    case S32:
        for (size_t i = 0; i < samples; ++i) {
            int32_t value;
            std::memcpy(&value, in + i * 4, 4);
            out[i] = (float)((double)value / 2147483648.0);
        }
        return;
    case F32:
        std::memcpy(out, in, samples * 4);
        return;
    case ADPCM: break;
    }
    while (count) { /* a block at a time, which stays until another is needed */
        const uint32_t wanted = frame / block_frames, inside = frame % block_frames;
        if (wanted < cached_from || wanted >= cached_to) {
            decoded.assign((size_t)block * 2 + (size_t)channels * 2, 0);
            ACMSTREAMHEADER header = {};
            header.cbStruct = sizeof header;
            header.pbSrc = const_cast<BYTE *>(data + (size_t)wanted * block), header.cbSrcLength = block;
            header.pbDst = reinterpret_cast<BYTE *>(decoded.data()), header.cbDstLength = (DWORD)(decoded.size() * 2);
            if (!acmStreamPrepareHeader(static_cast<HACMSTREAM>(codec), &header, 0)) {
                acmStreamConvert(static_cast<HACMSTREAM>(codec), &header, 0);
                acmStreamUnprepareHeader(static_cast<HACMSTREAM>(codec), &header, 0);
            }
            cached_from = wanted, cached_to = wanted + 1;
        }
        const uint32_t now = std::min(count, block_frames - inside);
        const int16_t *from = &decoded[(size_t)inside * channels];
        for (size_t i = 0; i < (size_t)now * channels; ++i) *out++ = (float)from[i] / 32768;
        frame += now, count -= now;
    }
}

} // namespace xaudio2
