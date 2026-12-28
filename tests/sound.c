/* PlaySound through SDL's "disk" audio driver, which writes the samples to a file and plays nothing. */
#include <windows.h>
#include <mmsystem.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char kit_program_name[] = "sound-test";
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

enum { RATE = 44100 };
static const char output[] = "sound_test.raw";

/* A sound that is one steady level, so the output shows which sound played, and for how long. */
static size_t make_wav(BYTE *out, int16_t level, int milliseconds)
{
    DWORD count = RATE * (DWORD)milliseconds / 1000, bytes = count * 2, riff = 36 + bytes, format = 16, rate = RATE, second = RATE * 2;
    WORD pcm = 1, channels = 1, block = 2, bits = 16;
    BYTE *p = out;
#define PUT(value) (memcpy(p, &(value), sizeof(value)), p += sizeof(value))
    memcpy(p, "RIFF", 4), p += 4, PUT(riff);
    memcpy(p, "WAVEfmt ", 8), p += 8, PUT(format), PUT(pcm), PUT(channels), PUT(rate), PUT(second), PUT(block), PUT(bits);
    memcpy(p, "data", 4), p += 4, PUT(bytes);
    for (DWORD i = 0; i < count; ++i) PUT(level);
    return (size_t)(p - out);
}

/* Milliseconds of the output so far at one level. */
static int played(int16_t level)
{
    size_t size = 0;
    int16_t *data = SDL_LoadFile(output, &size);
    int frames = 0;
    for (size_t i = 0; data && i + 1 < size / 2; i += 2) frames += abs(data[i] - level) < 8;
    SDL_free(data);
    return frames * 1000 / RATE;
}

static volatile int seen_open, seen_done, seen_close;
static volatile DWORD_PTR done_instance, done_param1, done_param2;
static void CALLBACK wave_done(HWAVEOUT hwo, UINT message, DWORD_PTR instance, DWORD_PTR first, DWORD_PTR second)
{
    (void)hwo;
    if (message == WOM_OPEN) ++seen_open;
    else if (message == WOM_CLOSE) ++seen_close;
    else if (message == WOM_DONE) {
        ++seen_done;
        done_instance = instance, done_param1 = first, done_param2 = second;
    }
}

static int wait_event(HANDLE event, int milliseconds)
{
    for (int waited = 0; waited <= milliseconds; waited += 5) {
        if (WaitForSingleObject(event, 0) == WAIT_OBJECT_0) return 1;
        Sleep(5);
    }
    return 0;
}

static int wait_done(const WAVEHDR *header, int milliseconds)
{
    for (int waited = 0; waited <= milliseconds; waited += 5) {
        if (header->dwFlags & WHDR_DONE) return 1;
        Sleep(5);
    }
    return (header->dwFlags & WHDR_DONE) != 0;
}

/* A window for CALLBACK_WINDOW and MCI_NOTIFY: records the audio messages it receives. */
typedef struct Recorded { UINT message; WPARAM wparam; LPARAM lparam; } Recorded;
static Recorded recorded[64];
static int recorded_count;
static HWND test_window;
static LRESULT CALLBACK sound_window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == MM_WOM_OPEN || message == MM_WOM_CLOSE || message == MM_WOM_DONE ||
        message == MM_WIM_OPEN || message == MM_WIM_CLOSE || message == MM_WIM_DATA || message == MM_MCINOTIFY) {
        if (recorded_count < (int)(sizeof recorded / sizeof recorded[0])) recorded[recorded_count++] = (Recorded){message, wparam, lparam};
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}
static HWND make_sound_window(void)
{
    WNDCLASSA kind = {.lpfnWndProc = sound_window_proc, .lpszClassName = "sound-test-window"};
    RegisterClassA(&kind);
    return CreateWindowExA(0, "sound-test-window", "", WS_POPUP, 0, 0, 64, 64, NULL, NULL, NULL, NULL);
}
static int pump_message(UINT wanted, LPARAM lparam, WPARAM *wparam, LPARAM *got_lparam, int milliseconds)
{
    for (int waited = 0; waited <= milliseconds; waited += 5) {
        MSG message;
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&message);
        for (int i = 0; i < recorded_count; ++i) {
            if (recorded[i].message != wanted || (lparam != (LPARAM)-2 && recorded[i].lparam != lparam)) continue;
            if (wparam) *wparam = recorded[i].wparam;
            if (got_lparam) *got_lparam = recorded[i].lparam;
            for (int j = i; j + 1 < recorded_count; ++j) recorded[j] = recorded[j + 1];
            --recorded_count;
            return 1;
        }
        Sleep(5);
    }
    return 0;
}
static int pump_thread_message(UINT wanted, LPARAM lparam, WPARAM *wparam, int milliseconds)
{
    for (int waited = 0; waited <= milliseconds; waited += 5) {
        MSG message;
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (message.message == wanted && message.lParam == lparam) {
                if (wparam) *wparam = message.wParam;
                return 1;
            }
            DispatchMessageA(&message);
        }
        Sleep(5);
    }
    return 0;
}
static int has_recorded(UINT wanted)
{
    for (int i = 0; i < recorded_count; ++i) if (recorded[i].message == wanted) return 1;
    return 0;
}

static void wave_out_tests(void)
{
    static int16_t first[8820], longer[26460], shorty[2205];
    for (size_t i = 0; i < sizeof first / sizeof first[0]; ++i) first[i] = 4000;
    for (size_t i = 0; i < sizeof longer / sizeof longer[0]; ++i) longer[i] = 12000;
    for (size_t i = 0; i < sizeof shorty / sizeof shorty[0]; ++i) shorty[i] = 5000;
    WAVEFORMATEX format = {WAVE_FORMAT_PCM, 1, RATE, RATE * 2, 2, 16, 0};
    WAVEHDR header = {0}, second = {0}, untouched = {0};
    MMTIME position = {0};
    DWORD volume = 0;
    HWAVEOUT out = NULL;

    CHECK(waveOutGetNumDevs() == 1);
    WAVEOUTCAPSA caps = {0};
    CHECK(waveOutGetDevCapsA(WAVE_MAPPER, &caps, sizeof caps) == MMSYSERR_NOERROR && caps.wChannels == 2 && caps.dwFormats && caps.szPname[0]);
    CHECK(waveOutGetDevCapsA(0, &caps, sizeof caps) == MMSYSERR_NOERROR);
    CHECK(waveOutGetDevCapsA(5, &caps, sizeof caps) == MMSYSERR_BADDEVICEID);
    CHECK(waveOutGetDevCapsA(0, NULL, sizeof caps) == MMSYSERR_INVALPARAM);
    CHECK(waveOutGetDevCapsA(0, &caps, 0) == MMSYSERR_NOERROR);
    WAVEOUTCAPSW wide = {0};
    CHECK(waveOutGetDevCapsW(0, &wide, sizeof wide) == MMSYSERR_NOERROR && wide.szPname[0] == 'r');

    CHECK(waveOutOpen(NULL, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) == MMSYSERR_INVALPARAM);
    CHECK(waveOutOpen(&out, 7, &format, 0, 0, CALLBACK_NULL) == MMSYSERR_BADDEVICEID && !out);
    WAVEFORMATEX bad = format;
    bad.nChannels = 3;
    CHECK(waveOutOpen(&out, WAVE_MAPPER, &bad, 0, 0, CALLBACK_NULL) == WAVERR_BADFORMAT && !out);
    WAVEFORMATEX tag = format;
    tag.wFormatTag = 3;
    CHECK(waveOutOpen(&out, WAVE_MAPPER, &tag, 0, 0, CALLBACK_NULL) == WAVERR_BADFORMAT && !out);
    CHECK(waveOutOpen(&out, WAVE_MAPPER, &format, 0, 0, WAVE_FORMAT_QUERY | CALLBACK_NULL) == MMSYSERR_NOERROR && !out);
    CHECK(waveOutOpen(NULL, WAVE_MAPPER, &format, 0, 0, WAVE_FORMAT_QUERY) == MMSYSERR_NOERROR);
    CHECK(waveOutOpen(&out, WAVE_MAPPER, &bad, 0, 0, WAVE_FORMAT_QUERY) == WAVERR_BADFORMAT);

    HANDLE event = CreateEventA(NULL, TRUE, FALSE, NULL);
    CHECK(event != NULL);
    CHECK(waveOutOpen(&out, WAVE_MAPPER, &format, (DWORD_PTR)event, 0x1234, CALLBACK_EVENT) == MMSYSERR_NOERROR && out);
    CHECK(wait_event(event, 200));
    ResetEvent(event);

    CHECK(waveOutGetVolume(out, &volume) == MMSYSERR_NOERROR && volume == 0xffffffff);
    CHECK(waveOutGetVolume(out, NULL) == MMSYSERR_INVALPARAM);
    CHECK(waveOutGetVolume((HWAVEOUT)(UINT_PTR)0x1234, &volume) == MMSYSERR_INVALHANDLE);
    CHECK(waveOutSetVolume(out, 0x80004000) == MMSYSERR_NOERROR);
    CHECK(waveOutGetVolume(out, &volume) == MMSYSERR_NOERROR && volume == 0x80004000);
    CHECK(waveOutSetVolume(out, 0xffffffff) == MMSYSERR_NOERROR);

    header.lpData = (LPSTR)first;
    header.dwBufferLength = sizeof first;
    CHECK(waveOutPrepareHeader(NULL, &header, sizeof header) == MMSYSERR_INVALHANDLE);
    CHECK(waveOutPrepareHeader(out, &header, 16) == MMSYSERR_INVALPARAM);
    CHECK(waveOutPrepareHeader(out, NULL, sizeof header) == MMSYSERR_INVALPARAM);
    CHECK(waveOutWrite(out, &header, sizeof header) == WAVERR_UNPREPARED);
    CHECK(waveOutUnprepareHeader(out, &untouched, sizeof untouched) == MMSYSERR_NOERROR && untouched.dwFlags == 0);
    CHECK(waveOutPrepareHeader(out, &header, sizeof header) == MMSYSERR_NOERROR);
    CHECK((header.dwFlags & WHDR_PREPARED) && !(header.dwFlags & WHDR_INQUEUE) && !(header.dwFlags & WHDR_DONE));
    CHECK(waveOutPrepareHeader(out, &header, sizeof header) == MMSYSERR_NOERROR && (header.dwFlags & WHDR_PREPARED));

    position.wType = TIME_BYTES;
    CHECK(waveOutGetPosition(out, &position, sizeof position) == MMSYSERR_NOERROR && position.u.cb == 0);
    position.wType = TIME_MS;
    CHECK(waveOutGetPosition(out, NULL, sizeof position) == MMSYSERR_INVALPARAM);
    CHECK(waveOutGetPosition(out, &position, 4) == MMSYSERR_INVALPARAM);
    CHECK(waveOutGetPosition((HWAVEOUT)(UINT_PTR)0x1234, &position, sizeof position) == MMSYSERR_INVALHANDLE);

    int before = played(4000);
    ResetEvent(event);
    CHECK(waveOutWrite(out, &header, sizeof header) == MMSYSERR_NOERROR);
    CHECK((header.dwFlags & WHDR_INQUEUE) && !(header.dwFlags & WHDR_DONE));
    CHECK(waveOutWrite(out, &header, sizeof header) != MMSYSERR_NOERROR);
    Sleep(80);
    position.wType = TIME_BYTES;
    CHECK(waveOutGetPosition(out, &position, sizeof position) == MMSYSERR_NOERROR);
    CHECK(position.u.cb > 0 && position.u.cb < sizeof first);
    CHECK(waveOutUnprepareHeader(out, &header, sizeof header) == WAVERR_STILLPLAYING);
    CHECK(waveOutClose(out) == WAVERR_STILLPLAYING);
    CHECK(wait_done(&header, 1500));
    CHECK((header.dwFlags & WHDR_DONE) && !(header.dwFlags & WHDR_INQUEUE) && (header.dwFlags & WHDR_PREPARED));
    CHECK(wait_event(event, 200));
    position.wType = TIME_BYTES;
    CHECK(waveOutGetPosition(out, &position, sizeof position) == MMSYSERR_NOERROR && position.u.cb == sizeof first);
    position.wType = TIME_SAMPLES;
    CHECK(waveOutGetPosition(out, &position, sizeof position) == MMSYSERR_NOERROR && position.u.sample == 8820);
    position.wType = TIME_MS;
    CHECK(waveOutGetPosition(out, &position, sizeof position) == MMSYSERR_NOERROR && position.u.ms == 200);
    position.wType = TIME_SMPTE;
    CHECK(waveOutGetPosition(out, &position, sizeof position) == MMSYSERR_NOERROR && position.u.smpte.fps == 30 && position.u.smpte.frame == 6 &&
          position.u.smpte.sec == 0);
    Sleep(60);
    int got = played(4000) - before;
    CHECK(got >= 170 && got <= 245);
    CHECK(waveOutUnprepareHeader(out, &header, sizeof header) == MMSYSERR_NOERROR);
    CHECK(!(header.dwFlags & WHDR_PREPARED));
    CHECK((header.dwFlags & WHDR_DONE)); /* unprepare leaves the finished flag */

    second.lpData = (LPSTR)longer;
    second.dwBufferLength = sizeof longer;
    CHECK(waveOutPrepareHeader(out, &second, sizeof second) == MMSYSERR_NOERROR);
    ResetEvent(event);
    CHECK(waveOutWrite(out, &second, sizeof second) == MMSYSERR_NOERROR);
    Sleep(100);
    CHECK(waveOutPause(out) == MMSYSERR_NOERROR);
    CHECK(waveOutPause(out) == MMSYSERR_NOERROR);
    MMTIME frozen = {0};
    frozen.wType = TIME_BYTES;
    CHECK(waveOutGetPosition(out, &frozen, sizeof frozen) == MMSYSERR_NOERROR && frozen.u.cb > 0 && frozen.u.cb < sizeof longer);
    Sleep(120);
    position.wType = TIME_BYTES;
    CHECK(waveOutGetPosition(out, &position, sizeof position) == MMSYSERR_NOERROR && position.u.cb == frozen.u.cb);
    CHECK(waveOutRestart(out) == MMSYSERR_NOERROR);
    CHECK(waveOutRestart(out) == MMSYSERR_NOERROR);
    Sleep(100);
    position.wType = TIME_BYTES;
    CHECK(waveOutGetPosition(out, &position, sizeof position) == MMSYSERR_NOERROR && position.u.cb > frozen.u.cb);
    ResetEvent(event);
    CHECK(waveOutReset(out) == MMSYSERR_NOERROR);
    CHECK((second.dwFlags & WHDR_DONE) && !(second.dwFlags & WHDR_INQUEUE));
    position.wType = TIME_BYTES;
    CHECK(waveOutGetPosition(out, &position, sizeof position) == MMSYSERR_NOERROR && position.u.cb == 0);
    CHECK(wait_event(event, 200));
    CHECK(waveOutUnprepareHeader(out, &second, sizeof second) == MMSYSERR_NOERROR);
    Sleep(60);

    ResetEvent(event);
    CHECK(waveOutClose(out) == MMSYSERR_NOERROR);
    CHECK(wait_event(event, 200));
    CHECK(waveOutClose(out) == MMSYSERR_INVALHANDLE);
    CHECK(waveOutPause(out) == MMSYSERR_INVALHANDLE);
    CHECK(waveOutRestart(out) == MMSYSERR_INVALHANDLE);
    CHECK(waveOutReset(out) == MMSYSERR_INVALHANDLE);
    CHECK(waveOutClose((HWAVEOUT)(UINT_PTR)0x1234) == MMSYSERR_INVALHANDLE);
    CHECK(waveOutPrepareHeader((HWAVEOUT)(UINT_PTR)0x1234, &header, sizeof header) == MMSYSERR_INVALHANDLE);
    CHECK(waveOutWrite((HWAVEOUT)(UINT_PTR)0x1234, &header, sizeof header) == MMSYSERR_INVALHANDLE);
    CHECK(waveOutGetPosition((HWAVEOUT)(UINT_PTR)0x1234, &position, sizeof position) == MMSYSERR_INVALHANDLE);
    CHECK(waveOutUnprepareHeader(out, &header, sizeof header) == MMSYSERR_INVALHANDLE);
    CloseHandle(event);

    /* CALLBACK_FUNCTION: the callback sees OPEN, DONE with the header and instance, and CLOSE. */
    HWAVEOUT called = NULL;
    seen_open = seen_done = seen_close = 0;
    done_instance = done_param1 = done_param2 = 0;
    CHECK(waveOutOpen(&called, 0, &format, (DWORD_PTR)wave_done, 0xabcdef, CALLBACK_FUNCTION) == MMSYSERR_NOERROR && called);
    WAVEHDR tiny = {0};
    tiny.lpData = (LPSTR)shorty;
    tiny.dwBufferLength = sizeof shorty;
    CHECK(waveOutPrepareHeader(called, &tiny, sizeof tiny) == MMSYSERR_NOERROR);
    CHECK(waveOutWrite(called, &tiny, sizeof tiny) == MMSYSERR_NOERROR);
    CHECK(wait_done(&tiny, 1500));
    Sleep(30);
    CHECK(seen_open == 1);
    CHECK(seen_done == 1 && done_instance == 0xabcdef && done_param1 == (DWORD_PTR)(UINT_PTR)&tiny && done_param2 == 0);
    CHECK(waveOutUnprepareHeader(called, &tiny, sizeof tiny) == MMSYSERR_NOERROR);
    CHECK(waveOutClose(called) == MMSYSERR_NOERROR);
    for (int waited = 0; waited < 200 && !seen_close; waited += 5) Sleep(5);
    CHECK(seen_close == 1);

    /* Looping single buffer: it stays in the queue until the loop is broken. */
    WAVEHDR looped = {0};
    looped.lpData = (LPSTR)shorty;
    looped.dwBufferLength = sizeof shorty;
    int loop_start = played(5000);
    CHECK(waveOutOpen(&out, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR);
    CHECK(waveOutPrepareHeader(out, &looped, sizeof looped) == MMSYSERR_NOERROR);
    looped.dwFlags |= WHDR_BEGINLOOP | WHDR_ENDLOOP;
    looped.dwLoops = 0xffffffffu;
    CHECK(waveOutWrite(out, &looped, sizeof looped) == MMSYSERR_NOERROR);
    Sleep(220);
    CHECK(!(looped.dwFlags & WHDR_DONE));
    CHECK(played(5000) - loop_start >= 120);
    CHECK(waveOutBreakLoop(out) == MMSYSERR_NOERROR);
    CHECK(wait_done(&looped, 800));
    Sleep(40);
    CHECK(played(5000) - loop_start < 360);
    CHECK(waveOutReset(out) == MMSYSERR_NOERROR); /* already done; harmless */
    CHECK(waveOutUnprepareHeader(out, &looped, sizeof looped) == MMSYSERR_NOERROR);
    CHECK(waveOutClose(out) == MMSYSERR_NOERROR);

    /* Input has no device here: honest errors, never a fake handle. */
    CHECK(waveInGetNumDevs() == 0);
    WAVEINCAPSA input_caps = {0};
    CHECK(waveInGetDevCapsA(0, &input_caps, sizeof input_caps) == MMSYSERR_NODRIVER);
    CHECK(waveInGetDevCapsA(4, &input_caps, sizeof input_caps) == MMSYSERR_BADDEVICEID);
    HWAVEIN input = (HWAVEIN)(UINT_PTR)0x22;
    CHECK(waveInOpen(&input, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) == MMSYSERR_NODRIVER && !input);
    CHECK(waveInOpen(&input, WAVE_MAPPER, &bad, 0, 0, CALLBACK_NULL) == WAVERR_BADFORMAT);
    CHECK(waveInClose((HWAVEIN)(UINT_PTR)0x1234) == MMSYSERR_INVALHANDLE);
    CHECK(waveInPrepareHeader((HWAVEIN)(UINT_PTR)0x1234, &header, sizeof header) == MMSYSERR_INVALHANDLE);
    CHECK(waveInStart((HWAVEIN)(UINT_PTR)0x1234) == MMSYSERR_INVALHANDLE);
}


static void format_tests(void)
{
    WAVEFORMATEX fmt24 = {WAVE_FORMAT_PCM, 1, RATE, RATE * 3, 3, 24, 0};
    WAVEFORMATEX fmtf = {WAVE_FORMAT_IEEE_FLOAT, 1, RATE, RATE * 4, 4, 32, 0};
    WAVEFORMATEX bad = {WAVE_FORMAT_PCM, 1, RATE, RATE * 2, 2, 16, 0};
    bad.wFormatTag = 2; /* ADPCM has no decoder here */
    HWAVEOUT out = NULL;
    CHECK(waveOutOpen(&out, WAVE_MAPPER, &bad, 0, 0, CALLBACK_NULL) == WAVERR_BADFORMAT && !out);
    WAVEFORMATEXTENSIBLE ext = {0};
    ext.Format = (WAVEFORMATEX){WAVE_FORMAT_EXTENSIBLE, 2, RATE, RATE * 4, 4, 16, 22};
    ext.Samples.wValidBitsPerSample = 16;
    ext.dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
    ext.SubFormat = KSDATAFORMAT_SUBTYPE_PCM;
    WAVEFORMATEX *as_ex = (WAVEFORMATEX *)&ext;
    CHECK(waveOutOpen(NULL, WAVE_MAPPER, as_ex, 0, 0, WAVE_FORMAT_QUERY) == MMSYSERR_NOERROR);
    WAVEFORMATEXTENSIBLE unknown = ext;
    unknown.SubFormat.Data1 = 0x12345678;
    CHECK(waveOutOpen(&out, WAVE_MAPPER, (WAVEFORMATEX *)&unknown, 0, 0, CALLBACK_NULL) == WAVERR_BADFORMAT && !out);
    WAVEFORMATEXTENSIBLE short_ext = ext;
    short_ext.Format.cbSize = 10;
    CHECK(waveOutOpen(&out, WAVE_MAPPER, (WAVEFORMATEX *)&short_ext, 0, 0, CALLBACK_NULL) == WAVERR_BADFORMAT && !out);
    WAVEFORMATEXTENSIBLE partial = ext;
    partial.Samples.wValidBitsPerSample = 12;
    CHECK(waveOutOpen(&out, WAVE_MAPPER, (WAVEFORMATEX *)&partial, 0, 0, CALLBACK_NULL) == WAVERR_BADFORMAT && !out);

    /* 24-bit PCM and IEEE float go through SDL's conversion, and positions count source bytes. */
    static BYTE pcm24[RATE * 3 / 5], float32[RATE * 4 / 5], six[RATE * 12 / 5];
    for (int i = 0; i < RATE / 5; ++i) {
        int32_t level = 6000 << 8;
        pcm24[i * 3] = (BYTE)(level & 0xff);
        pcm24[i * 3 + 1] = (BYTE)((level >> 8) & 0xff);
        pcm24[i * 3 + 2] = (BYTE)((level >> 16) & 0xff);
        float sample = 0.25f;
        memcpy(float32 + i * 4, &sample, 4);
        for (int c = 0; c < 6; ++c) {
            int16_t v = 4000;
            memcpy(six + i * 12 + c * 2, &v, 2);
        }
    }
    WAVEHDR h = {0};
    MMTIME position = {0};
    CHECK(waveOutOpen(&out, WAVE_MAPPER, &fmt24, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR && out);
    h.lpData = (LPSTR)pcm24, h.dwBufferLength = sizeof pcm24;
    CHECK(waveOutPrepareHeader(out, &h, sizeof h) == MMSYSERR_NOERROR);
    int before = played(6000);
    CHECK(waveOutWrite(out, &h, sizeof h) == MMSYSERR_NOERROR);
    CHECK(wait_done(&h, 1000));
    Sleep(60);
    int got = played(6000) - before;
    CHECK(got >= 170 && got <= 245);
    position.wType = TIME_BYTES;
    CHECK(waveOutGetPosition(out, &position, sizeof position) == MMSYSERR_NOERROR && position.u.cb == sizeof pcm24);
    position.wType = TIME_SAMPLES;
    CHECK(waveOutGetPosition(out, &position, sizeof position) == MMSYSERR_NOERROR && position.u.sample == RATE / 5);
    position.wType = TIME_MS;
    CHECK(waveOutGetPosition(out, &position, sizeof position) == MMSYSERR_NOERROR && position.u.ms == 200);
    CHECK(waveOutUnprepareHeader(out, &h, sizeof h) == MMSYSERR_NOERROR);
    CHECK(waveOutClose(out) == MMSYSERR_NOERROR);

    CHECK(waveOutOpen(&out, WAVE_MAPPER, &fmtf, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR && out);
    WAVEHDR hf = {0};
    hf.lpData = (LPSTR)float32, hf.dwBufferLength = sizeof float32;
    CHECK(waveOutPrepareHeader(out, &hf, sizeof hf) == MMSYSERR_NOERROR);
    before = played(8192);
    CHECK(waveOutWrite(out, &hf, sizeof hf) == MMSYSERR_NOERROR && wait_done(&hf, 1000));
    Sleep(60);
    got = played(8192) - before;
    CHECK(got >= 170 && got <= 245);
    position.wType = TIME_BYTES;
    CHECK(waveOutGetPosition(out, &position, sizeof position) == MMSYSERR_NOERROR && position.u.cb == sizeof float32);
    CHECK(waveOutUnprepareHeader(out, &hf, sizeof hf) == MMSYSERR_NOERROR && waveOutClose(out) == MMSYSERR_NOERROR);

    /* WAVEFORMATEXTENSIBLE with six channels is accepted and converted by SDL. */
    WAVEFORMATEXTENSIBLE sixch = {0};
    sixch.Format = (WAVEFORMATEX){WAVE_FORMAT_EXTENSIBLE, 6, RATE, RATE * 12, 12, 16, 22};
    sixch.Samples.wValidBitsPerSample = 16;
    sixch.dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT | SPEAKER_FRONT_CENTER | SPEAKER_LOW_FREQUENCY |
                          SPEAKER_BACK_LEFT | SPEAKER_BACK_RIGHT;
    sixch.SubFormat = KSDATAFORMAT_SUBTYPE_PCM;
    CHECK(waveOutOpen(&out, WAVE_MAPPER, (WAVEFORMATEX *)&sixch, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR && out);
    WAVEHDR hs = {0};
    hs.lpData = (LPSTR)six, hs.dwBufferLength = sizeof six;
    CHECK(waveOutPrepareHeader(out, &hs, sizeof hs) == MMSYSERR_NOERROR);
    CHECK(waveOutWrite(out, &hs, sizeof hs) == MMSYSERR_NOERROR && wait_done(&hs, 1000));
    position.wType = TIME_BYTES;
    CHECK(waveOutGetPosition(out, &position, sizeof position) == MMSYSERR_NOERROR && position.u.cb == sizeof six);
    CHECK(waveOutUnprepareHeader(out, &hs, sizeof hs) == MMSYSERR_NOERROR && waveOutClose(out) == MMSYSERR_NOERROR);
    Sleep(60);
}

static void loop_tests(void)
{
    static int16_t a[4410], b[4410], single[2205];
    for (size_t i = 0; i < sizeof a / sizeof a[0]; ++i) a[i] = 4000;
    for (size_t i = 0; i < sizeof b / sizeof b[0]; ++i) b[i] = 12000;
    for (size_t i = 0; i < sizeof single / sizeof single[0]; ++i) single[i] = 5000;
    WAVEFORMATEX format = {WAVE_FORMAT_PCM, 1, RATE, RATE * 2, 2, 16, 0};
    HWAVEOUT out = NULL;
    WAVEHDR first = {0}, second = {0};
    first.lpData = (LPSTR)a, first.dwBufferLength = sizeof a, first.dwFlags |= WHDR_BEGINLOOP, first.dwLoops = 2;
    second.lpData = (LPSTR)b, second.dwBufferLength = sizeof b, second.dwFlags |= WHDR_ENDLOOP;
    seen_open = seen_done = seen_close = 0;
    CHECK(waveOutOpen(&out, WAVE_MAPPER, &format, (DWORD_PTR)wave_done, 0, CALLBACK_FUNCTION) == MMSYSERR_NOERROR);
    CHECK(waveOutPrepareHeader(out, &first, sizeof first) == MMSYSERR_NOERROR);
    CHECK(waveOutPrepareHeader(out, &second, sizeof second) == MMSYSERR_NOERROR);
    CHECK(waveOutWrite(out, &first, sizeof first) == MMSYSERR_NOERROR);
    CHECK(waveOutWrite(out, &second, sizeof second) == MMSYSERR_NOERROR);
    CHECK((first.dwFlags & WHDR_INQUEUE) && (second.dwFlags & WHDR_INQUEUE));
    int before_a = played(4000), before_b = played(12000);
    Sleep(120);
    CHECK(!(first.dwFlags & WHDR_DONE) && !(second.dwFlags & WHDR_DONE)); /* loop still running */
    CHECK(wait_done(&first, 800) && wait_done(&second, 200));
    Sleep(30);
    CHECK(seen_done == 2);
    MMTIME position = {0};
    position.wType = TIME_BYTES;
    CHECK(waveOutGetPosition(out, &position, sizeof position) == MMSYSERR_NOERROR && position.u.cb == 2 * (sizeof a + sizeof b));
    int got_a = played(4000) - before_a, got_b = played(12000) - before_b;
    CHECK(got_a >= 170 && got_a <= 270);
    CHECK(got_b >= 170 && got_b <= 270);
    CHECK(waveOutUnprepareHeader(out, &first, sizeof first) == MMSYSERR_NOERROR);
    CHECK(waveOutUnprepareHeader(out, &second, sizeof second) == MMSYSERR_NOERROR);
    CHECK(waveOutClose(out) == MMSYSERR_NOERROR);
    Sleep(30);

    /* Finite single-buffer loop: dwLoops plays it twice and it only completes then. */
    WAVEHDR one = {0};
    one.lpData = (LPSTR)single, one.dwBufferLength = sizeof single;
    one.dwFlags = WHDR_BEGINLOOP | WHDR_ENDLOOP, one.dwLoops = 2;
    CHECK(waveOutOpen(&out, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR);
    CHECK(waveOutPrepareHeader(out, &one, sizeof one) == MMSYSERR_NOERROR);
    CHECK(waveOutWrite(out, &one, sizeof one) == MMSYSERR_NOERROR);
    Sleep(60);
    CHECK(!(one.dwFlags & WHDR_DONE));
    CHECK(wait_done(&one, 600));
    position.wType = TIME_BYTES;
    CHECK(waveOutGetPosition(out, &position, sizeof position) == MMSYSERR_NOERROR && position.u.cb == 2 * (DWORD)sizeof single);
    CHECK(waveOutUnprepareHeader(out, &one, sizeof one) == MMSYSERR_NOERROR && waveOutClose(out) == MMSYSERR_NOERROR);

    /* Breaking a multi-buffer loop finishes the current pass and returns every buffer in it. */
    WAVEHDR loop_a = {0}, loop_b = {0};
    loop_a.lpData = (LPSTR)a, loop_a.dwBufferLength = sizeof a;
    loop_a.dwFlags = WHDR_BEGINLOOP, loop_a.dwLoops = 0xffffffffu;
    loop_b.lpData = (LPSTR)b, loop_b.dwBufferLength = sizeof b, loop_b.dwFlags = WHDR_ENDLOOP;
    seen_done = 0;
    CHECK(waveOutOpen(&out, WAVE_MAPPER, &format, (DWORD_PTR)wave_done, 0, CALLBACK_FUNCTION) == MMSYSERR_NOERROR);
    CHECK(waveOutPrepareHeader(out, &loop_a, sizeof loop_a) == MMSYSERR_NOERROR);
    CHECK(waveOutPrepareHeader(out, &loop_b, sizeof loop_b) == MMSYSERR_NOERROR);
    CHECK(waveOutWrite(out, &loop_a, sizeof loop_a) == MMSYSERR_NOERROR);
    CHECK(waveOutWrite(out, &loop_b, sizeof loop_b) == MMSYSERR_NOERROR);
    Sleep(80);
    CHECK(!(loop_a.dwFlags & WHDR_DONE) && !(loop_b.dwFlags & WHDR_DONE));
    CHECK(waveOutBreakLoop(out) == MMSYSERR_NOERROR);
    CHECK(wait_done(&loop_a, 600) && wait_done(&loop_b, 200));
    Sleep(30);
    CHECK(seen_done == 2);
    position.wType = TIME_BYTES;
    CHECK(waveOutGetPosition(out, &position, sizeof position) == MMSYSERR_NOERROR);
    DWORD pass = sizeof a + sizeof b;
    CHECK(position.u.cb >= pass && position.u.cb % pass == 0);
    CHECK(waveOutUnprepareHeader(out, &loop_a, sizeof loop_a) == MMSYSERR_NOERROR);
    CHECK(waveOutUnprepareHeader(out, &loop_b, sizeof loop_b) == MMSYSERR_NOERROR);
    CHECK(waveOutClose(out) == MMSYSERR_NOERROR);
    Sleep(30);
}

static void callback_tests(HWND window)
{
    WAVEFORMATEX format = {WAVE_FORMAT_PCM, 1, RATE, RATE * 2, 2, 16, 0};
    static int16_t shorty[2205];
    for (size_t i = 0; i < sizeof shorty / sizeof shorty[0]; ++i) shorty[i] = 5000;
    HWAVEOUT out = NULL;
    WAVEHDR header = {0};
    header.lpData = (LPSTR)shorty, header.dwBufferLength = sizeof shorty;

    /* CALLBACK_WINDOW posts MM_WOM_OPEN, MM_WOM_DONE and MM_WOM_CLOSE with handle and header. */
    recorded_count = 0;
    CHECK(waveOutOpen(&out, WAVE_MAPPER, &format, (DWORD_PTR)window, 0, CALLBACK_WINDOW) == MMSYSERR_NOERROR && out);
    WPARAM w = 0;
    LPARAM l = 0;
    CHECK(pump_message(MM_WOM_OPEN, 0, &w, &l, 400) && w == (WPARAM)out);
    CHECK(waveOutPrepareHeader(out, &header, sizeof header) == MMSYSERR_NOERROR);
    CHECK(waveOutWrite(out, &header, sizeof header) == MMSYSERR_NOERROR);
    CHECK(pump_message(MM_WOM_DONE, (LPARAM)&header, &w, &l, 800) && w == (WPARAM)out);
    CHECK(waveOutUnprepareHeader(out, &header, sizeof header) == MMSYSERR_NOERROR);
    CHECK(waveOutClose(out) == MMSYSERR_NOERROR);
    CHECK(pump_message(MM_WOM_CLOSE, 0, &w, &l, 400) && w == (WPARAM)out);

    /* CALLBACK_THREAD posts the same messages to the thread's own queue. */
    header.dwFlags = 0;
    DWORD thread = GetCurrentThreadId();
    CHECK(waveOutOpen(&out, WAVE_MAPPER, &format, thread, 0, CALLBACK_THREAD) == MMSYSERR_NOERROR && out);
    CHECK(pump_thread_message(MM_WOM_OPEN, 0, &w, 400) && w == (WPARAM)out);
    CHECK(waveOutPrepareHeader(out, &header, sizeof header) == MMSYSERR_NOERROR);
    CHECK(waveOutWrite(out, &header, sizeof header) == MMSYSERR_NOERROR);
    CHECK(pump_thread_message(MM_WOM_DONE, (LPARAM)&header, &w, 800) && w == (WPARAM)out);
    CHECK(waveOutUnprepareHeader(out, &header, sizeof header) == MMSYSERR_NOERROR);
    CHECK(waveOutClose(out) == MMSYSERR_NOERROR);
    CHECK(pump_thread_message(MM_WOM_CLOSE, 0, &w, 400) && w == (WPARAM)out);
}

static void wavein_error_tests(void)
{
    WAVEFORMATEX format = {WAVE_FORMAT_PCM, 1, RATE, RATE * 2, 2, 16, 0};
    WAVEFORMATEX bad = format;
    bad.wBitsPerSample = 12;
    WAVEINCAPSA caps = {0};
    WAVEINCAPSW wide = {0};
    HWAVEIN input = NULL;
    WAVEHDR header = {0};
    MMTIME time = {0};
    CHECK(waveInGetNumDevs() == 0); /* the disk driver has no recording device */
    CHECK(waveInGetDevCapsA(0, &caps, sizeof caps) == MMSYSERR_NODRIVER);
    CHECK(waveInGetDevCapsA(WAVE_MAPPER, &caps, sizeof caps) == MMSYSERR_NODRIVER);
    CHECK(waveInGetDevCapsA(4, &caps, sizeof caps) == MMSYSERR_BADDEVICEID);
    CHECK(waveInGetDevCapsA(0, NULL, sizeof caps) == MMSYSERR_INVALPARAM);
    CHECK(waveInGetDevCapsW(0, &wide, sizeof wide) == MMSYSERR_NODRIVER);
    CHECK(waveInOpen(&input, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) == MMSYSERR_NODRIVER && !input);
    CHECK(waveInOpen(&input, WAVE_MAPPER, &bad, 0, 0, CALLBACK_NULL) == WAVERR_BADFORMAT);
    CHECK(waveInOpen(&input, 5, &format, 0, 0, CALLBACK_NULL) == MMSYSERR_BADDEVICEID);
    CHECK(waveInOpen(NULL, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) == MMSYSERR_INVALPARAM);
    CHECK(waveInOpen(&input, WAVE_MAPPER, &format, 0, 0, 0x40) == MMSYSERR_INVALFLAG);
    CHECK(waveInOpen(&input, WAVE_MAPPER, &format, 0, 0, CALLBACK_WINDOW) == MMSYSERR_INVALPARAM);
    CHECK(waveInOpen(&input, WAVE_MAPPER, &format, 0, 0, WAVE_FORMAT_QUERY) == MMSYSERR_NODRIVER);
    CHECK(waveInOpen(&input, WAVE_MAPPER, &bad, 0, 0, WAVE_FORMAT_QUERY) == WAVERR_BADFORMAT);
    CHECK(waveInClose((HWAVEIN)(UINT_PTR)0x1234) == MMSYSERR_INVALHANDLE);
    CHECK(waveInPrepareHeader((HWAVEIN)(UINT_PTR)0x1234, &header, sizeof header) == MMSYSERR_INVALHANDLE);
    CHECK(waveInUnprepareHeader((HWAVEIN)(UINT_PTR)0x1234, &header, sizeof header) == MMSYSERR_INVALHANDLE);
    CHECK(waveInAddBuffer((HWAVEIN)(UINT_PTR)0x1234, &header, sizeof header) == MMSYSERR_INVALHANDLE);
    CHECK(waveInStart((HWAVEIN)(UINT_PTR)0x1234) == MMSYSERR_INVALHANDLE);
    CHECK(waveInStop((HWAVEIN)(UINT_PTR)0x1234) == MMSYSERR_INVALHANDLE);
    CHECK(waveInReset((HWAVEIN)(UINT_PTR)0x1234) == MMSYSERR_INVALHANDLE);
    CHECK(waveInGetPosition((HWAVEIN)(UINT_PTR)0x1234, &time, sizeof time) == MMSYSERR_INVALHANDLE);
    CHECK(waveInMessage((HWAVEIN)(UINT_PTR)0x1234, 0, 0, 0) == MMSYSERR_INVALHANDLE);
    CHECK(!input); /* never received a handle */
}

static void mci_tests(void)
{
    char text[128], first[32], second[32];
    CHECK(mciSendStringA(NULL, text, sizeof text, NULL) == MCIERR_MISSING_COMMAND_STRING);
    CHECK(mciSendStringA("open \"missing-file.wav\" type waveaudio alias lost", text, sizeof text, NULL) == MCIERR_FILE_NOT_FOUND);
    CHECK(mciGetErrorStringA(MCIERR_FILE_NOT_FOUND, text, sizeof text) && text[0]);
    CHECK(mciSendStringA("open \"clip.avi\" type avivideo", text, sizeof text, NULL) == MCIERR_DEVICE_NOT_INSTALLED);
    CHECK(mciSendStringA("status nowhere mode", text, sizeof text, NULL) == MCIERR_INVALID_DEVICE_NAME);
    CHECK(mciSendStringA("frobnicate", text, sizeof text, NULL) == MCIERR_UNRECOGNIZED_COMMAND);
    CHECK(mciSendStringA("open \"sound_test.wav\" type waveaudio alias music", text, sizeof text, NULL) == MMSYSERR_NOERROR);
    MCIDEVICEID id = mciGetDeviceIDA("music");
    CHECK(id != 0);
    CHECK(mciSendStringA("status music length", text, sizeof text, NULL) == MMSYSERR_NOERROR && atoi(text) == 300);
    CHECK(mciSendStringA("status music mode", text, sizeof text, NULL) == MMSYSERR_NOERROR && !strcmp(text, "stopped"));
    CHECK(mciSendStringA("play music from 0", text, sizeof text, NULL) == MMSYSERR_NOERROR);
    Sleep(80);
    CHECK(mciSendStringA("status music mode", text, sizeof text, NULL) == MMSYSERR_NOERROR && !strcmp(text, "playing"));
    CHECK(mciSendStringA("pause music", text, sizeof text, NULL) == MMSYSERR_NOERROR);
    CHECK(mciSendStringA("status music mode", text, sizeof text, NULL) == MMSYSERR_NOERROR && !strcmp(text, "paused"));
    CHECK(mciSendStringA("status music position", first, sizeof first, NULL) == MMSYSERR_NOERROR);
    Sleep(90);
    CHECK(mciSendStringA("status music position", second, sizeof second, NULL) == MMSYSERR_NOERROR && !strcmp(first, second));
    CHECK(mciSendStringA("resume music", text, sizeof text, NULL) == MMSYSERR_NOERROR);
    Sleep(100);
    CHECK(mciSendStringA("status music position", text, sizeof text, NULL) == MMSYSERR_NOERROR && atoi(text) > atoi(first));
    CHECK(mciSendStringA("stop music", text, sizeof text, NULL) == MMSYSERR_NOERROR);
    CHECK(mciSendStringA("status music mode", text, sizeof text, NULL) == MMSYSERR_NOERROR && !strcmp(text, "stopped"));
    CHECK(mciSendStringA("seek music to start", text, sizeof text, NULL) == MMSYSERR_NOERROR);
    CHECK(mciSendStringA("status music position", text, sizeof text, NULL) == MMSYSERR_NOERROR && atoi(text) == 0);
    CHECK(mciSendStringA("set music time format bytes", text, sizeof text, NULL) == MMSYSERR_NOERROR);
    CHECK(mciSendStringA("status music length", text, sizeof text, NULL) == MMSYSERR_NOERROR && atoi(text) == 26460);
    CHECK(mciSendStringA("set music time format milliseconds", text, sizeof text, NULL) == MMSYSERR_NOERROR);
    CHECK(mciSendStringA("close music", text, sizeof text, NULL) == MMSYSERR_NOERROR);
    CHECK(mciGetDeviceIDA("music") == 0);
    CHECK(mciSendStringA("status music mode", text, sizeof text, NULL) == MCIERR_INVALID_DEVICE_NAME);

    const char *kind = "waveaudio", *file = "sound_test.wav", *alias = "cmdmusic";
    MCI_OPEN_PARMSA open = {0};
    open.lpstrDeviceType = kind, open.lpstrElementName = file, open.lpstrAlias = alias;
    CHECK(mciSendCommandA(0, MCI_OPEN, MCI_OPEN_ELEMENT | MCI_OPEN_TYPE | MCI_OPEN_ALIAS, (DWORD_PTR)(UINT_PTR)&open) == MMSYSERR_NOERROR && open.wDeviceID);
    MCI_STATUS_PARMS status = {0};
    status.dwItem = MCI_STATUS_LENGTH;
    CHECK(mciSendCommandA(open.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM, (DWORD_PTR)(UINT_PTR)&status) == MMSYSERR_NOERROR && status.dwReturn == 300);
    MCI_PLAY_PARMS play = {0};
    CHECK(mciSendCommandA(open.wDeviceID, MCI_PLAY, MCI_FROM | MCI_WAIT, (DWORD_PTR)(UINT_PTR)&play) == MMSYSERR_NOERROR);
    status.dwItem = MCI_STATUS_POSITION;
    CHECK(mciSendCommandA(open.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM, (DWORD_PTR)(UINT_PTR)&status) == MMSYSERR_NOERROR && status.dwReturn == 300);
    MCI_GETDEVCAPS_PARMS caps = {0};
    caps.dwItem = MCI_GETDEVCAPS_CAN_PLAY;
    CHECK(mciSendCommandA(open.wDeviceID, MCI_GETDEVCAPS, 0, (DWORD_PTR)(UINT_PTR)&caps) == MMSYSERR_NOERROR && caps.dwReturn == 1);
    CHECK(mciSendCommandA(open.wDeviceID, MCI_GETDEVCAPS, 0, (DWORD_PTR)(UINT_PTR)&caps) == MMSYSERR_NOERROR); /* notify flag not set */
    caps.dwItem = MCI_GETDEVCAPS_HAS_AUDIO;
    CHECK(mciSendCommandA(open.wDeviceID, MCI_GETDEVCAPS, 0, (DWORD_PTR)(UINT_PTR)&caps) == MMSYSERR_NOERROR && caps.dwReturn == 1);
    caps.dwItem = MCI_GETDEVCAPS_DEVICE_TYPE;
    CHECK(mciSendCommandA(open.wDeviceID, MCI_GETDEVCAPS, 0, (DWORD_PTR)(UINT_PTR)&caps) == MMSYSERR_NOERROR && caps.dwReturn == MCI_DEVTYPE_WAVEFORM_AUDIO);
    caps.dwItem = 999;
    CHECK(mciSendCommandA(open.wDeviceID, MCI_GETDEVCAPS, 0, (DWORD_PTR)(UINT_PTR)&caps) == MCIERR_UNSUPPORTED_FUNCTION);
    MCI_INFO_PARMSA info = {0};
    char product[64] = "", filename[128] = "";
    info.lpstrReturn = product, info.dwRetSize = sizeof product;
    CHECK(mciSendCommandA(open.wDeviceID, MCI_INFO, MCI_INFO_PRODUCT, (DWORD_PTR)(UINT_PTR)&info) == MMSYSERR_NOERROR && product[0]);
    info.lpstrReturn = filename, info.dwRetSize = sizeof filename;
    CHECK(mciSendCommandA(open.wDeviceID, MCI_INFO, MCI_INFO_FILE, (DWORD_PTR)(UINT_PTR)&info) == MMSYSERR_NOERROR && strstr(filename, "sound_test.wav"));
    MCI_SET_PARMS set = {0};
    set.dwTimeFormat = 12345;
    CHECK(mciSendCommandA(open.wDeviceID, MCI_SET, MCI_SET_TIME_FORMAT, (DWORD_PTR)(UINT_PTR)&set) == MCIERR_BAD_TIME_FORMAT);
    set.dwTimeFormat = MCI_FORMAT_BYTES;
    CHECK(mciSendCommandA(open.wDeviceID, MCI_SET, MCI_SET_TIME_FORMAT, (DWORD_PTR)(UINT_PTR)&set) == MMSYSERR_NOERROR);
    set.dwTimeFormat = MCI_FORMAT_MILLISECONDS;
    CHECK(mciSendCommandA(open.wDeviceID, MCI_SET, MCI_SET_TIME_FORMAT, (DWORD_PTR)(UINT_PTR)&set) == MMSYSERR_NOERROR);
    CHECK(mciSendCommandA(open.wDeviceID, MCI_SET, 0, (DWORD_PTR)(UINT_PTR)&set) == MCIERR_UNSUPPORTED_FUNCTION);
    set.dwAudio = MCI_SET_AUDIO_LEFT;
    CHECK(mciSendCommandA(open.wDeviceID, MCI_SET, MCI_SET_AUDIO | MCI_SET_OFF, (DWORD_PTR)(UINT_PTR)&set) == MMSYSERR_NOERROR);
    set.dwAudio = MCI_SET_AUDIO_ALL;
    CHECK(mciSendCommandA(open.wDeviceID, MCI_SET, MCI_SET_AUDIO | MCI_SET_ON, (DWORD_PTR)(UINT_PTR)&set) == MMSYSERR_NOERROR);
    MCI_SEEK_PARMS seek = {0};
    seek.dwTo = 1000000;
    CHECK(mciSendCommandA(open.wDeviceID, MCI_SEEK, MCI_TO, (DWORD_PTR)(UINT_PTR)&seek) == MCIERR_OUTOFRANGE);
    seek.dwTo = 0;
    CHECK(mciSendCommandA(open.wDeviceID, MCI_SEEK, MCI_TO, (DWORD_PTR)(UINT_PTR)&seek) == MMSYSERR_NOERROR);
    CHECK(mciSendCommandA(open.wDeviceID, MCI_RECORD, 0, 0) == MCIERR_UNSUPPORTED_FUNCTION);
    CHECK(mciSendCommandA(open.wDeviceID, MCI_CLOSE, 0, 0) == MMSYSERR_NOERROR);
    CHECK(mciSendCommandA(999, MCI_CLOSE, 0, 0) == MCIERR_INVALID_DEVICE_ID);

    /* MCI_NOTIFY posts MM_MCINOTIFY with the result and device id, for open as well as play. */
    recorded_count = 0;
    const char *open_kind = "waveaudio", *open_file = "sound_test.wav", *open_alias = "opennotify";
    MCI_OPEN_PARMSA notify_open = {0};
    notify_open.dwCallback = (DWORD_PTR)(UINT_PTR)test_window;
    notify_open.lpstrDeviceType = open_kind, notify_open.lpstrElementName = open_file, notify_open.lpstrAlias = open_alias;
    CHECK(mciSendCommandA(0, MCI_OPEN, MCI_OPEN_ELEMENT | MCI_OPEN_TYPE | MCI_OPEN_ALIAS | MCI_NOTIFY,
                          (DWORD_PTR)(UINT_PTR)&notify_open) == MMSYSERR_NOERROR && notify_open.wDeviceID);
    WPARAM open_w = 0;
    LPARAM open_l = 0;
    CHECK(pump_message(MM_MCINOTIFY, (LPARAM)notify_open.wDeviceID, &open_w, &open_l, 400) && open_w == MCI_NOTIFY_SUCCESSFUL);
    CHECK(mciSendStringA("close opennotify", text, sizeof text, NULL) == MMSYSERR_NOERROR);
    CHECK(mciSendStringA("open \"sound_test.wav\" type waveaudio alias notice", text, sizeof text, NULL) == MMSYSERR_NOERROR);
    MCIDEVICEID notice_id = mciGetDeviceIDA("notice");
    CHECK(notice_id != 0);
    MCI_PLAY_PARMS notify_play = {0};
    notify_play.dwCallback = (DWORD_PTR)(UINT_PTR)test_window;
    CHECK(mciSendCommandA(notice_id, MCI_PLAY, MCI_FROM | MCI_NOTIFY, (DWORD_PTR)(UINT_PTR)&notify_play) == MMSYSERR_NOERROR);
    Sleep(40);
    CHECK(!has_recorded(MM_MCINOTIFY)); /* pauses do not abort, and 300 ms is not over yet */
    WPARAM mw = 0;
    LPARAM ml = 0;
    CHECK(pump_message(MM_MCINOTIFY, (LPARAM)notice_id, &mw, &ml, 700) && mw == MCI_NOTIFY_SUCCESSFUL);
    CHECK(mciSendStringA("status notice mode", text, sizeof text, NULL) == MMSYSERR_NOERROR && !strcmp(text, "stopped"));
    CHECK(mciSendStringA("seek notice to start", text, sizeof text, NULL) == MMSYSERR_NOERROR);

    /* Stopping interrupted playback notifies MCI_NOTIFY_ABORTED; pause/resume keeps the notify. */
    CHECK(mciSendCommandA(notice_id, MCI_PLAY, MCI_NOTIFY, (DWORD_PTR)(UINT_PTR)&notify_play) == MMSYSERR_NOERROR);
    Sleep(50);
    recorded_count = 0;
    CHECK(mciSendCommandA(notice_id, MCI_PAUSE, 0, 0) == MMSYSERR_NOERROR);
    Sleep(50);
    CHECK(!has_recorded(MM_MCINOTIFY));
    CHECK(mciSendCommandA(notice_id, MCI_RESUME, 0, 0) == MMSYSERR_NOERROR);
    CHECK(pump_message(MM_MCINOTIFY, (LPARAM)notice_id, &mw, &ml, 500) && mw == MCI_NOTIFY_SUCCESSFUL);
    CHECK(mciSendStringA("seek notice to start", text, sizeof text, NULL) == MMSYSERR_NOERROR);
    CHECK(mciSendCommandA(notice_id, MCI_PLAY, MCI_NOTIFY, (DWORD_PTR)(UINT_PTR)&notify_play) == MMSYSERR_NOERROR);
    Sleep(50);
    recorded_count = 0;
    CHECK(mciSendCommandA(notice_id, MCI_STOP, 0, 0) == MMSYSERR_NOERROR);
    CHECK(pump_message(MM_MCINOTIFY, (LPARAM)notice_id, &mw, &ml, 300) && mw == MCI_NOTIFY_ABORTED);

    /* MCI_WAIT and MCI_NOTIFY cannot be combined, and seek/status can notify too. */
    CHECK(mciSendCommandA(notice_id, MCI_PLAY, MCI_WAIT | MCI_NOTIFY, (DWORD_PTR)(UINT_PTR)&notify_play) == MCIERR_FLAGS_NOT_COMPATIBLE);
    CHECK(mciSendStringA("play notice wait notify", text, sizeof text, (HWND)test_window) == MCIERR_FLAGS_NOT_COMPATIBLE);
    CHECK(mciGetErrorStringA(MCIERR_FLAGS_NOT_COMPATIBLE, text, sizeof text) && text[0]);
    MCI_SEEK_PARMS notify_seek = {0};
    notify_seek.dwCallback = (DWORD_PTR)(UINT_PTR)test_window;
    CHECK(mciSendCommandA(notice_id, MCI_SEEK, MCI_SEEK_TO_START | MCI_NOTIFY, (DWORD_PTR)(UINT_PTR)&notify_seek) == MMSYSERR_NOERROR);
    CHECK(pump_message(MM_MCINOTIFY, (LPARAM)notice_id, &mw, &ml, 300) && mw == MCI_NOTIFY_SUCCESSFUL);
    CHECK(mciSendStringA("set notice time format bytes notify", text, sizeof text, (HWND)test_window) == MMSYSERR_NOERROR);
    CHECK(pump_message(MM_MCINOTIFY, (LPARAM)notice_id, &mw, &ml, 300) && mw == MCI_NOTIFY_SUCCESSFUL);
    CHECK(mciSendStringA("set notice time format milliseconds", text, sizeof text, NULL) == MMSYSERR_NOERROR);
    CHECK(mciSendStringA("status notice length notify", text, sizeof text, (HWND)test_window) == MMSYSERR_NOERROR && atoi(text) == 300);
    CHECK(pump_message(MM_MCINOTIFY, (LPARAM)notice_id, &mw, &ml, 300) && mw == MCI_NOTIFY_SUCCESSFUL);
    CHECK(mciSendStringA("info notice product", text, sizeof text, NULL) == MMSYSERR_NOERROR && text[0]);
    CHECK(mciSendStringA("info notice file", text, sizeof text, NULL) == MMSYSERR_NOERROR && strstr(text, "sound_test.wav"));
    CHECK(mciSendStringA("set notice audio left off", text, sizeof text, NULL) == MMSYSERR_NOERROR);
    CHECK(mciSendStringA("set notice audio all on", text, sizeof text, NULL) == MMSYSERR_NOERROR);
    CHECK(mciSendStringA("close notice", text, sizeof text, NULL) == MMSYSERR_NOERROR);

    /* Exclusive share semantics for files opened as waveaudio. */
    CHECK(mciSendStringA("open \"sound_test.wav\" type waveaudio alias one", text, sizeof text, NULL) == MMSYSERR_NOERROR);
    CHECK(mciSendStringA("open \"sound_test.wav\" type waveaudio alias two", text, sizeof text, NULL) == MCIERR_MUST_USE_SHAREABLE);
    CHECK(mciSendStringA("close one", text, sizeof text, NULL) == MMSYSERR_NOERROR);
    CHECK(mciSendStringA("open \"sound_test.wav\" type waveaudio shareable alias one", text, sizeof text, NULL) == MMSYSERR_NOERROR);
    CHECK(mciSendStringA("open \"sound_test.wav\" type waveaudio shareable alias two", text, sizeof text, NULL) == MMSYSERR_NOERROR);
    CHECK(mciSendStringA("open \"sound_test.wav\" type waveaudio alias three", text, sizeof text, NULL) == MCIERR_MUST_USE_SHAREABLE);
    CHECK(mciSendStringA("close all", text, sizeof text, NULL) == MMSYSERR_NOERROR);
    CHECK(mciGetDeviceIDA("one") == 0 && mciGetDeviceIDA("two") == 0);

    /* Device types without a kit decoder report MCIERR_DEVICE_NOT_INSTALLED. */
    CHECK(mciSendStringA("open \"clip.avi\" type avivideo", text, sizeof text, NULL) == MCIERR_DEVICE_NOT_INSTALLED);
    CHECK(mciSendStringA("open \"clip.avi\" type digitalvideo", text, sizeof text, NULL) == MCIERR_DEVICE_NOT_INSTALLED);
    CHECK(mciSendStringA("open \"song.mid\" type sequencer", text, sizeof text, NULL) == MCIERR_DEVICE_NOT_INSTALLED);
    MCI_OPEN_PARMSA video = {0};
    video.lpstrDeviceType = (LPCSTR)(UINT_PTR)MCI_DEVTYPE_DIGITAL_VIDEO;
    video.lpstrElementName = "clip.avi";
    CHECK(mciSendCommandA(0, MCI_OPEN, MCI_OPEN_TYPE | MCI_OPEN_TYPE_ID | MCI_OPEN_ELEMENT, (DWORD_PTR)(UINT_PTR)&video) == MCIERR_DEVICE_NOT_INSTALLED);
    CHECK(mciSendStringA("open \"lost.wav\" type waveaudio alias missing", text, sizeof text, NULL) == MCIERR_FILE_NOT_FOUND);
}

int main(void)
{
    static BYTE a[200000], b[200000], broken[64];
    SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "disk", SDL_HINT_OVERRIDE); /* the test runner asks for "dummy" */
    SDL_SetHint(SDL_HINT_AUDIO_DISK_OUTPUT_FILE, output);
    SDL_SetHint(SDL_HINT_AUDIO_FORMAT, "S16");
    SDL_SetHint(SDL_HINT_AUDIO_CHANNELS, "2");
    CHECK(SDL_Init(SDL_INIT_VIDEO));
    test_window = make_sound_window();
    CHECK(test_window != NULL);
    make_wav(a, 4000, 200);
    size_t size = make_wav(b, 9000, 300);
    FILE *file = fopen("sound_test.wav", "wb");
    fwrite(b, 1, size, file);
    fclose(file);

    /* SND_SYNC comes back when the sound is over. */
    DWORD start = GetTickCount();
    CHECK(PlaySoundA((LPCSTR)a, NULL, SND_MEMORY));
    DWORD took = GetTickCount() - start;
    CHECK(took >= 150 && took < 1000);
    Sleep(60);
    int first = played(4000);
    CHECK(first >= 199 && first <= 201);

    /* SND_ASYNC comes back at once, SND_NOSTOP leaves a playing sound alone, and a new sound replaces the old. */
    start = GetTickCount();
    CHECK(PlaySound(".\\sound_test.wav", NULL, SND_FILENAME | SND_ASYNC));
    CHECK(GetTickCount() - start < 150);
    CHECK(!PlaySoundA((LPCSTR)a, NULL, SND_MEMORY | SND_ASYNC | SND_NOSTOP));
    Sleep(100);
    CHECK(PlaySoundA((LPCSTR)a, NULL, SND_MEMORY | SND_ASYNC));
    Sleep(350);
    CHECK(played(9000) >= 50 && played(9000) < 280);
    CHECK(played(4000) >= first + 199 && played(4000) <= first + 201);
    CHECK(PlaySoundA((LPCSTR)a, NULL, SND_MEMORY | SND_NOSTOP));

    /* SND_LOOP goes on until NULL stops it. */
    int before = played(9000);
    CHECK(sndPlaySoundA("sound_test.wav", SND_ASYNC | SND_LOOP | SND_NODEFAULT));
    Sleep(800);
    CHECK(PlaySoundA(NULL, NULL, 0));
    Sleep(60);
    int looped = played(9000) - before;
    CHECK(looped > 500 && looped < 1000);
    Sleep(150);
    CHECK(played(9000) - before == looped);

    CHECK(!PlaySoundA("missing.wav", NULL, SND_FILENAME | SND_NODEFAULT));
    CHECK(!PlaySoundA("missing", NULL, SND_RESOURCE | SND_ASYNC));
    CHECK(!PlaySoundA((LPCSTR)broken, NULL, SND_MEMORY));
    CHECK(!PlaySoundA("SystemExclamation", NULL, SND_ALIAS));

    wave_out_tests();
    format_tests();
    loop_tests();
    callback_tests(test_window);
    wavein_error_tests();
    mci_tests();
    DestroyWindow(test_window);
    return failures;
}
