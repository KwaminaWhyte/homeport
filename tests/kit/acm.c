/* The audio codecs of msacm: G.711 both ways, GSM 6.10 and MP3 against what other decoders give for the same bytes. ADPCM is in xaudio2.cpp. */
#include <windows.h>
#include <msacm.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "acm_sounds.h"

const char kit_program_name[] = "acm";
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static uint32_t sum(const int16_t *samples, size_t count) /* FNV-1a */
{
    uint32_t hash = 0x811c9dc5u;
    for (size_t i = 0; i < count; ++i) hash = (hash ^ (uint16_t)samples[i]) * 16777619u;
    return hash;
}
static WAVEFORMATEX plain_format(DWORD rate, WORD channels) { return (WAVEFORMATEX){WAVE_FORMAT_PCM, channels, rate, rate * channels * 2, (WORD)(channels * 2), 16, 0}; }

/* One call. Gives back how much came out. */
static DWORD convert(HACMSTREAM stream, const void *in, DWORD bytes, void *out, DWORD room, DWORD flags, DWORD *used)
{
    ACMSTREAMHEADER header = {.cbStruct = sizeof header, .pbSrc = (BYTE *)(uintptr_t)in, .cbSrcLength = bytes, .pbDst = out, .cbDstLength = room};
    CHECK(acmStreamPrepareHeader(stream, &header, 0) == MMSYSERR_NOERROR);
    CHECK(acmStreamConvert(stream, &header, flags) == MMSYSERR_NOERROR && header.fdwStatus & ACMSTREAMHEADER_STATUSF_DONE);
    CHECK(acmStreamUnprepareHeader(stream, &header, 0) == MMSYSERR_NOERROR);
    if (used) *used = header.cbSrcLengthUsed;
    return header.cbDstLengthUsed;
}

static void laws(WORD tag, uint32_t expected)
{
    WAVEFORMATEX law = {tag, 1, 8000, 8000, 1, 8, 0}, plain = plain_format(8000, 1), suggested = {.wFormatTag = tag};
    static int16_t samples[65536], back[65536];
    static BYTE bytes[65536], again[256];
    HACMSTREAM reads = NULL, writes = NULL;
    DWORD size = 0;
    CHECK(acmStreamOpen(&reads, NULL, &law, &plain, NULL, 0, 0, 0) == MMSYSERR_NOERROR && acmStreamOpen(&writes, NULL, &plain, &law, NULL, 0, 0, 0) == MMSYSERR_NOERROR);
    if (!reads || !writes) return;
    CHECK(acmStreamSize(reads, 100, &size, ACM_STREAMSIZEF_SOURCE) == MMSYSERR_NOERROR && size == 200);
    CHECK(acmStreamSize(writes, 100, &size, ACM_STREAMSIZEF_SOURCE) == MMSYSERR_NOERROR && size == 50);
    CHECK(acmFormatSuggest(NULL, &law, &suggested, sizeof suggested, 0) == MMSYSERR_NOERROR && suggested.wFormatTag == WAVE_FORMAT_PCM && suggested.wBitsPerSample == 16);
    suggested.wFormatTag = tag;
    CHECK(acmFormatSuggest(NULL, &plain, &suggested, sizeof suggested, ACM_FORMATSUGGESTF_WFORMATTAG) == MMSYSERR_NOERROR && suggested.wFormatTag == tag && suggested.nBlockAlign == 1 && suggested.wBitsPerSample == 8);

    for (int i = 0; i < 256; ++i) bytes[i] = (BYTE)i;
    CHECK(convert(reads, bytes, 256, samples, sizeof samples, 0, NULL) == 512 && sum(samples, 256) == expected);
    CHECK(convert(writes, samples, 512, again, sizeof again, 0, NULL) == 256);
    for (int i = 0; i < 256; ++i) CHECK(again[i] == i || (samples[i] == 0 && again[i] == 0xff)); /* mu-law has two zeros */
    /* Every sample comes back as near as the law's steps allow: they are a 32nd of the range, and never finer than 16 or 8. */
    for (int i = 0; i < 65536; ++i) samples[i] = (int16_t)(i - 32768);
    CHECK(convert(writes, samples, sizeof samples, bytes, sizeof bytes, 0, NULL) == 65536 && convert(reads, bytes, sizeof bytes, back, sizeof back, 0, NULL) == sizeof back);
    int wrong = 0;
    for (int i = 0; i < 65536; ++i) wrong += abs(back[i] - samples[i]) > max(16, (abs(samples[i]) + 132) / 32 + 1);
    CHECK(wrong <= 1300); /* mu-law ends at 32124 */
    if (tag == WAVE_FORMAT_ALAW) CHECK(wrong == 0);
    CHECK(acmStreamClose(reads, 0) == MMSYSERR_NOERROR && acmStreamClose(writes, 0) == MMSYSERR_NOERROR);
}

static void gsm(void)
{
    GSM610WAVEFORMAT packed = {{WAVE_FORMAT_GSM610, 1, 8000, 1625, 65, 0, 2}, 320};
    WAVEFORMATEX plain = plain_format(8000, 1);
    int16_t out[1000];
    HACMSTREAM stream = NULL;
    DWORD size = 0, used = 0;
    CHECK(acmStreamOpen(&stream, NULL, &packed.wfx, &plain, NULL, 0, 0, 0) == MMSYSERR_NOERROR);
    if (!stream) return;
    CHECK(acmStreamSize(stream, 130, &size, ACM_STREAMSIZEF_SOURCE) == MMSYSERR_NOERROR && size == 1280);
    CHECK(convert(stream, gsm_blocks, 130, out, sizeof out, ACM_STREAMCONVERTF_BLOCKALIGN | ACM_STREAMCONVERTF_START, &used) == 1280 && used == 130);
    CHECK(sum(out, 640) == GSM_SUM);
    /* The same in pieces that end inside a block, into less room than a block needs. */
    DWORD done = 0, at = 0;
    CHECK(acmStreamReset(stream, 0) == MMSYSERR_NOERROR);
    memset(out, 0, sizeof out);
    for (int turns = 0; turns < 100 && done < 1280; ++turns)
        done += convert(stream, gsm_blocks + at, min(30u, 130 - at), (BYTE *)out + done, min(200u, (DWORD)sizeof out - done), 0, &used), at += used;
    CHECK(done == 1280 && at == 130 && sum(out, 640) == GSM_SUM);
    CHECK(acmStreamClose(stream, 0) == MMSYSERR_NOERROR);
}

/* How strong one tone is, from 0 to 1 of the whole (Goertzel). */
static double tone(const int16_t *samples, size_t count, double pitch, double rate)
{
    double turn = 2 * cos(2 * 3.14159265358979 * pitch / rate), one = 0, two = 0, all = 0;
    for (size_t i = 0; i < count; ++i) {
        double next = samples[i] + turn * one - two;
        two = one, one = next, all += (double)samples[i] * samples[i];
    }
    return all ? (one * one + two * two - turn * one * two) * 2 / ((double)count * all) : 0;
}

static void mp3(void)
{
    enum { RATE = 22050, PIECE = 104 };
    MPEGLAYER3WAVEFORMAT packed = {{WAVE_FORMAT_MPEGLAYER3, 1, RATE, 4000, 1, 0, MPEGLAYER3_WFX_EXTRA_BYTES}, MPEGLAYER3_ID_MPEG, MPEGLAYER3_FLAG_PADDING_OFF, PIECE, 1, 1393};
    WAVEFORMATEX plain = plain_format(RATE, 1), other = plain_format(44100, 1), suggested = {0};
    static BYTE file[sizeof tone_mp3 + 200];
    static int16_t whole[RATE], parts[RATE];
    HACMSTREAM stream = NULL;
    DWORD size = 0, used = 0;
    CHECK(acmFormatSuggest(NULL, &packed.wfx, &suggested, sizeof suggested, 0) == MMSYSERR_NOERROR && suggested.wFormatTag == WAVE_FORMAT_PCM && suggested.nSamplesPerSec == RATE &&
          suggested.nChannels == 1 && suggested.wBitsPerSample == 16);
    CHECK(acmStreamOpen(NULL, NULL, &packed.wfx, &other, NULL, 0, 0, ACM_STREAMOPENF_QUERY) == ACMERR_NOTPOSSIBLE);
    CHECK(acmStreamOpen(&stream, NULL, &packed.wfx, &plain, NULL, 0, 0, 0) == MMSYSERR_NOERROR);
    if (!stream) return;
    CHECK(acmStreamSize(stream, sizeof tone_mp3, &size, ACM_STREAMSIZEF_SOURCE) == MMSYSERR_NOERROR && size >= 14 * 576 * 2 && size < sizeof whole);
    const DWORD all = convert(stream, tone_mp3, sizeof tone_mp3, whole, sizeof whole, ACM_STREAMCONVERTF_START, &used);
    CHECK(used == sizeof tone_mp3 && all >= 12 * 1152 && all <= 13 * 1152); /* 13 packets of 576 samples; of the first one only a part comes out */
    CHECK(tone(whole + 2000, 4000, 440, RATE) > 0.99 && tone(whole + 2000, 4000, 880, RATE) < 0.01);

    /* A file with a tag before the music, read in pieces: as a program does that gives the whole buffer again and does not ask what was used. */
    CHECK(acmStreamReset(stream, 0) == MMSYSERR_NOERROR);
    memcpy(file, "ID3\3\0\0\0\0\1\76", 10), memset(file + 10, 0xff, 60), memcpy(file + 200, tone_mp3, sizeof tone_mp3);
    DWORD done = 0;
    for (DWORD at = 0; at < sizeof file; at += PIECE) done += convert(stream, file + at, min((DWORD)PIECE, (DWORD)sizeof file - at), (BYTE *)parts + done, (DWORD)sizeof parts - done, ACM_STREAMCONVERTF_BLOCKALIGN, NULL);
    CHECK(done == all && !memcmp(whole, parts, all));
    CHECK(acmStreamClose(stream, 0) == MMSYSERR_NOERROR);
}

static int kinds;
static BOOL CALLBACK count(HACMDRIVERID id, DWORD_PTR instance, DWORD support)
{
    ACMDRIVERDETAILSA details = {.cbStruct = sizeof details};
    (void)support;
    CHECK(instance == 7 && acmDriverDetailsA(id, &details, 0) == MMSYSERR_NOERROR && details.szShortName[0] && details.szLongName[0]);
    ++kinds;
    return TRUE;
}

int main(void)
{
    DWORD drivers = 0;
    CHECK(acmMetrics(NULL, ACM_METRIC_COUNT_DRIVERS, &drivers) == MMSYSERR_NOERROR && acmDriverEnum(count, 7, 0) == MMSYSERR_NOERROR && kinds == (int)drivers);
    laws(WAVE_FORMAT_ALAW, 0x8b2538c5u); /* the 256 samples that ffmpeg gives for the bytes from 0 to 255 */
    laws(WAVE_FORMAT_MULAW, 0x6bd96ac5u);
    gsm();
    mp3();
    fprintf(stderr, failures ? "%d checks failed\n" : "every codec gives the right samples\n", failures);
    return failures != 0;
}
