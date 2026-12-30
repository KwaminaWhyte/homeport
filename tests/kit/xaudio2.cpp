/* XAudio2 without a device: each call of pass() is ten milliseconds, and what comes out is compared with numbers. The last part
 * lets the kit's own thread play into SDL's "disk" driver, which writes the samples to a file. */
#include <objbase.h>
#include <x3daudio.h>
#include <xapofx.h>
#include <xaudio2.h>
#include <xaudio2fx.h>
#include <msacm.h>
#include "../../kit/src/xaudio2/pump.h"

#include <SDL3/SDL.h>
#include <atomic>
#include <math.h>
#include <stdio.h>
#include <string>
#include <vector>

extern "C" const char kit_program_name[] = "xaudio2-test";
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)
#define NEAR(a, b) check_near(a, b, #a, __LINE__)
static void check_near(double got, double wanted, const char *what, int line)
{
    if (fabs(got - wanted) < 2e-5) return;
    fprintf(stderr, "%s:%d: %s is %g, not %g\n", __FILE__, line, what, got, wanted);
    ++failures;
}

/* What the callbacks said, one letter each: S and E a buffer's start and end, L a loop's end, X the stream's end. */
struct Log : IXAudio2VoiceCallback {
    std::string said;
    int passes = 0, ends = 0;
    UINT32 needed = 0;
    void (*at_start)(Log *) = nullptr, (*at_end)(Log *) = nullptr;
    IXAudio2SourceVoice *voice = nullptr;
    IXAudio2 *engine = nullptr;
    STDMETHODIMP_(void) OnVoiceProcessingPassStart(UINT32 bytes) override { ++passes, needed = bytes; }
    STDMETHODIMP_(void) OnVoiceProcessingPassEnd() override { ++ends; }
    STDMETHODIMP_(void) OnStreamEnd() override { said += 'X'; }
    STDMETHODIMP_(void) OnBufferStart(void *context) override
    {
        said += 'S', said += (char)('0' + (INT_PTR)context);
        if (at_start) at_start(this);
    }
    STDMETHODIMP_(void) OnBufferEnd(void *context) override
    {
        said += 'E', said += (char)('0' + (INT_PTR)context);
        if (at_end) at_end(this);
    }
    STDMETHODIMP_(void) OnLoopEnd(void *context) override { said += 'L', said += (char)('0' + (INT_PTR)context); }
    STDMETHODIMP_(void) OnVoiceError(void *, HRESULT) override { said += '!'; }
};

static IXAudio2 *engine;
static IXAudio2MasteringVoice *mastering;
static float mixed[4096];
static uint32_t pass() { return kit_xaudio2_pass(engine, mixed, sizeof mixed / sizeof *mixed); }

static WAVEFORMATEX pcm(WORD channels, DWORD rate, WORD bits, WORD tag = WAVE_FORMAT_PCM)
{
    const WORD block = (WORD)(channels * bits / 8);
    return {tag, channels, rate, rate * block, block, bits, 0};
}
static XAUDIO2_BUFFER buffer_of(const void *data, size_t bytes, int context = 0, UINT32 flags = 0)
{
    XAUDIO2_BUFFER b = {};
    b.Flags = flags, b.AudioBytes = (UINT32)bytes, b.pAudioData = (const BYTE *)data, b.pContext = (void *)(INT_PTR)context;
    return b;
}
template <class T, size_t N> static XAUDIO2_BUFFER whole(const T (&data)[N], int context = 0, UINT32 flags = 0) { return buffer_of(data, sizeof data, context, flags); }

static float steady[48000], ramp[48000]; /* half of full scale, and i / 48000 */

static void open_engine(UINT32 channels = 2, UINT32 rate = 48000)
{
    CHECK(XAudio2Create(&engine) == S_OK);
    CHECK(engine->CreateMasteringVoice(&mastering, channels, rate) == S_OK);
}
static void close_engine()
{
    mastering->DestroyVoice();
    CHECK(engine->Release() == 0);
}
static IXAudio2SourceVoice *source(WAVEFORMATEX format, IXAudio2VoiceCallback *callback = nullptr, UINT32 flags = 0, const XAUDIO2_VOICE_SENDS *sends = nullptr, const XAUDIO2_EFFECT_CHAIN *chain = nullptr)
{
    IXAudio2SourceVoice *voice = nullptr;
    CHECK(engine->CreateSourceVoice(&voice, &format, flags, 4, callback, sends, chain) == S_OK);
    return voice;
}

static void test_volumes()
{
    open_engine();
    IXAudio2SourceVoice *voice = source(pcm(1, 48000, 32, WAVE_FORMAT_IEEE_FLOAT));
    XAUDIO2_VOICE_DETAILS details;
    voice->GetVoiceDetails(&details);
    CHECK(details.InputChannels == 1 && details.InputSampleRate == 48000);
    XAUDIO2_BUFFER b = whole(steady);
    CHECK(voice->SubmitSourceBuffer(&b) == S_OK);
    CHECK(pass() == 960 && mixed[0] == 0); /* not started */
    CHECK(voice->Start() == S_OK);
    pass();
    NEAR(mixed[0], 0.5), NEAR(mixed[1], 0.5), NEAR(mixed[959], 0.5); /* mono goes to both at full scale */
    CHECK(voice->SetVolume(0.5f) == S_OK);
    float value = 0;
    voice->GetVolume(&value);
    CHECK(value == 0.5f);
    pass();
    CHECK(mixed[0] < 0.5f && mixed[0] > 0.49f); /* it glides, so that it does not click */
    NEAR(mixed[958], 0.25);
    pass();
    NEAR(mixed[0], 0.25);
    const float matrix[] = {1, -0.5f};
    CHECK(voice->SetOutputMatrix(nullptr, 1, 2, matrix) == S_OK);
    CHECK(voice->SetOutputMatrix(nullptr, 2, 2, matrix) == XAUDIO2_E_INVALID_CALL);
    const float twice = 2;
    CHECK(voice->SetChannelVolumes(1, &twice) == S_OK && voice->SetChannelVolumes(2, matrix) == XAUDIO2_E_INVALID_CALL);
    CHECK(mastering->SetVolume(0.5f) == S_OK);
    pass(), pass();
    NEAR(mixed[0], 0.25), NEAR(mixed[1], -0.125);
    float back[2] = {};
    voice->GetOutputMatrix(mastering, 1, 2, back);
    CHECK(back[0] == 1 && back[1] == -0.5f);
    voice->GetChannelVolumes(1, &value);
    CHECK(value == 2);
    mastering->SetVolume(100);
    pass(), pass();
    NEAR(mixed[0], 1), NEAR(mixed[1], -1); /* full scale is the most there is */
    XAUDIO2_VOICE_STATE state;
    voice->GetState(&state);
    CHECK(state.BuffersQueued == 1 && state.SamplesPlayed == 7 * 480);
    CHECK(voice->Stop() == S_OK);
    pass();
    CHECK(mixed[0] == 0 && mixed[959] == 0);
    voice->DestroyVoice();

    /* A stereo voice keeps its sides; a wave of 5.1 finds the speakers there are. */
    float two[960 * 2], six[480 * 6] = {};
    for (int i = 0; i < 960; ++i) two[i * 2] = 0.1f, two[i * 2 + 1] = 0.2f;
    for (int i = 0; i < 480; ++i) six[i * 6 + 2] = 0.4f;
    mastering->SetVolume(1);
    voice = source(pcm(2, 48000, 32, WAVE_FORMAT_IEEE_FLOAT)), b = whole(two);
    voice->SubmitSourceBuffer(&b), voice->Start(), pass(), pass();
    NEAR(mixed[958], 0.1), NEAR(mixed[959], 0.2);
    voice->DestroyVoice();
    voice = source(pcm(6, 48000, 32, WAVE_FORMAT_IEEE_FLOAT)), b = whole(six);
    voice->SubmitSourceBuffer(&b), voice->Start(), pass();
    NEAR(mixed[0], 0.2), NEAR(mixed[1], 0.2);
    voice->DestroyVoice();
    close_engine();
}

static void test_pitch()
{
    open_engine();
    IXAudio2SourceVoice *voice = source(pcm(1, 48000, 32, WAVE_FORMAT_IEEE_FLOAT));
    XAUDIO2_BUFFER b = whole(ramp);
    XAUDIO2_VOICE_STATE state;
    voice->SubmitSourceBuffer(&b), voice->Start(), pass();
    NEAR(mixed[2 * 100], 100 / 48000.0);
    voice->SetFrequencyRatio(2), pass();
    NEAR(mixed[0], 480 / 48000.0), NEAR(mixed[2 * 100], 680 / 48000.0);
    voice->SetFrequencyRatio(0.5f), pass();
    NEAR(mixed[0], 1440 / 48000.0), NEAR(mixed[2 * 101], 1490.5 / 48000);
    voice->GetState(&state);
    CHECK(state.SamplesPlayed >= 1680 && state.SamplesPlayed <= 1681);
    voice->SetFrequencyRatio(100); /* the highest it was made for is 4 */
    float ratio;
    voice->GetFrequencyRatio(&ratio);
    CHECK(ratio == 4);
    voice->DestroyVoice();

    /* Other rates: a sound at 44100 lasts as long as it should. */
    Log log;
    voice = source(pcm(1, 44100, 32, WAVE_FORMAT_IEEE_FLOAT), &log);
    b = buffer_of(ramp, 4410 * 4, 1, XAUDIO2_END_OF_STREAM);
    voice->SubmitSourceBuffer(&b), voice->Start();
    pass();
    NEAR(mixed[2 * 160], 147 / 48000.0), NEAR(mixed[2 * 80], 73.5 / 48000);
    for (int i = 0; i < 8; ++i) pass();
    voice->GetState(&state);
    CHECK(state.SamplesPlayed >= 9 * 441 && state.SamplesPlayed <= 9 * 441 + 1 && log.said == "S1");
    pass();
    CHECK(log.said == "S1E1X" && log.passes == 10 && log.ends == 10);
    voice->GetState(&state);
    CHECK(state.SamplesPlayed == 0 && state.BuffersQueued == 0 && !state.pCurrentBufferContext); /* counted anew after the end of a stream */
    CHECK(voice->SetSourceSampleRate(24000) == S_OK);
    voice->SubmitSourceBuffer(&b);
    CHECK(voice->SetSourceSampleRate(48000) == XAUDIO2_E_INVALID_CALL); /* something is queued */
    pass(), pass();
    NEAR(mixed[2 * 2], 241 / 48000.0);
    voice->DestroyVoice();
    voice = source(pcm(1, 48000, 16), nullptr, XAUDIO2_VOICE_NOPITCH);
    CHECK(voice->SetFrequencyRatio(2) == XAUDIO2_E_INVALID_CALL);
    voice->DestroyVoice();
    close_engine();
}

static void test_queue()
{
    open_engine();
    Log log;
    IXAudio2SourceVoice *voice = source(pcm(1, 48000, 32, WAVE_FORMAT_IEEE_FLOAT), &log);
    XAUDIO2_VOICE_STATE state;
    /* Loops: 100 to 200, and in it 150 to 180 twice more. */
    XAUDIO2_BUFFER b = buffer_of(ramp, sizeof ramp, 1);
    b.PlayBegin = 100, b.PlayLength = 100, b.LoopBegin = 150, b.LoopLength = 30, b.LoopCount = 2;
    CHECK(voice->SubmitSourceBuffer(&b) == S_OK);
    XAUDIO2_BUFFER next = buffer_of(steady, 480 * 4, 2, XAUDIO2_END_OF_STREAM);
    CHECK(voice->SubmitSourceBuffer(&next) == S_OK);
    voice->GetState(&state);
    CHECK(state.BuffersQueued == 2 && state.pCurrentBufferContext == (void *)1);
    voice->Start(), pass();
    CHECK(log.said == "S1L1L1E1S2" && log.needed == 0);
    NEAR(mixed[0], 100 / 48000.0), NEAR(mixed[2 * 79], 179 / 48000.0), NEAR(mixed[2 * 80], 150 / 48000.0), NEAR(mixed[2 * 110], 150 / 48000.0), NEAR(mixed[2 * 159], 199 / 48000.0);
    NEAR(mixed[2 * 160], 0.5);
    voice->GetState(&state);
    CHECK(state.BuffersQueued == 1 && state.SamplesPlayed == 480 && state.pCurrentBufferContext == (void *)2);
    log.said.clear(), pass();
    CHECK(log.said == "E2X" && log.needed == 320 * 4);
    NEAR(mixed[2 * 159], 0.5), NEAR(mixed[2 * 160], 0);
    pass();
    CHECK(log.said == "E2X" && log.needed == 480 * 4 && log.passes == 3); /* it stays started, with nothing to play */

    /* An endless loop ends with ExitLoop, at the end of the region. */
    log.said.clear();
    b = buffer_of(ramp, 960 * 4, 3), b.LoopCount = XAUDIO2_LOOP_INFINITE, b.LoopLength = 300;
    voice->SubmitSourceBuffer(&b), pass(), pass();
    CHECK(log.said == "S3L3L3L3");
    voice->ExitLoop(), pass();
    CHECK(log.said == "S3L3L3L3");
    NEAR(mixed[2 * 479], (60 + 479) / 48000.0);
    pass();
    CHECK(log.said == "S3L3L3L3E3");

    /* Flushed buffers end without a start; the one that plays stays. */
    log.said.clear();
    b = buffer_of(steady, 960 * 4, 1);
    next = buffer_of(steady, 480 * 4, 2);
    voice->SubmitSourceBuffer(&b), voice->SubmitSourceBuffer(&next), pass();
    CHECK(voice->FlushSourceBuffers() == S_OK);
    voice->GetState(&state);
    CHECK(state.BuffersQueued == 2); /* the program has not been told yet */
    pass();
    CHECK(log.said == "S1E2E1");
    /* Stopped, everything goes, and the count begins again with new data. */
    log.said.clear();
    voice->SubmitSourceBuffer(&b), voice->SubmitSourceBuffer(&next), pass(), voice->Stop(), voice->FlushSourceBuffers(), pass();
    voice->GetState(&state);
    CHECK(log.said == "S1E1E2" && !state.BuffersQueued && state.SamplesPlayed);
    CHECK(voice->SubmitSourceBuffer(&next) == S_OK);
    voice->GetState(&state);
    CHECK(state.SamplesPlayed == 0);
    /* Discontinuity marks the last buffer as the end of the stream. */
    log.said.clear();
    CHECK(voice->Discontinuity() == S_OK);
    voice->Start(), pass();
    CHECK(log.said == "S2E2X");

    /* What cannot be. */
    b = whole(steady), b.PlayBegin = 47999, b.PlayLength = 2;
    CHECK(voice->SubmitSourceBuffer(&b) == XAUDIO2_E_INVALID_CALL);
    b = whole(steady), b.LoopBegin = 48000, b.LoopCount = 1;
    CHECK(voice->SubmitSourceBuffer(&b) == XAUDIO2_E_INVALID_CALL);
    voice->Stop();
    for (int i = 0; i < XAUDIO2_MAX_QUEUED_BUFFERS; ++i) CHECK(voice->SubmitSourceBuffer(&next) == S_OK);
    CHECK(voice->SubmitSourceBuffer(&next) == XAUDIO2_E_INVALID_CALL);
    voice->DestroyVoice();

    /* From a callback: the next buffer without a gap, a volume for what starts, a Stop that waits, and calls that are refused. */
    Log stream;
    stream.voice = voice = source(pcm(1, 48000, 32, WAVE_FORMAT_IEEE_FLOAT), &stream);
    stream.engine = engine;
    stream.at_end = [](Log *l) {
        XAUDIO2_BUFFER more = buffer_of(ramp, 100 * 4, 2);
        if (l->said.size() < 12) l->voice->SubmitSourceBuffer(&more);
        else l->voice->Stop();
    };
    stream.at_start = [](Log *l) {
        l->voice->SetVolume(0.5f);
        IXAudio2SourceVoice *no = nullptr;
        const WAVEFORMATEX f = pcm(1, 48000, 16);
        CHECK(l->engine->CreateSourceVoice(&no, &f) == XAUDIO2_E_INVALID_CALL && !no);
        CHECK(l->voice->SetOutputVoices(nullptr) == XAUDIO2_E_INVALID_CALL && l->voice->SetEffectChain(nullptr) == XAUDIO2_E_INVALID_CALL);
    };
    b = buffer_of(ramp, 100 * 4, 1);
    voice->SubmitSourceBuffer(&b), voice->Start(), pass();
    CHECK(stream.said == "S1E1S2E2S2E2" && stream.ends == 1);
    NEAR(mixed[2 * 150], 25 / 48000.0), NEAR(mixed[2 * 300], 0);
    voice->SubmitSourceBuffer(&b), pass();
    CHECK(stream.passes == 1); /* stopped */
    stream.at_start = [](Log *l) { l->voice->DestroyVoice(); };
    voice->Start(), pass(), pass();
    CHECK(stream.said == "S1E1S2E2S2E2S1");
    close_engine(); /* only possible when that voice is gone */
}

static void test_graph()
{
    open_engine();
    /* source -> submix at 24000 -> submix at 48000 -> mastering */
    IXAudio2SubmixVoice *first = nullptr, *second = nullptr, *none = nullptr;
    CHECK(engine->CreateSubmixVoice(&second, 1, 48000, 0, 5) == S_OK);
    XAUDIO2_SEND_DESCRIPTOR to_second = {0, second}, to_first[2] = {};
    XAUDIO2_VOICE_SENDS sends = {1, &to_second};
    CHECK(engine->CreateSubmixVoice(&first, 1, 24000, 0, 1, &sends) == S_OK);
    CHECK(engine->CreateSubmixVoice(&none, 1, 24000, 0, 5, &sends) == XAUDIO2_E_INVALID_CALL && !none); /* not to one of the same stage */
    CHECK(engine->CreateSubmixVoice(&none, 1, 44150) == XAUDIO2_E_INVALID_CALL);
    to_first[0].pOutputVoice = first;
    sends = {1, to_first};
    IXAudio2SourceVoice *voice = source(pcm(1, 24000, 32, WAVE_FORMAT_IEEE_FLOAT), nullptr, 0, &sends);
    XAUDIO2_BUFFER b = whole(steady);
    voice->SubmitSourceBuffer(&b), voice->Start();
    first->SetVolume(0.5f), second->SetVolume(0.5f);
    pass(), pass(), pass();
    NEAR(mixed[958], 0.125), NEAR(mixed[959], 0.125);
    first->DestroyVoice(); /* refused: the source sends to it */
    pass();
    NEAR(mixed[958], 0.125);
    /* Straight to the mastering voice and to a submix voice, each with its own levels. */
    to_first[0].pOutputVoice = second, to_first[1].pOutputVoice = mastering, sends.SendCount = 2;
    CHECK(voice->SetOutputVoices(&sends) == S_OK);
    const float left[] = {1, 0}, half = 0.5f;
    CHECK(voice->SetOutputMatrix(nullptr, 1, 2, left) == XAUDIO2_E_INVALID_CALL); /* which one? */
    CHECK(voice->SetOutputMatrix(mastering, 1, 2, left) == S_OK && voice->SetOutputMatrix(second, 1, 1, &half) == S_OK);
    pass(), pass();
    NEAR(mixed[958], 0.5 + 0.125), NEAR(mixed[959], 0.125);
    to_first[0].pOutputVoice = first; /* one at 24000, one at 48000 */
    CHECK(voice->SetOutputVoices(&sends) == XAUDIO2_E_INVALID_CALL);
    sends.SendCount = 0;
    CHECK(voice->SetOutputVoices(&sends) == S_OK);
    pass(), pass();
    NEAR(mixed[958], 0);
    CHECK(voice->SetOutputVoices(nullptr) == S_OK);
    pass();
    NEAR(mixed[958], 0.5);

    /* Sets of operations happen together, when they are committed. */
    voice->SetVolume(0.5f, 1), voice->SetFrequencyRatio(2, 1), voice->SetVolume(0.75f, 2);
    pass();
    NEAR(mixed[958], 0.5);
    float value;
    voice->GetFrequencyRatio(&value);
    CHECK(value == 1);
    CHECK(engine->CommitChanges(1) == S_OK);
    voice->GetFrequencyRatio(&value);
    CHECK(value == 2);
    pass(), pass();
    NEAR(mixed[958], 0.25);
    CHECK(engine->CommitChanges(XAUDIO2_COMMIT_ALL) == S_OK);
    pass(), pass();
    NEAR(mixed[958], 0.375);
    voice->SetVolume(1, 3);
    engine->StopEngine(); /* commits what waits */
    CHECK(pass() == 0);
    CHECK(engine->StartEngine() == S_OK);
    pass(), pass();
    NEAR(mixed[958], 0.5);

    XAUDIO2_PERFORMANCE_DATA about;
    engine->GetPerformanceData(&about);
    CHECK(about.TotalSourceVoiceCount == 1 && about.ActiveSourceVoiceCount == 1 && about.ActiveSubmixVoiceCount == 2 && about.AudioCyclesSinceLastQuery);
    voice->DestroyVoice(), first->DestroyVoice(), second->DestroyVoice();
    engine->GetPerformanceData(&about);
    CHECK(about.TotalSourceVoiceCount == 0 && about.ActiveSubmixVoiceCount == 0);

    IXAudio2MasteringVoice *another = nullptr;
    CHECK(engine->CreateMasteringVoice(&another) == XAUDIO2_E_INVALID_CALL && !another);
    DWORD mask = 0;
    CHECK(mastering->GetChannelMask(&mask) == S_OK && mask == SPEAKER_STEREO);
    close_engine();
}

static void test_filters()
{
    open_engine(1);
    IXAudio2SourceVoice *voice = source(pcm(1, 48000, 32, WAVE_FORMAT_IEEE_FLOAT), nullptr, XAUDIO2_VOICE_USEFILTER);
    static float tick[4800] = {1};
    static const XAUDIO2_FILTER_TYPE types[] = {LowPassFilter, BandPassFilter, HighPassFilter, NotchFilter};
    for (XAUDIO2_FILTER_TYPE type : types) {
        const XAUDIO2_FILTER_PARAMETERS set = {type, 0.3f, 0.7f};
        XAUDIO2_FILTER_PARAMETERS back;
        CHECK(voice->SetFilterParameters(&set) == S_OK);
        voice->GetFilterParameters(&back);
        CHECK(back.Type == type && back.Frequency == 0.3f);
        XAUDIO2_BUFFER b = whole(tick);
        voice->SubmitSourceBuffer(&b), voice->Start(), pass();
        double low = 0, band = 0; /* the formula of the documentation */
        for (int i = 0; i < 480; ++i) {
            const double x = i ? 0 : 1, next_low = low + 0.3f * band, high = x - next_low - 0.7f * band;
            low = next_low, band += 0.3f * high;
            const double wanted = type == LowPassFilter ? low : type == BandPassFilter ? band : type == HighPassFilter ? high : low + high;
            if (i % 37 == 0 || i < 4) NEAR(mixed[i], wanted);
        }
        for (int i = 0; i < 10; ++i) pass(); /* until it is quiet */
    }
    voice->DestroyVoice();
    const XAUDIO2_FILTER_PARAMETERS set = {LowPassOnePoleFilter, 0.25f, 1};
    voice = source(pcm(1, 48000, 32, WAVE_FORMAT_IEEE_FLOAT));
    CHECK(voice->SetFilterParameters(&set) == XAUDIO2_E_INVALID_CALL); /* made without one */
    XAUDIO2_SEND_DESCRIPTOR to = {XAUDIO2_SEND_USEFILTER, mastering};
    const XAUDIO2_VOICE_SENDS sends = {1, &to};
    CHECK(voice->SetOutputVoices(&sends) == S_OK && voice->SetOutputFilterParameters(mastering, &set) == S_OK);
    XAUDIO2_BUFFER b = whole(tick);
    voice->SubmitSourceBuffer(&b), voice->Start(), pass();
    NEAR(mixed[0], 0.25), NEAR(mixed[1], 0.1875);
    voice->DestroyVoice();
    close_engine();
}

/* Two channels of a wave as IMA ADPCM, four samples of one side after four of the other. The numbers come from the codec. */
static void test_formats()
{
    open_engine(1);
    static const BYTE bytes[] = {0, 128, 192, 255};
    static const int16_t shorts[] = {-32768, 0, 16384, 8192};
    static const BYTE threes[] = {0, 0, 0x80, 0, 0, 0, 0, 0, 0x40, 0, 0, 0x20};
    static const int32_t longs[] = {INT32_MIN, 0, 1 << 30, 1 << 29};
    const struct { const void *data; size_t bytes; WORD bits; } kinds[] = {{bytes, sizeof bytes, 8}, {shorts, sizeof shorts, 16}, {threes, sizeof threes, 24}, {longs, sizeof longs, 32}};
    for (const auto &kind : kinds) {
        for (int extensible = 0; extensible < 2; ++extensible) {
            WAVEFORMATEXTENSIBLE format = {};
            format.Format = pcm(1, 48000, kind.bits);
            if (extensible) format.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE, format.Format.cbSize = 22, format.Samples.wValidBitsPerSample = kind.bits, format.SubFormat = KSDATAFORMAT_SUBTYPE_PCM;
            IXAudio2SourceVoice *voice = nullptr;
            CHECK(engine->CreateSourceVoice(&voice, &format.Format) == S_OK);
            XAUDIO2_BUFFER b = buffer_of(kind.data, kind.bytes);
            voice->SubmitSourceBuffer(&b), voice->Start(), pass();
            NEAR(mixed[0], -1), NEAR(mixed[1], 0), NEAR(mixed[2], 0.5), NEAR(mixed[3], kind.bits == 8 ? 127 / 128.0 : 0.25), NEAR(mixed[4], 0);
            voice->DestroyVoice();
        }
    }
    struct { WAVEFORMATEX f; WORD samples; } ima = {{WAVE_FORMAT_IMA_ADPCM, 1, 48000, 24000, 256, 4, 2}, 505};
    static BYTE blocks[3 * 256];
    for (size_t i = 0; i < sizeof blocks; ++i) blocks[i] = i % 256 < 4 ? 0 : (BYTE)(i * 37); /* a header of zeros */
    WAVEFORMATEX plain = pcm(1, 48000, 16);
    static int16_t expected[3 * 505];
    HACMSTREAM stream = nullptr;
    CHECK(!acmStreamOpen(&stream, nullptr, &ima.f, &plain, nullptr, 0, 0, 0));
    ACMSTREAMHEADER header = {};
    header.cbStruct = sizeof header, header.pbSrc = blocks, header.cbSrcLength = sizeof blocks, header.pbDst = (BYTE *)expected, header.cbDstLength = sizeof expected;
    CHECK(!acmStreamPrepareHeader(stream, &header, 0) && !acmStreamConvert(stream, &header, 0) && header.cbDstLengthUsed == sizeof expected);
    acmStreamUnprepareHeader(stream, &header, 0), acmStreamClose(stream, 0);
    Log log;
    IXAudio2SourceVoice *voice = nullptr;
    CHECK(engine->CreateSourceVoice(&voice, &ima.f, 0, 2, &log) == S_OK);
    XAUDIO2_BUFFER b = whole(blocks, 1, XAUDIO2_END_OF_STREAM);
    CHECK(voice->SubmitSourceBuffer(&b) == S_OK);
    voice->Start();
    for (int i = 0, wrong = 0; i < 4; ++i) {
        pass();
        for (int n = 0; n < 480 && i * 480 + n < 3 * 505; ++n) wrong += fabs(mixed[n] - expected[i * 480 + n] / 32768.0) > 1e-6;
        CHECK(!wrong);
    }
    CHECK(log.said == "S1E1X");
    b = whole(blocks), b.PlayBegin = 505, b.PlayLength = 505;
    voice->SubmitSourceBuffer(&b), pass();
    NEAR(mixed[7], expected[512] / 32768.0);
    voice->DestroyVoice();
    /* No decoder: refused, and said why. */
    WAVEFORMATEX wma = {0x161, 2, 44100, 12000, 2230, 16, 0};
    CHECK(engine->CreateSourceVoice(&voice, &wma) == XAUDIO2_E_INVALID_CALL && !voice);
    close_engine();
}

/* An effect of the program's own: a volume. */
struct Halver : IXAPO, IXAPOParameters {
    int references = 1, locks = 0;
    float by = 0.5f;
    UINT32 frames = 0;
    STDMETHODIMP QueryInterface(REFIID iid, void **out) override
    {
        *out = nullptr;
        if (iid == IID_IUnknown || iid == IID_IXAPO) *out = static_cast<IXAPO *>(this);
        if (iid == IID_IXAPOParameters) *out = static_cast<IXAPOParameters *>(this);
        return *out ? ++references, S_OK : E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return (ULONG)++references; }
    STDMETHODIMP_(ULONG) Release() override { return (ULONG)--references; }
    STDMETHODIMP GetRegistrationProperties(XAPO_REGISTRATION_PROPERTIES **out) override
    {
        *out = (XAPO_REGISTRATION_PROPERTIES *)CoTaskMemAlloc(sizeof **out);
        **out = {};
        (*out)->Flags = XAPO_FLAG_INPLACE_SUPPORTED;
        return S_OK;
    }
    STDMETHODIMP IsInputFormatSupported(const WAVEFORMATEX *, const WAVEFORMATEX *, WAVEFORMATEX **) override { return S_OK; }
    STDMETHODIMP IsOutputFormatSupported(const WAVEFORMATEX *, const WAVEFORMATEX *, WAVEFORMATEX **) override { return S_OK; }
    STDMETHODIMP Initialize(const void *, UINT32) override { return S_OK; }
    STDMETHODIMP_(void) Reset() override {}
    STDMETHODIMP LockForProcess(UINT32, const XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS *in, UINT32, const XAPO_LOCKFORPROCESS_BUFFER_PARAMETERS *) override { return ++locks, frames = in->MaxFrameCount, S_OK; }
    STDMETHODIMP_(void) UnlockForProcess() override { --locks; }
    STDMETHODIMP_(void) Process(UINT32, const XAPO_PROCESS_BUFFER_PARAMETERS *in, UINT32, XAPO_PROCESS_BUFFER_PARAMETERS *out, BOOL enabled) override
    {
        for (UINT32 i = 0; i < in->ValidFrameCount; ++i) ((float *)out->pBuffer)[i] = ((const float *)in->pBuffer)[i] * (enabled ? by : 1);
        out->BufferFlags = in->BufferFlags;
    }
    STDMETHODIMP_(UINT32) CalcInputFrames(UINT32 n) override { return n; }
    STDMETHODIMP_(UINT32) CalcOutputFrames(UINT32 n) override { return n; }
    STDMETHODIMP_(void) SetParameters(const void *data, UINT32) override { by = *(const float *)data; }
    STDMETHODIMP_(void) GetParameters(void *data, UINT32) override { *(float *)data = by; }
};

static void test_effects()
{
    open_engine(1);
    Halver own;
    IUnknown *meter = nullptr, *echo = nullptr, *equal = nullptr, *limiter = nullptr, *reverb = nullptr, *room = nullptr;
    CHECK(CreateAudioVolumeMeter(&meter) == S_OK && CreateAudioReverb(&reverb) == S_OK);
    const FXECHO_INITDATA longest = {20};
    CHECK(CreateFX(CLSID_FXEcho, &echo, &longest, sizeof longest) == S_OK && CreateFX(CLSID_FXEQ, &equal) == S_OK && CreateFX(CLSID_FXMasteringLimiter, &limiter) == S_OK && CreateFX(CLSID_FXReverb, &room) == S_OK);
    CHECK(CreateFX(IID_IUnknown, &room) == REGDB_E_CLASSNOTREG && !room);
    CHECK(CreateFX(CLSID_FXReverb_7, &room, (const void *)1, 99) == S_OK); /* an old program's third and fourth are not there */
    XAUDIO2_EFFECT_DESCRIPTOR one = {static_cast<IXAPO *>(&own), TRUE, 1};
    XAUDIO2_EFFECT_CHAIN chain = {1, &one};
    IXAudio2SourceVoice *voice = source(pcm(1, 48000, 32, WAVE_FORMAT_IEEE_FLOAT), nullptr, 0, nullptr, &chain);
    CHECK(own.locks == 1 && own.frames == 480 && own.references > 1);
    XAUDIO2_BUFFER b = whole(steady);
    voice->SubmitSourceBuffer(&b), voice->Start(), pass();
    NEAR(mixed[100], 0.25);
    float by = 0.1f;
    CHECK(voice->SetEffectParameters(0, &by, sizeof by) == S_OK);
    pass();
    NEAR(mixed[100], 0.05);
    CHECK(voice->GetEffectParameters(0, &by, sizeof by) == S_OK && by == 0.1f);
    voice->DisableEffect(0), pass();
    NEAR(mixed[100], 0.5);
    BOOL on = TRUE;
    voice->GetEffectState(0, &on);
    CHECK(!on);
    CHECK(voice->EnableEffect(1) == XAUDIO2_E_INVALID_CALL);
    one.OutputChannels = 2;
    CHECK(voice->SetEffectChain(&chain) == XAUDIO2_E_INVALID_CALL);
    CHECK(voice->SetEffectChain(nullptr) == S_OK && own.locks == 0 && own.references == 1);

    /* The meter, on the mastering voice. */
    one = {meter, TRUE, 1};
    CHECK(mastering->SetEffectChain(&chain) == S_OK);
    pass();
    float peak = 0, mean = 0;
    XAUDIO2FX_VOLUMEMETER_LEVELS levels = {&peak, &mean, 1};
    CHECK(mastering->GetEffectParameters(0, &levels, sizeof levels) == S_OK);
    NEAR(peak, 0.5), NEAR(mean, 0.5);
    mastering->SetEffectChain(nullptr);

    /* An echo after 5 milliseconds: 240 samples later, half as loud, and again with the feedback. */
    voice->Stop(), voice->FlushSourceBuffers(), pass();
    static float tick[4800] = {1};
    one = {echo, TRUE, 1};
    CHECK(voice->SetEffectChain(&chain) == S_OK);
    FXECHO_PARAMETERS e = {0.5f, 0.5f, 5}, too_long = {0.5f, 0.5f, 25};
    voice->SetEffectParameters(0, &e, sizeof e), voice->SetEffectParameters(0, &too_long, sizeof too_long, 7), engine->CommitChanges(7);
    b = whole(tick), voice->SubmitSourceBuffer(&b), voice->SetEffectParameters(0, &e, sizeof e), voice->Start(), pass();
    NEAR(mixed[0], 0.5), NEAR(mixed[240], 0.5), NEAR(mixed[239], 0);
    pass();
    NEAR(mixed[0], 0.25), NEAR(mixed[240], 0.125);
    /* Its tail goes on after the voice stops, if wanted. */
    voice->Stop(XAUDIO2_PLAY_TAILS), pass();
    NEAR(mixed[0], 0.0625);
    voice->Stop(), pass();
    NEAR(mixed[240], 0);

    /* An equalizer that changes nothing, then one that lowers everything around it. */
    voice->FlushSourceBuffers(), pass();
    static float tone[48000];
    for (int i = 0; i < 48000; ++i) tone[i] = 0.5f * sinf(2 * X3DAUDIO_PI * 2000 * (float)i / 48000);
    one = {equal, TRUE, 1};
    CHECK(voice->SetEffectChain(&chain) == S_OK);
    b = whole(tone), voice->SubmitSourceBuffer(&b), voice->Start(), pass();
    NEAR(mixed[30], tone[30]);
    FXEQ_PARAMETERS q;
    CHECK(voice->GetEffectParameters(0, &q, sizeof q) == S_OK && q.FrequencyCenter2 == 2000);
    q.Gain2 = 0.25f;
    voice->SetEffectParameters(0, &q, sizeof q);
    for (int i = 0; i < 10; ++i) pass();
    float loudest = 0;
    for (int i = 0; i < 480; ++i) loudest = fmaxf(loudest, fabsf(mixed[i]));
    CHECK(fabsf(loudest - 0.125f) < 0.002f);

    /* The limiter keeps the mastering voice below full scale without cutting the wave. */
    one = {limiter, TRUE, 1};
    CHECK(voice->SetEffectChain(nullptr) == S_OK && mastering->SetEffectChain(&chain) == S_OK);
    voice->SetVolume(4), pass(), pass();
    loudest = 0;
    int full = 0;
    for (int i = 0; i < 480; ++i) loudest = fmaxf(loudest, fabsf(mixed[i])), full += fabsf(mixed[i]) >= 0.9999f;
    CHECK(loudest <= 1.0001f && loudest > 0.9f && full < 120);
    mastering->SetEffectChain(nullptr), voice->SetVolume(1);

    /* Both reverbs go on after the sound, get quieter, and end. */
    IUnknown *rooms[] = {reverb, room};
    for (IUnknown *effect : rooms) {
        voice->Stop(), voice->FlushSourceBuffers(), pass();
        one = {effect, TRUE, 1};
        CHECK(voice->SetEffectChain(&chain) == S_OK);
        b = buffer_of(tone, 4800 * 4), voice->SubmitSourceBuffer(&b), voice->Start();
        float parts[3] = {};
        for (int i = 0; i < 300; ++i) {
            pass();
            const int part = i < 20 ? 0 : i >= 50 && i < 60 ? 1 : i >= 260 ? 2 : -1;
            for (int n = 0; n < 480 && part >= 0; ++n) parts[part] = fmaxf(parts[part], fabsf(mixed[n]));
        }
        CHECK(parts[0] > 0.05f && parts[0] < 1 && parts[1] > 0.001f && parts[1] < parts[0] / 4 && parts[2] < 0.001f);
    }
    voice->SetEffectChain(nullptr);
    one = {reverb, TRUE, 1};
    voice->SetEffectChain(&chain);
    XAUDIO2FX_REVERB_PARAMETERS_7 old = {};
    XAUDIO2FX_REVERB_PARAMETERS_9 now = {};
    CHECK(voice->GetEffectParameters(0, &old, sizeof old) == S_OK && voice->GetEffectParameters(0, &now, sizeof now) == S_OK);
    CHECK(sizeof old == 52 && sizeof now == 57 && old.RoomSize == 100 && now.RoomSize == 100 && old.PositionLeft == 6 && now.SideDelay == 5 && old.HighEQCutoff == 4);
    voice->DestroyVoice();
    for (IUnknown *effect : {meter, echo, equal, limiter, reverb, room}) CHECK(effect->Release() == 0);
    close_engine();
}

/* Each version of the SDK: its numbers, and the places of its methods, called by place as a program built with that SDK does. */
static void test_versions()
{
    static const GUID classes[][2] = {
        {{0xfac23f48, 0x31f5, 0x45a8, {0xb4, 0x9b, 0x52, 0x25, 0xd6, 0x14, 0x01, 0xaa}}, {0xfac23f48, 0x31f5, 0x45a8, {0xb4, 0x9b, 0x52, 0x25, 0xd6, 0x14, 0x01, 0xdb}}},
        {{0xe21a7345, 0xeb21, 0x468e, {0xbe, 0x50, 0x80, 0x4d, 0xb9, 0x7c, 0xf7, 0x08}}, {0xf7a76c21, 0x53d4, 0x46bb, {0xac, 0x53, 0x8b, 0x45, 0x9c, 0xae, 0x46, 0xbd}}},
        {{0xb802058a, 0x464a, 0x42db, {0xbc, 0x10, 0xb6, 0x50, 0xd6, 0xf2, 0x58, 0x6a}}, {0x97dfb7e7, 0x5161, 0x4015, {0x87, 0xa9, 0xc7, 0x9e, 0x6a, 0x19, 0x52, 0xcc}}},
        {{0x4c5e637a, 0x16c7, 0x4de3, {0x9c, 0x46, 0x5e, 0xd2, 0x21, 0x81, 0x96, 0x2d}}, {0xef0aa05d, 0x8075, 0x4e5d, {0xbe, 0xad, 0x45, 0xbe, 0x0c, 0x3c, 0xcb, 0xb3}}},
        {{0x03219e78, 0x5bc3, 0x44d1, {0xb9, 0x2e, 0xf6, 0x3d, 0x89, 0xcc, 0x65, 0x26}}, {0x4256535c, 0x1ea4, 0x4d4b, {0x8a, 0xd5, 0xf9, 0xdb, 0x76, 0x2e, 0xca, 0x9e}}},
        {{0x4c9b6dde, 0x6809, 0x46e6, {0xa2, 0x78, 0x9b, 0x6a, 0x97, 0x58, 0x86, 0x70}}, {0x715bdd1a, 0xaa82, 0x436b, {0xb0, 0xfa, 0x6a, 0xce, 0xa3, 0x9b, 0xd0, 0xa1}}},
        {{0x3eda9b49, 0x2085, 0x498b, {0x9b, 0xb2, 0x39, 0xa6, 0x77, 0x84, 0x93, 0xde}}, {0x47199894, 0x7cc2, 0x444d, {0x98, 0x73, 0xce, 0xd2, 0x56, 0x2c, 0xc6, 0x0e}}},
        {{0x5a508685, 0xa254, 0x4fba, {0x9b, 0x82, 0x9a, 0x24, 0xb0, 0x03, 0x06, 0xaf}}, {0xdb05ea35, 0x0329, 0x4d4b, {0xa5, 0x3a, 0x6d, 0xea, 0xd0, 0x3d, 0x38, 0x52}}},
    };
#define AT(object, place, result, ...) ((result (*)(void *, ##__VA_ARGS__))(*(void ***)(object))[place])
    for (int version = 0; version < 8; ++version) {
        for (int debug = 0; debug < 2; ++debug) {
            void *x = nullptr, *master = nullptr, *submix = nullptr, *voice = nullptr;
            CHECK(CoCreateInstance(classes[version][debug], nullptr, CLSCTX_INPROC_SERVER, IID_IXAudio2_7, &x) == S_OK);
            if (!x) continue;
            const WAVEFORMATEX format = pcm(1, 48000, 32, WAVE_FORMAT_IEEE_FLOAT);
            UINT32 count = 0;
            XAUDIO2_DEVICE_DETAILS device;
            CHECK(AT(x, 10, HRESULT, void **, UINT32, UINT32, UINT32, UINT32, const void *)(x, &master, 2, 48000, 0, 0, nullptr) == XAUDIO2_E_INVALID_CALL); /* before Initialize */
            CHECK(AT(x, 5, HRESULT, UINT32, UINT32)(x, 0, 1) == S_OK);
            CHECK(AT(x, 3, HRESULT, UINT32 *)(x, &count) == S_OK && count == 1);
            CHECK(AT(x, 4, HRESULT, UINT32, void *)(x, 0, &device) == S_OK && device.OutputFormat.Format.nChannels == 2 && device.OutputFormat.dwChannelMask == 3 && device.Role == GlobalDefaultDevice);
            CHECK(AT(x, 10, HRESULT, void **, UINT32, UINT32, UINT32, UINT32, const void *)(x, &master, 2, 48000, 0, 0, nullptr) == S_OK);
            CHECK(AT(x, 9, HRESULT, void **, UINT32, UINT32, UINT32, UINT32, const void *, const void *)(x, &submix, 1, 48000, 0, 0, nullptr, nullptr) == S_OK);
            XAUDIO2_VOICE_SENDS_3 old = {1, (IXAudio2Voice_3 **)&submix};
            XAUDIO2_SEND_DESCRIPTOR_7 to = {0, (IXAudio2Voice_7 *)submix};
            XAUDIO2_VOICE_SENDS_7 newer = {1, &to};
            const void *sends = version < 4 ? (const void *)&old : &newer;
            CHECK(AT(x, 8, HRESULT, void **, const void *, UINT32, float, void *, const void *, const void *)(x, &voice, &format, 0, 2, nullptr, sends, nullptr) == S_OK);
            const int more = version < 4 ? 0 : 2; /* SetOutputFilterParameters and its Get came with 2.4 */
            XAUDIO2_BUFFER b = whole(steady);
            XAUDIO2_VOICE_STATE state = {};
            XAUDIO2_VOICE_DETAILS_7 details = {};
            AT(voice, 0, void, void *)(voice, &details);
            CHECK(details.InputChannels == 1 && details.InputSampleRate == 48000);
            CHECK(AT(voice, 10 + more, HRESULT, float, UINT32)(voice, 0.5f, 0) == S_OK); /* SetVolume */
            CHECK(AT(voice, 19 + more, HRESULT, const void *, const void *)(voice, &b, nullptr) == S_OK); /* SubmitSourceBuffer */
            CHECK(AT(voice, 17 + more, HRESULT, UINT32, UINT32)(voice, 0, 0) == S_OK); /* Start */
            CHECK(AT(voice, 24 + more, HRESULT, float, UINT32)(voice, 2, 0) == S_OK); /* SetFrequencyRatio */
            CHECK(kit_xaudio2_pass((IUnknown *)x, mixed, 960) == 960);
            NEAR(mixed[500], 0.25);
            AT(voice, 23 + more, void, void *)(voice, &state); /* GetState */
            CHECK(state.SamplesPlayed == 960 && state.BuffersQueued == 1);
            BYTE data[80];
            memset(data, 0x55, sizeof data);
            AT(x, 14, void, void *)(x, data); /* GetPerformanceData */
            CHECK(data[version < 3 ? 60 : 64] == 0x55 && data[version < 3 ? 59 : 63] == 0);
            for (void *one : {voice, submix, master}) AT(one, 16 + more, void)(one); /* DestroyVoice */
            CHECK(AT(x, 2, ULONG)(x) == 0);
        }
    }
    IXAudio2Extension *extension = nullptr;
    open_engine();
    CHECK(engine->QueryInterface(IID_IXAudio2Extension, (void **)&extension) == S_OK);
    UINT32 above = 0, below = 0;
    extension->GetProcessingQuantum(&above, &below);
    CHECK(above * 100 == below && extension->Release() == 1);
    close_engine();
    CHECK(sizeof(XAUDIO2_BUFFER) == 44 && sizeof(XAUDIO2_VOICE_STATE) == 20 && sizeof(XAUDIO2_DEVICE_DETAILS) == 1068 && sizeof(XAUDIO2_SEND_DESCRIPTOR) == 12 && sizeof(XAPO_REGISTRATION_PROPERTIES) == 1068);
}

static void test_x3daudio()
{
    X3DAUDIO_HANDLE stereo, around;
    CHECK(X3DAudioInitialize(SPEAKER_STEREO, 340, stereo) == S_OK && X3DAudioInitialize(SPEAKER_5POINT1, 340, around) == S_OK && FAILED(X3DAudioInitialize(0, 340, around)));
    X3DAUDIO_LISTENER ears = {};
    ears.OrientFront = {0, 0, 1}, ears.OrientTop = {0, 1, 0};
    X3DAUDIO_EMITTER thing = {};
    thing.OrientFront = {0, 0, 1}, thing.OrientTop = {0, 1, 0}, thing.ChannelCount = 1, thing.CurveDistanceScaler = 10, thing.DopplerScaler = 1;
    float matrix[12], delays[2];
    X3DAUDIO_DSP_SETTINGS out = {};
    out.pMatrixCoefficients = matrix, out.pDelayTimes = delays, out.SrcChannelCount = 1, out.DstChannelCount = 2;
    const UINT32 all = X3DAUDIO_CALCULATE_MATRIX | X3DAUDIO_CALCULATE_DELAY | X3DAUDIO_CALCULATE_LPF_DIRECT | X3DAUDIO_CALCULATE_LPF_REVERB | X3DAUDIO_CALCULATE_REVERB | X3DAUDIO_CALCULATE_DOPPLER | X3DAUDIO_CALCULATE_EMITTER_ANGLE;
    thing.Position = {20, 0, 0}, thing.Velocity = {-34, 0, 0};
    X3DAudioCalculate(stereo, &ears, &thing, all, &out);
    NEAR(matrix[0], 0), NEAR(matrix[1], 0.5); /* on the right, twice as far as full volume goes */
    CHECK(delays[0] > 0.5f && delays[1] == 0);
    NEAR(out.EmitterToListenerDistance, 20), NEAR(out.EmitterToListenerAngle, X3DAUDIO_PI / 2), NEAR(out.DopplerFactor, 340.0 / 306), NEAR(out.EmitterVelocityComponent, 34);
    NEAR(out.LPFDirectCoefficient, 0.75), NEAR(out.LPFReverbCoefficient, 0.75), NEAR(out.ReverbLevel, 0);
    thing.Position = {0, 0, 5}, thing.Velocity = {}, ears.Velocity = {0, 0, -34};
    X3DAudioCalculate(stereo, &ears, &thing, all, &out);
    NEAR(matrix[0], sqrt(0.5)), NEAR(matrix[1], sqrt(0.5)), NEAR(out.LPFDirectCoefficient, 0.875), NEAR(out.ReverbLevel, 0.5), NEAR(out.DopplerFactor, 306.0 / 340);
    X3DAUDIO_DISTANCE_CURVE_POINT points[] = {{0, 1}, {0.5f, 0.4f}, {1, 0.2f}};
    X3DAUDIO_DISTANCE_CURVE curve = {points, 3};
    X3DAUDIO_CONE cone = {X3DAUDIO_PI / 2, X3DAUDIO_PI, 1, 0.5f, 1, 1, 1, 1};
    thing.pVolumeCurve = &curve, thing.pCone = &cone, thing.Position = {-7.5f, 0, 0}, thing.OrientFront = {1, 0, 0};
    X3DAudioCalculate(stereo, &ears, &thing, X3DAUDIO_CALCULATE_MATRIX, &out);
    NEAR(matrix[0], 0.3), NEAR(matrix[1], 0);
    thing.OrientFront = {-1, 0, 0};
    X3DAudioCalculate(stereo, &ears, &thing, X3DAUDIO_CALCULATE_MATRIX, &out);
    NEAR(matrix[0], 0.15); /* it looks away */
    /* Two channels around the thing, before a listener with 5.1 speakers. */
    float azimuths[] = {X3DAUDIO_PI * 7 / 4, X3DAUDIO_PI / 4};
    thing.pVolumeCurve = nullptr, thing.pCone = nullptr, thing.Position = {}, thing.OrientFront = {0, 0, 1};
    thing.ChannelCount = out.SrcChannelCount = 2, thing.ChannelRadius = 1, thing.pChannelAzimuths = azimuths, out.DstChannelCount = 6;
    X3DAudioCalculate(around, &ears, &thing, X3DAUDIO_CALCULATE_MATRIX | X3DAUDIO_CALCULATE_REDIRECT_TO_LFE, &out);
    NEAR(matrix[0], 1), NEAR(matrix[1], 0), NEAR(matrix[2], 0), NEAR(matrix[3], 1), NEAR(matrix[4], 0), NEAR(matrix[6], 0.5), NEAR(matrix[7], 0.5), NEAR(matrix[8], 0);
}

/* The kit's own thread, a real device's pace, and the output in a file. */
static const char output[] = "xaudio2_test.raw";
struct Counter : IXAudio2EngineCallback {
    std::atomic<int> passes{0};
    STDMETHODIMP_(void) OnProcessingPassStart() override { ++passes; }
    STDMETHODIMP_(void) OnProcessingPassEnd() override {}
    STDMETHODIMP_(void) OnCriticalError(HRESULT) override {}
};
static void test_thread()
{
    kit_xaudio2_offline(false);
    SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "disk", SDL_HINT_OVERRIDE);
    SDL_SetHint(SDL_HINT_AUDIO_DISK_OUTPUT_FILE, output), SDL_SetHint(SDL_HINT_AUDIO_FORMAT, "S16"), SDL_SetHint(SDL_HINT_AUDIO_CHANNELS, "2");
    remove(output);
    open_engine();
    Counter counter;
    struct Ends : Log { HANDLE done = CreateEventA(nullptr, FALSE, FALSE, nullptr); STDMETHODIMP_(void) OnBufferEnd(void *) override { SetEvent(done); } } log;
    CHECK(engine->RegisterForCallbacks(&counter) == S_OK);
    IXAudio2SourceVoice *voice = source(pcm(1, 48000, 32, WAVE_FORMAT_IEEE_FLOAT), &log);
    XAUDIO2_BUFFER b = buffer_of(steady, 9600 * 4);
    voice->SubmitSourceBuffer(&b), voice->Start();
    CHECK(WaitForSingleObject(log.done, 3000) == WAIT_OBJECT_0);
    CHECK(counter.passes >= 20);
    engine->StopEngine();
    int stopped = counter.passes;
    Sleep(60);
    CHECK(counter.passes == stopped);
    engine->StartEngine();
    /* Voices that come and go while the thread works. */
    for (int i = 0; i < 200; ++i) {
        IXAudio2SourceVoice *brief = source(pcm(1, 22050, 32, WAVE_FORMAT_IEEE_FLOAT), &log);
        brief->SubmitSourceBuffer(&b), brief->SetVolume(0), brief->Start();
        if (i % 8 == 0) Sleep(3);
        brief->DestroyVoice();
    }
    voice->DestroyVoice();
    engine->UnregisterForCallbacks(&counter);
    Sleep(100);
    close_engine();
    size_t size = 0, heard = 0;
    auto data = (int16_t *)SDL_LoadFile(output, &size);
    for (size_t i = 0; data && i + 1 < size / 2; i += 2) heard += abs(data[i] - 16384) < 40 && abs(data[i + 1] - 16384) < 40;
    CHECK(heard > 8820 - 200 && heard < 8820 + 200); /* the file is at 44100 */
    SDL_free(data);
    remove(output);
    CloseHandle(log.done);
}

int main()
{
    for (int i = 0; i < 48000; ++i) steady[i] = 0.5f, ramp[i] = (float)i / 48000;
    CoInitialize(nullptr);
    kit_xaudio2_offline(true);
    test_volumes(), test_pitch(), test_queue(), test_graph(), test_filters(), test_formats(), test_effects(), test_versions(), test_x3daudio();
    test_thread();
    CoUninitialize();
    if (!failures) puts("xaudio2: all good");
    return failures != 0;
}
