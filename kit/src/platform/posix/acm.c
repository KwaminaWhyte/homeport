/* The audio codecs of msacm.h. ADPCM is made of blocks that stand alone, and G.711 of single bytes, so nothing is kept between calls.
 * GSM and MP3 are packets that build on each other: macOS decodes them (codec.h), and a stream keeps what is not whole yet. */
#include "acm_laws.h"
#include "codec.h"
#include "wave_common.h"

#include <msacm.h>
#include <stdlib.h>
#include <string.h>

enum { MS_ADPCM = 1, IMA_ADPCM, GSM, A_LAW, MU_LAW, MP3, PCM, CODECS = PCM, MS_COEFFICIENTS = 7, MOST_COEFFICIENTS = 32, LARGEST_FORMAT = 50 };
static const struct { const char *short_name, *long_name; WORD maker, product, tag; DWORD support; } codecs[CODECS + 1] = {
    [MS_ADPCM] = {"MS-ADPCM", "Microsoft ADPCM CODEC", 1, 33, WAVE_FORMAT_ADPCM, ACMDRIVERDETAILS_SUPPORTF_CODEC},
    [IMA_ADPCM] = {"IMA-ADPCM", "Microsoft IMA ADPCM CODEC", 1, 34, WAVE_FORMAT_IMA_ADPCM, ACMDRIVERDETAILS_SUPPORTF_CODEC},
    [GSM] = {"GSM 6.10", "Microsoft GSM 6.10 Audio CODEC", 1, 36, WAVE_FORMAT_GSM610, ACMDRIVERDETAILS_SUPPORTF_CODEC},
    [A_LAW] = {"A-Law", "Microsoft CCITT G.711 A-Law CODEC", 1, 37, WAVE_FORMAT_ALAW, ACMDRIVERDETAILS_SUPPORTF_CODEC},
    [MU_LAW] = {"u-Law", "Microsoft CCITT G.711 u-Law CODEC", 1, 37, WAVE_FORMAT_MULAW, ACMDRIVERDETAILS_SUPPORTF_CODEC},
    [MP3] = {"MPEG Layer-3 Codec", "MPEG Layer-3 Codec (decode only)", 172, 9, WAVE_FORMAT_MPEGLAYER3, ACMDRIVERDETAILS_SUPPORTF_CODEC},
    [PCM] = {"MS-PCM", "Microsoft PCM Converter", 1, 38, WAVE_FORMAT_PCM, ACMDRIVERDETAILS_SUPPORTF_CONVERTER}};

enum { MOST_KEPT = 4096 }; /* more than the largest MP3 packet, which has 1441 bytes */
typedef struct Kept {
    Codec *codec;
    size_t bytes;
    int frames, given; /* that came out, and how many of them are with the program */
    uint8_t in[MOST_KEPT];
    int16_t out[CODEC_MOST_FRAMES * 2];
} Kept;

typedef struct Stream {
    uint32_t magic;
    int codec;
    KitWaveFormat from, to; /* of ADPCM, `from` is what comes out of it: 16 bits */
    DWORD block, frames;    /* bytes and sample frames in one block of the source */
    int coefficients;
    int16_t coefficient[MOST_COEFFICIENTS][2];
    bool packs; /* G.711 in the other direction: from plain sound */
    DWORD average; /* bytes in a second of MP3 */
    Kept *kept; /* of an open stream of packets */
} Stream;
#define STREAM_MAGIC 0x534d4341u

static Stream *stream_of(HACMSTREAM handle)
{
    Stream *stream = (Stream *)(void *)handle;
    return stream && stream->magic == STREAM_MAGIC ? stream : NULL;
}
static int codec_of(const void *handle) /* a driver and its id are the same small number here */
{
    uintptr_t number = (uintptr_t)handle;
    return number >= 1 && number <= CODECS ? (int)number : 0;
}

MMRESULT WINAPI acmMetrics(HACMOBJ object, UINT metric, LPVOID value)
{
    (void)object;
    if (!value) return MMSYSERR_INVALPARAM;
    switch (metric) {
    case ACM_METRIC_MAX_SIZE_FORMAT: *(DWORD *)value = LARGEST_FORMAT; return MMSYSERR_NOERROR;
    case ACM_METRIC_MAX_SIZE_FILTER:
    case ACM_METRIC_COUNT_FILTERS: *(DWORD *)value = 0; return MMSYSERR_NOERROR;
    case ACM_METRIC_COUNT_DRIVERS: *(DWORD *)value = CODECS; return MMSYSERR_NOERROR;
    case ACM_METRIC_COUNT_CODECS: *(DWORD *)value = CODECS - 1; return MMSYSERR_NOERROR;
    case ACM_METRIC_COUNT_CONVERTERS: *(DWORD *)value = 1; return MMSYSERR_NOERROR;
    default: return MMSYSERR_NOTSUPPORTED;
    }
}

MMRESULT WINAPI acmDriverEnum(ACMDRIVERENUMCB callback, DWORD_PTR instance, DWORD flags)
{
    (void)flags;
    if (!callback) return MMSYSERR_INVALPARAM;
    for (int i = 1; i <= CODECS && callback((HACMDRIVERID)(uintptr_t)i, instance, codecs[i].support); ++i) {}
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI acmDriverDetailsA(HACMDRIVERID id, LPACMDRIVERDETAILSA details, DWORD flags)
{
    int codec = codec_of(id);
    if (!codec) return MMSYSERR_INVALHANDLE;
    if (flags) return MMSYSERR_INVALFLAG;
    if (!details || details->cbStruct < sizeof(DWORD)) return MMSYSERR_INVALPARAM;
    ACMDRIVERDETAILSA all = {.cbStruct = min(details->cbStruct, (DWORD)sizeof all), .fccType = ACMDRIVERDETAILS_FCCTYPE_AUDIOCODEC, .wMid = codecs[codec].maker,
        .wPid = codecs[codec].product, .vdwACM = 0x03320000, .vdwDriver = 0x04000000, .fdwSupport = codecs[codec].support, .cFormatTags = codec == PCM ? 1 : 2};
    strcpy(all.szShortName, codecs[codec].short_name);
    strcpy(all.szLongName, codecs[codec].long_name);
    memcpy(details, &all, all.cbStruct);
    return MMSYSERR_NOERROR;
}

MMRESULT WINAPI acmDriverOpen(LPHACMDRIVER driver, HACMDRIVERID id, DWORD flags)
{
    if (!driver) return MMSYSERR_INVALPARAM;
    *driver = NULL;
    if (!codec_of(id)) return MMSYSERR_INVALHANDLE;
    if (flags) return MMSYSERR_INVALFLAG;
    *driver = (HACMDRIVER)(void *)id;
    return MMSYSERR_NOERROR;
}
MMRESULT WINAPI acmDriverClose(HACMDRIVER driver, DWORD flags) { (void)flags; return codec_of(driver) ? MMSYSERR_NOERROR : MMSYSERR_INVALHANDLE; }

/* The formats */

static WORD extra_word(LPCWAVEFORMATEX format, int which)
{
    WORD word = 0;
    if (format->cbSize >= (which + 1) * 2) memcpy(&word, (const BYTE *)format + sizeof *format + which * 2, 2);
    return word;
}
static bool plain(LPCWAVEFORMATEX format, KitWaveFormat *out)
{
    return format->wFormatTag == WAVE_FORMAT_PCM && kit_wave_parse_format(format, out);
}

/* What the stream needs to know of the source. False when it is not this codec's, or broken. */
static bool read_source(int codec, LPCWAVEFORMATEX from, Stream *out)
{
    static const int16_t usual[MS_COEFFICIENTS][2] = {{256, 0}, {512, -256}, {0, 0}, {192, 64}, {240, 0}, {460, -208}, {392, -232}};
    out->codec = codec;
    if (codec == A_LAW || codec == MU_LAW) {
        out->packs = plain(from, &out->from) && out->from.bits == 16;
        if (out->packs) return out->block = out->from.block, out->frames = 1, true;
    }
    if (from->wFormatTag != codecs[codec].tag) return false;
    if (codec == PCM) {
        if (!plain(from, &out->from)) return false;
        out->block = out->from.block, out->frames = 1;
        return true;
    }
    DWORD channels = from->nChannels, head = channels * (codec == MS_ADPCM ? 7 : 4);
    if (channels < 1 || channels > 2 || !from->nSamplesPerSec) return false;
    if (codec >= GSM) {
        out->from = (KitWaveFormat){.rate = from->nSamplesPerSec, .channels = (uint16_t)channels, .bits = 16, .block = channels * 2, .bytes_per_sec = from->nSamplesPerSec * channels * 2};
        out->block = codec == MP3 ? 1 : from->nBlockAlign, out->frames = codec == GSM ? 320 : 1, out->average = max(from->nAvgBytesPerSec, 1000);
        return codec == GSM ? channels == 1 && from->nBlockAlign == 65 : codec == MP3 || (from->wBitsPerSample == 8 && from->nBlockAlign == channels);
    }
    if (from->wBitsPerSample != 4 || from->nBlockAlign <= head) return false;
    DWORD fits = (from->nBlockAlign - head) * 2 / channels + (codec == MS_ADPCM ? 2 : 1);
    out->from = (KitWaveFormat){.rate = from->nSamplesPerSec, .channels = (uint16_t)channels, .bits = 16, .block = channels * 2, .bytes_per_sec = from->nSamplesPerSec * channels * 2};
    out->block = from->nBlockAlign, out->frames = extra_word(from, 0);
    if (out->frames < (codec == MS_ADPCM ? 2 : 1) || out->frames > fits) out->frames = fits;
    if (codec == IMA_ADPCM) return true;
    out->coefficients = extra_word(from, 1);
    if (out->coefficients < 1 || out->coefficients > MOST_COEFFICIENTS || from->cbSize < 4 + out->coefficients * 4) {
        out->coefficients = MS_COEFFICIENTS;
        memcpy(out->coefficient, usual, sizeof usual);
    } else memcpy(out->coefficient, (const BYTE *)from + sizeof *from + 4, (size_t)out->coefficients * 4);
    return true;
}
static bool can_give(const Stream *stream, LPCWAVEFORMATEX to, KitWaveFormat *out)
{
    if (stream->packs) {
        *out = (KitWaveFormat){.rate = to->nSamplesPerSec, .channels = to->nChannels, .bits = 8, .block = to->nChannels, .bytes_per_sec = to->nSamplesPerSec * to->nChannels};
        return to->wFormatTag == codecs[stream->codec].tag && to->wBitsPerSample == 8 && out->rate == stream->from.rate && out->channels == stream->from.channels;
    }
    if (!plain(to, out) || (out->bits != 8 && out->bits != 16)) return false;
    return stream->codec == PCM ? stream->from.bits == 8 || stream->from.bits == 16
                                : out->bits == 16 && out->rate == stream->from.rate && out->channels == stream->from.channels;
}

MMRESULT WINAPI acmFormatSuggest(HACMDRIVER driver, LPWAVEFORMATEX from, LPWAVEFORMATEX to, DWORD size, DWORD flags)
{
    if (driver && !codec_of(driver)) return MMSYSERR_INVALHANDLE;
    if (!from || !to || size < 16) return MMSYSERR_INVALPARAM;
    if (flags & ~(DWORD)ACM_FORMATSUGGESTF_TYPEMASK) return MMSYSERR_INVALFLAG;
    for (int codec = 1; codec <= CODECS; ++codec) {
        Stream stream = {0};
        KitWaveFormat made;
        if ((driver && codec != codec_of(driver)) || !read_source(codec, from, &stream)) continue;
        if (stream.packs && !(flags & ACM_FORMATSUGGESTF_WFORMATTAG)) continue; /* plain sound becomes plain sound, unless the program names the kind */
        WAVEFORMATEX answer = {.wFormatTag = flags & ACM_FORMATSUGGESTF_WFORMATTAG ? to->wFormatTag : WAVE_FORMAT_PCM,
            .nChannels = flags & ACM_FORMATSUGGESTF_NCHANNELS ? to->nChannels : stream.from.channels,
            .nSamplesPerSec = flags & ACM_FORMATSUGGESTF_NSAMPLESPERSEC ? to->nSamplesPerSec : stream.from.rate,
            .wBitsPerSample = flags & ACM_FORMATSUGGESTF_WBITSPERSAMPLE ? to->wBitsPerSample : stream.packs ? 8 : stream.from.bits};
        answer.nBlockAlign = (WORD)(answer.nChannels * answer.wBitsPerSample / 8);
        answer.nAvgBytesPerSec = answer.nSamplesPerSec * answer.nBlockAlign;
        if (!can_give(&stream, &answer, &made)) continue;
        memcpy(to, &answer, min(size, (DWORD)sizeof answer));
        return MMSYSERR_NOERROR;
    }
    return ACMERR_NOTPOSSIBLE;
}

/* Streams */

MMRESULT WINAPI acmStreamOpen(LPHACMSTREAM out, HACMDRIVER driver, LPWAVEFORMATEX from, LPWAVEFORMATEX to, LPWAVEFILTER filter,
                              DWORD_PTR callback, DWORD_PTR instance, DWORD flags)
{
    (void)instance;
    if (out) *out = NULL;
    if (driver && !codec_of(driver)) return MMSYSERR_INVALHANDLE;
    if (!from || !to || (!out && !(flags & ACM_STREAMOPENF_QUERY))) return MMSYSERR_INVALPARAM;
    if (filter || callback || flags & ~(DWORD)(ACM_STREAMOPENF_QUERY | ACM_STREAMOPENF_NONREALTIME)) return ACMERR_NOTPOSSIBLE;
    for (int codec = 1; codec <= CODECS; ++codec) {
        Stream stream = {.magic = STREAM_MAGIC};
        if ((driver && codec != codec_of(driver)) || !read_source(codec, from, &stream) || !can_give(&stream, to, &stream.to)) continue;
        if (flags & ACM_STREAMOPENF_QUERY) return MMSYSERR_NOERROR;
        Stream *made = malloc(sizeof *made);
        if (!made) return MMSYSERR_NOMEM;
        if (codec == GSM || codec == MP3) {
            stream.kept = calloc(1, sizeof *stream.kept);
            if (stream.kept) stream.kept->codec = codec_open(codec == GSM ? CODEC_GSM : CODEC_MP3, stream.from.rate, stream.from.channels);
            if (!stream.kept || !stream.kept->codec) return free(stream.kept), free(made), ACMERR_NOTPOSSIBLE;
        }
        *made = stream;
        *out = (HACMSTREAM)(void *)made;
        return MMSYSERR_NOERROR;
    }
    return ACMERR_NOTPOSSIBLE;
}
MMRESULT WINAPI acmStreamClose(HACMSTREAM handle, DWORD flags)
{
    Stream *stream = stream_of(handle);
    (void)flags;
    if (!stream) return MMSYSERR_INVALHANDLE;
    stream->magic = 0;
    if (stream->kept) codec_close(stream->kept->codec), free(stream->kept);
    free(stream);
    return MMSYSERR_NOERROR;
}
static void forget(Kept *kept)
{
    codec_reset(kept->codec);
    kept->bytes = 0, kept->frames = kept->given = 0;
}
MMRESULT WINAPI acmStreamReset(HACMSTREAM handle, DWORD flags)
{
    const Stream *stream = stream_of(handle);
    (void)flags;
    if (!stream) return MMSYSERR_INVALHANDLE;
    if (stream->kept) forget(stream->kept);
    return MMSYSERR_NOERROR;
}

/* Sample frames that come out of so many. */
static uint64_t frames_out(const Stream *stream, uint64_t frames) { return (frames * stream->to.rate + stream->from.rate - 1) / stream->from.rate; }

MMRESULT WINAPI acmStreamSize(HACMSTREAM handle, DWORD input, LPDWORD output, DWORD flags)
{
    const Stream *stream = stream_of(handle);
    if (!stream) return MMSYSERR_INVALHANDLE;
    if (!output || !input) return MMSYSERR_INVALPARAM;
    if (flags & ~(DWORD)ACM_STREAMSIZEF_DESTINATION) return MMSYSERR_INVALFLAG;
    *output = 0;
    if (stream->codec == MP3) { /* its packets differ in size: whole ones, and one more for what is kept */
        const uint64_t frames = flags & ACM_STREAMSIZEF_DESTINATION ? input / stream->to.block : ((uint64_t)input * stream->to.rate / stream->average / CODEC_MOST_FRAMES + 2) * CODEC_MOST_FRAMES;
        const uint64_t size = flags & ACM_STREAMSIZEF_DESTINATION ? frames * stream->average / stream->to.rate : frames * stream->to.block;
        *output = size > UINT32_MAX ? 0 : (DWORD)size;
    } else if (flags & ACM_STREAMSIZEF_DESTINATION) {
        uint64_t frames = (uint64_t)(input / stream->to.block) * stream->from.rate / stream->to.rate;
        *output = (DWORD)(frames / stream->frames * stream->block);
    } else {
        uint64_t blocks = ((uint64_t)input + stream->block - 1) / stream->block, size = frames_out(stream, blocks * stream->frames) * stream->to.block;
        *output = size > UINT32_MAX ? 0 : (DWORD)size;
    }
    return *output ? MMSYSERR_NOERROR : ACMERR_NOTPOSSIBLE;
}

MMRESULT WINAPI acmStreamPrepareHeader(HACMSTREAM handle, LPACMSTREAMHEADER header, DWORD flags)
{
    (void)flags;
    if (!stream_of(handle)) return MMSYSERR_INVALHANDLE;
    if (!header || header->cbStruct < sizeof *header || !header->pbSrc || !header->pbDst) return MMSYSERR_INVALPARAM;
    header->fdwStatus |= ACMSTREAMHEADER_STATUSF_PREPARED;
    return MMSYSERR_NOERROR;
}
MMRESULT WINAPI acmStreamUnprepareHeader(HACMSTREAM handle, LPACMSTREAMHEADER header, DWORD flags)
{
    (void)flags;
    if (!stream_of(handle)) return MMSYSERR_INVALHANDLE;
    if (!header) return MMSYSERR_INVALPARAM;
    if (!(header->fdwStatus & ACMSTREAMHEADER_STATUSF_PREPARED)) return ACMERR_UNPREPARED;
    header->fdwStatus &= ~(DWORD)ACMSTREAMHEADER_STATUSF_PREPARED;
    return MMSYSERR_NOERROR;
}

static int clamp16(int value) { return value < INT16_MIN ? INT16_MIN : value > INT16_MAX ? INT16_MAX : value; }
static int word_at(const BYTE *in) { return (int16_t)(in[0] | in[1] << 8); }

/* One block. A short one gives the frames that it has. */
static DWORD ms_block(const Stream *stream, const BYTE *in, DWORD size, int16_t *out)
{
    static const int steps[16] = {230, 230, 230, 230, 307, 409, 512, 614, 768, 614, 512, 409, 307, 230, 230, 230};
    DWORD channels = stream->from.channels, head = 7 * channels;
    int delta[2], newer[2], older[2];
    const int16_t *weights[2];
    if (size < head) return 0;
    for (DWORD c = 0; c < channels; ++c) {
        weights[c] = stream->coefficient[in[c] < stream->coefficients ? in[c] : 0];
        delta[c] = word_at(in + channels + c * 2), newer[c] = word_at(in + channels * 3 + c * 2), older[c] = word_at(in + channels * 5 + c * 2);
        out[c] = (int16_t)older[c], out[channels + c] = (int16_t)newer[c];
    }
    DWORD frames = min(stream->frames, (size - head) * 2 / channels + 2);
    for (DWORD i = 0; i < (frames - 2) * channels; ++i) {
        DWORD c = i % channels;
        int code = i & 1 ? in[head + i / 2] & 15 : in[head + i / 2] >> 4;
        int guess = (newer[c] * weights[c][0] + older[c] * weights[c][1]) / 256;
        older[c] = newer[c];
        newer[c] = clamp16(guess + (code >= 8 ? code - 16 : code) * delta[c]);
        delta[c] = max(delta[c] * steps[code] / 256, 16);
        out[2 * channels + i] = (int16_t)newer[c];
    }
    return frames;
}

static DWORD ima_block(const Stream *stream, const BYTE *in, DWORD size, int16_t *out)
{
    static const int moves[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
    static const int16_t steps[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157,
        173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749,
        3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
    DWORD channels = stream->from.channels, head = 4 * channels;
    if (size < head) return 0;
    DWORD frames = min(stream->frames, (size - head) / head * 8 + 1); /* eight samples of each channel in turn */
    for (DWORD c = 0; c < channels; ++c) {
        int value = word_at(in + c * 4), index = min(in[c * 4 + 2], 88);
        out[c] = (int16_t)value;
        for (DWORD i = 0; i + 1 < frames; ++i) {
            BYTE both = in[head + i / 8 * head + c * 4 + i % 8 / 2];
            int code = i & 1 ? both >> 4 : both & 15, step = steps[index];
            int change = step / 8 + (code & 1 ? step / 4 : 0) + (code & 2 ? step / 2 : 0) + (code & 4 ? step : 0);
            value = clamp16(code & 8 ? value - change : value + change);
            index = max(0, min(index + moves[code & 7], 88));
            out[(i + 1) * channels + c] = (int16_t)value;
        }
    }
    return frames;
}

static bool convert_pcm(const Stream *stream, ACMSTREAMHEADER *header, DWORD frames)
{
    SDL_AudioSpec from = {kit_wave_sdl_format(&stream->from), stream->from.channels, (int)stream->from.rate}, to = {kit_wave_sdl_format(&stream->to), stream->to.channels, (int)stream->to.rate};
    Uint8 *made = NULL;
    int size = 0;
    if (!frames) return true;
    if (!SDL_ConvertAudioSamples(&from, header->pbSrc, (int)(frames * stream->from.block), &to, &made, &size)) return false;
    header->cbDstLengthUsed = min((DWORD)size, header->cbDstLength) / stream->to.block * stream->to.block;
    memcpy(header->pbDst, made, header->cbDstLengthUsed);
    SDL_free(made);
    return true;
}

/* How long the packet is that the kept bytes begin with; 0 when it is not whole yet. What is no packet is dropped: tags, and the rest of
 * one that the program began in the middle of. */
static size_t packet(const Stream *stream, Kept *kept)
{
    size_t at = 0, length = 0;
    if (stream->codec == GSM) return kept->bytes >= stream->block ? stream->block : 0;
    for (; at + 4 <= kept->bytes; ++at) {
        length = mp3_packet(kept->in + at, stream->from.rate);
        const uint8_t *after = kept->in + at + length;
        if (length && (at + length + 2 > kept->bytes || (after[0] == 0xff && after[1] >= 0xe0) || (after[0] == 'T' && after[1] == 'A'))) break;
        length = 0;
    }
    kept->bytes -= at;
    memmove(kept->in, kept->in + at, kept->bytes);
    return length <= kept->bytes ? length : 0;
}

static void convert_packets(const Stream *stream, ACMSTREAMHEADER *header)
{
    Kept *kept = stream->kept;
    for (;;) {
        const DWORD room = (header->cbDstLength - header->cbDstLengthUsed) / stream->to.block, ready = min((DWORD)(kept->frames - kept->given), room);
        memcpy(header->pbDst + header->cbDstLengthUsed, kept->out + kept->given * stream->to.channels, ready * stream->to.block);
        header->cbDstLengthUsed += ready * stream->to.block, kept->given += (int)ready;
        if (ready == room) return;
        const size_t more = min(MOST_KEPT - kept->bytes, (size_t)(header->cbSrcLength - header->cbSrcLengthUsed));
        memcpy(kept->in + kept->bytes, header->pbSrc + header->cbSrcLengthUsed, more);
        kept->bytes += more, header->cbSrcLengthUsed += (DWORD)more;
        const size_t length = packet(stream, kept);
        if (!length && !more) return;
        if (!length) continue;
        kept->frames = codec_decode(kept->codec, kept->in, length, kept->out), kept->given = 0;
        if (kept->frames < 0) codec_reset(kept->codec), kept->frames = 0;
        kept->bytes -= length;
        memmove(kept->in, kept->in + length, kept->bytes);
    }
}

MMRESULT WINAPI acmStreamConvert(HACMSTREAM handle, LPACMSTREAMHEADER header, DWORD flags)
{
    const Stream *stream = stream_of(handle);
    if (!stream) return MMSYSERR_INVALHANDLE;
    if (!header || header->cbStruct < sizeof *header) return MMSYSERR_INVALPARAM;
    if (!(header->fdwStatus & ACMSTREAMHEADER_STATUSF_PREPARED)) return ACMERR_UNPREPARED;
    header->cbSrcLengthUsed = header->cbDstLengthUsed = 0;
    if (stream->kept) {
        if (flags & ACM_STREAMCONVERTF_START) forget(stream->kept);
        convert_packets(stream, header);
    } else if (stream->codec == A_LAW || stream->codec == MU_LAW) {
        const DWORD frames = min(header->cbSrcLength / stream->block, header->cbDstLength / stream->to.block);
        kit_law_convert(stream->codec == A_LAW, stream->packs, header->pbSrc, header->pbDst, (size_t)frames * stream->from.channels);
        header->cbSrcLengthUsed = frames * stream->block, header->cbDstLengthUsed = frames * stream->to.block;
    } else if (stream->codec == PCM) {
        uint64_t room = (uint64_t)(header->cbDstLength / stream->to.block) * stream->from.rate / stream->to.rate;
        DWORD frames = (DWORD)min((uint64_t)(header->cbSrcLength / stream->block), room);
        if (!convert_pcm(stream, header, frames)) return MMSYSERR_NOMEM;
        header->cbSrcLengthUsed = frames * stream->block;
    } else {
        int16_t *samples = malloc((size_t)(stream->frames + 8) * stream->from.block); /* a frame count can be cut short by the format */
        if (!samples) return MMSYSERR_NOMEM;
        while (header->cbSrcLengthUsed < header->cbSrcLength) {
            DWORD size = min(header->cbSrcLength - header->cbSrcLengthUsed, stream->block);
            if (size < stream->block && flags & ACM_STREAMCONVERTF_BLOCKALIGN) break; /* the rest comes with the next call */
            DWORD frames = (stream->codec == MS_ADPCM ? ms_block : ima_block)(stream, header->pbSrc + header->cbSrcLengthUsed, size, samples);
            DWORD bytes = frames * stream->to.block;
            if (bytes > header->cbDstLength - header->cbDstLengthUsed) break;
            memcpy(header->pbDst + header->cbDstLengthUsed, samples, bytes);
            header->cbSrcLengthUsed += size, header->cbDstLengthUsed += bytes;
        }
        free(samples);
    }
    header->fdwStatus |= ACMSTREAMHEADER_STATUSF_DONE;
    return MMSYSERR_NOERROR;
}
