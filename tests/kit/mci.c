/* MCI as sound: waves with their format, recording, deleting and saving; the sequencer; a disc of a cue sheet and one of single files; and
 * sound files through "mpegvideo". What is played is measured for its pitch and its length. */
#include <windows.h>
#include <mmsystem.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#include "heard.h"

const char kit_program_name[] = "mci-test";
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)
#define input "mci_input.raw"
static const char output[] = "mci_test.raw";
static HWND window;
static char answer[256];

static bool near_to(double a, double b, double off)
{
    if (fabs(a - b) <= off) return true;
    return fprintf(stderr, "%f is not near %f\n", a, b), false;
}
static MCIERROR mci(const char *command)
{
    const MCIERROR error = mciSendStringA(command, answer, sizeof answer, window);
    if (error) fprintf(stderr, "\"%s\": %u\n", command, error);
    return error;
}
static MCIERROR fails(const char *command) { return mciSendStringA(command, answer, sizeof answer, window); }
static bool says(const char *command, const char *expected)
{
    if (mci(command)) return false;
    if (!strcmp(answer, expected)) return true;
    return fprintf(stderr, "\"%s\": \"%s\" and not \"%s\"\n", command, answer, expected), false;
}
static int notices(WPARAM kind) /* those that came, all of this kind */
{
    int count = 0;
    MSG message;
    Sleep(50);
    while (PeekMessageA(&message, window, MM_MCINOTIFY, MM_MCINOTIFY, PM_REMOVE)) count += message.wParam == kind ? 1 : 100;
    return count;
}

static void put(FILE *f, uint32_t value, int bytes) { while (bytes--) fputc((int)(value & 255), f), value >>= 8; }
static int16_t tone(double hz, int i) { return (int16_t)lround(8000 * sin(2 * SDL_PI_D * hz * i / 44100)); }
static void write_wave(const char *name, double hz, int frames, int channels)
{
    FILE *f = fopen(name, "wb");
    fputs("RIFF", f), put(f, 36 + (uint32_t)(frames * channels * 2), 4), fputs("WAVEfmt ", f), put(f, 16, 4), put(f, 1, 2), put(f, (uint32_t)channels, 2);
    put(f, 44100, 4), put(f, (uint32_t)(44100 * channels * 2), 4), put(f, (uint32_t)channels * 2, 2), put(f, 16, 2), fputs("data", f), put(f, (uint32_t)(frames * channels * 2), 4);
    for (int i = 0; i < frames; ++i) for (int c = 0; c < channels; ++c) put(f, (uint16_t)tone(hz, i), 2);
    fclose(f);
}
static Heard after(int from, int ms) /* the recording from there on, that much later */
{
    Sleep((DWORD)ms);
    return heard_since(output, from);
}
/* One sound of this pitch and length since then. */
static bool one_sound(int from, int wait, double hz, double seconds)
{
    double starts[4] = {0}, end = 0;
    Heard h = after(from, wait);
    const int count = heard_starts(&h, 300, starts, 4);
    for (int i = 0; i < h.frames; ++i) if (abs(h.data[i * 2]) >= 300) end = (double)i / HEARD_RATE;
    const double pitch = count ? heard_pitch(&h, starts[0] + 0.05, starts[0] + (seconds > 0.4 ? 0.3 : seconds - 0.05)) : 0;
    free(h.data);
    return count == 1 && near_to(pitch, hz, hz / 200) && near_to(end - starts[0], seconds, 0.02);
}

static void test_waves(void)
{
    write_wave("tone 440.wav", 440, 22050, 1);
    CHECK(!mci("open \"tone 440.wav\" type waveaudio alias one wait"));
    CHECK(says("status one length", "500") && says("status one mode", "stopped") && says("status one time format", "milliseconds"));
    CHECK(says("status one samplespersec", "44100") && says("status one bitspersample wait", "16") && says("status one \"format tag\"", "pcm"));
    CHECK(says("status one length track 1", "500") && says("status one number of tracks", "1") && says("capability one can record", "true"));
    int from = heard_frames(output);
    CHECK(!mci("play one notify") && says("status one mode", "playing"));
    CHECK(one_sound(from, 900, 440, 0.5));
    CHECK(notices(MCI_NOTIFY_SUCCESSFUL) == 1 && says("status one position", "500") && says("status one mode", "stopped"));
    from = heard_frames(output);
    CHECK(!mci("set one time format samples") && !mci("PLAY one from 4410 to 17640 WAIT"));
    CHECK(one_sound(from, 400, 440, 0.3) && says("status one position", "17640"));
    CHECK(!mci("set one time format ms") && fails("play one from 501") == MCIERR_OUTOFRANGE);
    CHECK(!mci("play one from 0 notify") && !mci("play one from 100 notify") && notices(MCI_NOTIFY_SUPERSEDED) == 1);
    CHECK(!mci("stop one") && notices(MCI_NOTIFY_ABORTED) == 1);
    CHECK(fails("open \"tone 440.wav\" alias one") == MCIERR_DUPLICATE_ALIAS);
    CHECK(fails("set one bitspersample 8") == MCIERR_NONAPPLICABLE_FUNCTION); /* it has sound in it */
    CHECK(says("sysinfo waveaudio quantity open", "1") && says("sysinfo all name 1 open", "one"));
    CHECK(!mci("close one") && fails("status one mode") == MCIERR_INVALID_DEVICE_NAME);

    from = heard_frames(output); /* a file that nobody opened */
    CHECK(!mci("play \"tone 440.wav\"") && one_sound(from, 900, 440, 0.5));
    CHECK(says("sysinfo all quantity open", "0"));

    WCHAR wide[64], got[64];
    MultiByteToWideChar(CP_ACP, 0, "open \"tone 440.wav\" alias two", -1, wide, 64);
    CHECK(!mciSendStringW(wide, got, 64, NULL));
    MCI_STATUS_PARMS status = {.dwItem = MCI_STATUS_LENGTH};
    MultiByteToWideChar(CP_ACP, 0, "TWO", -1, wide, 64);
    CHECK(!mciSendCommandW(mciGetDeviceIDW(wide), MCI_STATUS, MCI_STATUS_ITEM, (DWORD_PTR)&status) && status.dwReturn == 500);
    CHECK(!mci("close all wait"));
}

static void test_recording(void)
{
    CHECK(waveInGetNumDevs() == 1);
    CHECK(fails("open new type waveaudio") == MCIERR_NEW_REQUIRES_ALIAS);
    CHECK(!mci("open new type waveaudio alias rec buffer 4"));
    CHECK(says("status rec bitspersample", "8") && says("status rec samplespersec", "11025") && says("status rec channels", "1") && says("status rec length", "0"));
    CHECK(!mci("set rec time format ms bitspersample 16 channels 1 samplespersec 22050"));
    CHECK(says("status rec alignment", "2") && says("status rec bytespersec", "44100"));
    CHECK(!mci("record rec to 600 notify") && says("status rec mode", "recording"));
    Sleep(1000);
    CHECK(says("status rec mode", "stopped") && says("status rec length", "600") && notices(MCI_NOTIFY_SUCCESSFUL) == 1);
    CHECK(!mci("seek rec to start") && !mci("record rec overwrite"));
    Sleep(300);
    CHECK(!mci("stop rec") && says("status rec length", "600"));
    CHECK(!mci("delete rec from 0 to 200") && says("status rec length", "400"));
    int from = heard_frames(output);
    CHECK(!mci("play rec from 0") && one_sound(from, 800, 330, 0.4)); /* what is in the input */
    CHECK(fails("save rec") == MCIERR_UNNAMED_RESOURCE && !mci("save rec \"what was heard.wav\"") && !mci("close rec"));
    CHECK(!mci("open \"what was heard.wav\" alias again") && says("status again length", "400") && says("status again samplespersec", "22050") && !mci("close again"));

    HWAVEIN in = NULL; /* the same without MCI */
    WAVEFORMATEX format = {WAVE_FORMAT_PCM, 1, 44100, 88200, 2, 16, 0};
    static int16_t part[2][11025];
    WAVEHDR headers[2] = {{.lpData = (LPSTR)part[0], .dwBufferLength = sizeof part[0]}, {.lpData = (LPSTR)part[1], .dwBufferLength = sizeof part[1]}};
    CHECK(!waveInOpen(&in, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL));
    for (int i = 0; i < 2; ++i) CHECK(!waveInPrepareHeader(in, &headers[i], sizeof headers[i]) && !waveInAddBuffer(in, &headers[i], sizeof headers[i]));
    CHECK(!waveInStart(in));
    Sleep(800);
    CHECK(headers[0].dwFlags & WHDR_DONE && headers[1].dwFlags & WHDR_DONE && headers[1].dwBytesRecorded == sizeof part[1]);
    int crossings = 0;
    for (int i = 1; i < 11025; ++i) crossings += part[1][i - 1] < 0 && part[1][i] >= 0;
    CHECK(near_to(crossings * 4, 330, 5));
    CHECK(!waveInReset(in) && !waveInUnprepareHeader(in, &headers[0], sizeof headers[0]) && !waveInUnprepareHeader(in, &headers[1], sizeof headers[1]) && !waveInClose(in));
}

static void test_sequencer(void)
{
    static const uint8_t song[] = {
        'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96, 'M', 'T', 'r', 'k', 0, 0, 0, 42,
        0, 0xff, 0x51, 3, 7, 0xa1, 0x20, 0, 0xc0, 80, 0, 0xb0, 91, 0, /* 120 beats a minute, a square wave, no reverb */
        0, 0x90, 69, 100, 96, 0x80, 69, 0, /* a quarter note, and one of a quarter's rest */
        96, 0x90, 76, 100, 96, 0x80, 76, 0, 96, 0xb0, 91, 0, 0, 0xff, 0x2f, 0};
    FILE *f = fopen("song.mid", "wb");
    fwrite(song, 1, sizeof song, f), fclose(f);
    CHECK(!mci("open song.mid type sequencer alias music"));
    CHECK(says("status music time format", "song pointer") && says("status music length", "16") && says("status music division type", "PPQN"));
    CHECK(says("status music tempo", "120") && says("status music port", "mapper") && !mci("set music time format ms") && says("status music length", "2000"));
    int from = heard_frames(output);
    double starts[4] = {0};
    CHECK(!mci("play music notify"));
    Heard h = after(from, 2500);
    CHECK(heard_starts(&h, 250, starts, 4) == 2 && near_to(starts[1] - starts[0], 1, 0.02));
    CHECK(near_to(heard_pitch(&h, starts[0] + 0.1, starts[0] + 0.4), 440, 3) && near_to(heard_pitch(&h, starts[1] + 0.1, starts[1] + 0.4), 659.3, 5));
    free(h.data);
    CHECK(notices(MCI_NOTIFY_SUCCESSFUL) == 1);
    from = heard_frames(output);
    CHECK(!mci("set music time format song pointer") && !mci("set music tempo 240") && says("status music tempo", "240") && !mci("play music from 8"));
    h = after(from, 1000); /* the second note at twice the speed, and still in its pitch */
    CHECK(heard_starts(&h, 250, starts, 4) == 1 && near_to(heard_pitch(&h, starts[0] + 0.05, starts[0] + 0.2), 659.3, 5));
    CHECK(heard_level(&h, 0, starts[0] + 0.05, starts[0] + 0.2) > 5 * heard_level(&h, 0, starts[0] + 0.4, starts[0] + 0.5));
    free(h.data);
    CHECK(says("status music position", "16") && !mci("close music"));
}

/* A disc: a second of data, 440 Hz for a second, 660 Hz for half a second. */
static void test_disc(void)
{
    CHECK(fails("open cdaudio") == MCIERR_DEVICE_NOT_INSTALLED && says("sysinfo cdaudio quantity", "0"));
    FILE *f = fopen("game disc.bin", "wb");
    for (int i = 0; i < 75 * 2352; ++i) fputc(0x55, f); /* data must not be heard */
    for (int i = 0; i < 44100 * 3 / 2; ++i) {
        const uint16_t sample = (uint16_t)tone(i < 44100 ? 440 : 660, i);
        put(f, sample | (uint32_t)sample << 16, 4);
    }
    fclose(f);
    f = fopen("game.cue", "wb");
    fputs("REM made for a test\r\nFILE \"game disc.bin\" BINARY\r\n  TRACK 01 MODE1/2352\r\n    INDEX 01 00:00:00\r\n  TRACK 02 AUDIO\r\n    INDEX 01 00:01:00\r\n"
          "  TRACK 03 AUDIO\r\n    INDEX 00 00:01:74\r\n    INDEX 01 00:02:00\r\n", f);
    fclose(f);
    CHECK(!mci("open cdaudio") && says("status cdaudio number of tracks", "3") && says("status cdaudio media present", "true"));
    CHECK(says("status cdaudio time format", "msf") && says("status cdaudio length", "00:02:37") && says("status cdaudio length track 3", "00:00:37"));
    CHECK(says("status cdaudio position track 2", "00:03:00") && says("status cdaudio type track 1", "other") && says("status cdaudio type track 2", "audio"));
    CHECK(!mci("set cdaudio time format tmsf") && says("status cdaudio position", "01:00:00:00"));
    int from = heard_frames(output);
    CHECK(!mci("play cdaudio from 2 to 3 notify") && one_sound(from, 1500, 440, 1) && notices(MCI_NOTIFY_SUCCESSFUL) == 1);
    CHECK(says("status cdaudio current track", "3") && fails("play cdaudio from 4") == MCIERR_OUTOFRANGE);
    from = heard_frames(output);
    CHECK(!mci("play cdaudio from 3:0:0:10") && one_sound(from, 900, 660, 0.36)); /* 27 of 75 parts of a second */
    MCI_OPEN_PARMSA open = {.lpstrDeviceType = (LPCSTR)(uintptr_t)MCI_DEVTYPE_CD_AUDIO}; /* as SDL 1.2 does */
    CHECK(!mci("close cdaudio") && !mciSendCommandA(0, MCI_OPEN, MCI_OPEN_TYPE | MCI_OPEN_TYPE_ID, (DWORD_PTR)&open) && open.wDeviceID);
    CHECK(!mciSendCommandA(open.wDeviceID, MCI_CLOSE, 0, 0));
    remove("game.cue"), remove("game disc.bin");

    mkdir("cdaudio", 0755);
    write_wave("cdaudio/Track02.wav", 550, 22050, 2); /* as the disc has it */
    write_wave("cdaudio/Track03.wav", 770, 22050, 1); /* macOS turns it into what the disc has */
    CHECK(!mci("open cdaudio alias cd") && !mci("set cd time format tmsf") && says("status cd number of tracks", "3") && says("status cd length track 3", "00:00:38"));
    from = heard_frames(output);
    CHECK(!mci("play cd from 2 to 3") && one_sound(from, 900, 550, 0.507)); /* whole disc frames */
#ifdef __APPLE__
    from = heard_frames(output);
    CHECK(!mci("play cd from 3") && one_sound(from, 900, 770, 0.5));
#endif
    CHECK(!mci("close cd"));
    remove("cdaudio/Track02.wav"), remove("cdaudio/Track03.wav"), rmdir("cdaudio");
}

static void test_digital(void)
{
#ifdef __APPLE__
    write_wave("speech.wav", 500, 22050, 1);
    CHECK(!mci("open speech.wav type mpegvideo alias film") && says("status film length", "500") && says("capability film device type", "digitalvideo"));
    int from = heard_frames(output);
    CHECK(!mci("play film wait") && one_sound(from, 500, 500, 0.5) && says("status film position", "500"));
    from = heard_frames(output);
    CHECK(!mci("play film from 100 to 300 wait") && one_sound(from, 500, 500, 0.2) && says("status film position", "300"));
    CHECK(!mci("setaudio film volume to 250") && says("status film volume", "250") && fails("setaudio film volume to 1001") == MCIERR_OUTOFRANGE);
    from = heard_frames(output);
    CHECK(!mci("play film from 0 wait"));
    Heard h = after(from, 300);
    double start = 0;
    CHECK(heard_starts(&h, 300, &start, 1) == 1 && near_to(heard_level(&h, 0, start + 0.1, start + 0.4), 8000 / sqrt(2) / 4, 60));
    free(h.data);
    CHECK(!mci("play film from 0") && !mci("pause film") && says("status film mode", "paused") && !mci("resume film") && !mci("close film"));
#endif
    CHECK(!mci("open song.mid type mpegvideo alias film") && says("status film length", "2000") && !mci("close film"));
    CHECK(fails("open nothing.mp3 type mpegvideo") == MCIERR_FILE_NOT_FOUND && fails("open \"mci_test.raw\"") == MCIERR_EXTENSION_NOT_FOUND);
    CHECK(fails("open \"tone 440.wav alias x") == MCIERR_NO_CLOSING_QUOTE && fails("dance") == MCIERR_UNRECOGNIZED_COMMAND && fails("play") == MCIERR_MISSING_DEVICE_NAME);
}

int main(void)
{
    mkdir("mci_files", 0755); /* in the folder that ctest runs this in */
    if (chdir("mci_files")) return 1;
    remove(output); /* of the last run */
    FILE *f = fopen(input, "wb"); /* what the microphone hears: 16-bit mono */
    for (int i = 0; i < 44100 * 20; ++i) put(f, (uint16_t)tone(330, i), 2);
    fclose(f);
    SDL_Environment *all = SDL_GetEnvironment(); /* before a hint, which loses to what ctest sets */
    SDL_SetEnvironmentVariable(all, "SDL_AUDIO_DRIVER", "disk", true);
    SDL_SetEnvironmentVariable(all, "SDL_VIDEO_DRIVER", "dummy", true);
    SDL_SetEnvironmentVariable(all, "SDL_AUDIO_DISK_OUTPUT_FILE", output, true);
    SDL_SetEnvironmentVariable(all, "SDL_AUDIO_DISK_INPUT_FILE", input, true);
    setenv("SDL_AUDIO_DISK_INPUT_FILE", input, 1);
    WNDCLASSA kind = {.lpfnWndProc = DefWindowProcA, .lpszClassName = "mci"};
    RegisterClassA(&kind);
    window = CreateWindowExA(0, "mci", "mci", WS_OVERLAPPED, 0, 0, 100, 100, NULL, NULL, NULL, NULL);
    CHECK(window != NULL);
    test_waves();
    test_recording();
    test_sequencer();
    test_disc();
    test_digital();
    static const char *const files[] = {input, "tone 440.wav", "what was heard.wav", "song.mid", "speech.wav"};
    for (size_t i = 0; i < sizeof files / sizeof *files && !failures; ++i) remove(files[i]);
    return failures != 0;
}
