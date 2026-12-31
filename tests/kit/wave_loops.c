/* waveOut's queue: loops whose end comes late, a reset inside a loop, buffers that end inside a sample frame, and empty ones. SDL's
 * "disk" driver writes what is played to a file, so that the order and the length can be read there. */
#include <windows.h>
#include <mmsystem.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char kit_program_name[] = "wave-loops";
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

enum { RATE = 44100, PART = RATE / 10, LEVELS = 3 };
static const char output[] = "wave_loops.raw";
static int16_t part[LEVELS][PART]; /* a tenth of a second each, at one level */
static const int16_t level[LEVELS] = {3000, 6000, 12000};

/* Which levels were played since `from`, as letters: "abc" when each came once. Another level is '?', and `frames` counts the known ones. */
static size_t heard(char *text, size_t size, size_t from, int *frames)
{
    size_t bytes = 0, length = 0;
    int16_t *data = SDL_LoadFile(output, &bytes);
    int counted = 0, run = 0;
    char last = 0;
    for (size_t i = from; data && i + 1 < bytes / 2; i += 2) {
        char now = data[i] == data[i + 1] ? 0 : '?';
        for (int k = 0; !now && k < LEVELS; ++k) if (abs(data[i] - level[k]) < 8) now = (char)('a' + k);
        if (now && now != '?') ++counted;
        run = now == last ? run + 1 : 1, last = now;
        if (run == 64 && now && length + 1 < size) text[length++] = now;
    }
    text[length] = 0;
    if (frames) *frames = counted;
    SDL_free(data);
    return bytes / 2 & ~(size_t)1;
}
static size_t now_at(void)
{
    char text[64];
    return heard(text, sizeof text, 0, NULL);
}
static int done(const WAVEHDR *header, int milliseconds)
{
    for (; milliseconds > 0 && !(header->dwFlags & WHDR_DONE); milliseconds -= 5) Sleep(5);
    return header->dwFlags & WHDR_DONE && !(header->dwFlags & WHDR_INQUEUE);
}
static HWAVEOUT open_wave(WORD channels, WORD bits)
{
    HWAVEOUT out = NULL;
    const WORD block = (WORD)(channels * bits / 8);
    const WAVEFORMATEX format = {WAVE_FORMAT_PCM, channels, RATE, (DWORD)RATE * block, block, bits, 0};
    CHECK(waveOutOpen(&out, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR);
    return out;
}
static void queue(HWAVEOUT out, WAVEHDR *header, const void *data, size_t bytes, DWORD flags, DWORD loops)
{
    *header = (WAVEHDR){.lpData = (LPSTR)(uintptr_t)data, .dwBufferLength = (DWORD)bytes, .dwLoops = loops};
    CHECK(waveOutPrepareHeader(out, header, sizeof *header) == MMSYSERR_NOERROR);
    header->dwFlags |= flags;
    CHECK(waveOutWrite(out, header, sizeof *header) == MMSYSERR_NOERROR);
}
static void close_wave(HWAVEOUT out)
{
    CHECK(waveOutReset(out) == MMSYSERR_NOERROR && waveOutClose(out) == MMSYSERR_NOERROR);
    Sleep(60);
}

/* The end of a loop is queued after its start began to play, or after it had run out. */
static void late_end(int wait)
{
    char text[64];
    int frames;
    WAVEHDR one, two, three, after;
    HWAVEOUT out = open_wave(1, 16);
    const size_t from = now_at();
    queue(out, &one, part[0], sizeof part[0], WHDR_BEGINLOOP, 3);
    Sleep((DWORD)wait);
    CHECK(!(one.dwFlags & WHDR_DONE)); /* it is needed again */
    queue(out, &two, part[1], sizeof part[1], 0, 0);
    queue(out, &three, part[2], sizeof part[2], WHDR_ENDLOOP, 0);
    queue(out, &after, part[0], sizeof part[0], 0, 0);
    CHECK(done(&after, 3000) && one.dwFlags & WHDR_DONE && two.dwFlags & WHDR_DONE && three.dwFlags & WHDR_DONE);
    Sleep(80);
    heard(text, sizeof text, from, &frames);
    CHECK(!strcmp(text, "abcabcabca"));
    CHECK(frames > 10 * PART - 100 && frames <= 10 * PART);
    if (failures) fprintf(stderr, "late by %d ms: \"%s\", %d frames\n", wait, text, frames);
    close_wave(out);
}

static void reset_inside(void)
{
    char text[64];
    WAVEHDR one, two, again;
    HWAVEOUT out = open_wave(1, 16);
    queue(out, &one, part[0], sizeof part[0], WHDR_BEGINLOOP, INFINITE);
    queue(out, &two, part[1], sizeof part[1], WHDR_ENDLOOP, 0);
    Sleep(150); /* in the second one */
    CHECK(waveOutReset(out) == MMSYSERR_NOERROR);
    CHECK(one.dwFlags & WHDR_DONE && !(one.dwFlags & WHDR_INQUEUE) && two.dwFlags & WHDR_DONE && !(two.dwFlags & WHDR_INQUEUE));
    CHECK(waveOutUnprepareHeader(out, &one, sizeof one) == MMSYSERR_NOERROR);
    Sleep(60);
    const size_t from = now_at();
    queue(out, &again, part[2], sizeof part[2], 0, 0); /* and it plays on, without the loop */
    CHECK(done(&again, 1000));
    Sleep(80);
    heard(text, sizeof text, from, NULL);
    CHECK(!strcmp(text, "c"));
    close_wave(out);
}

/* A loop that nobody ends is let go by waveOutBreakLoop, and one without a count is no loop. */
static void no_end(void)
{
    WAVEHDR one, two;
    HWAVEOUT out = open_wave(1, 16);
    queue(out, &one, part[0], sizeof part[0], WHDR_BEGINLOOP, 5);
    Sleep(180);
    CHECK(!(one.dwFlags & WHDR_DONE));
    CHECK(waveOutBreakLoop(out) == MMSYSERR_NOERROR && done(&one, 300));
    queue(out, &two, part[1], sizeof part[1], WHDR_BEGINLOOP, 1);
    CHECK(done(&two, 1000));
    CHECK(waveOutClose(out) == MMSYSERR_NOERROR);
    Sleep(60);
}

/* Two buffers that meet inside a frame: nothing is lost there, and left and right do not change places. */
static void split_frames(WORD bits)
{
    enum { FRAMES = PART * 2 };
    const size_t sample = bits / 8, whole = FRAMES * 2 * sample, first = whole / 2 + sample + (bits == 24 ? 1 : 0);
    char text[64];
    int frames;
    WAVEHDR one, two;
    BYTE *data = calloc(1, whole);
    for (size_t i = 0; i < FRAMES * 2; ++i) memcpy(data + i * sample + sample - 2, &level[i / 2 < FRAMES / 2 ? 0 : 1], 2);
    HWAVEOUT out = open_wave(2, bits);
    const size_t from = now_at();
    queue(out, &one, data, first, 0, 0);
    queue(out, &two, data + first, whole - first, 0, 0);
    CHECK(done(&one, 1000) && done(&two, 1000));
    Sleep(80);
    heard(text, sizeof text, from, &frames);
    CHECK(!strcmp(text, "ab"));
    CHECK(frames == FRAMES);
    if (failures) fprintf(stderr, "%d bits: \"%s\", %d frames of %d\n", bits, text, frames, FRAMES);
    MMTIME position = {.wType = TIME_BYTES};
    CHECK(waveOutGetPosition(out, &position, sizeof position) == MMSYSERR_NOERROR && position.u.cb == whole);
    close_wave(out);
    free(data);
}

static void empty_ones(void)
{
    WAVEHDR one, empty, loop;
    HWAVEOUT out = open_wave(1, 16);
    queue(out, &one, part[0], sizeof part[0], 0, 0);
    queue(out, &empty, part[1], 0, 0, 0);
    CHECK(!(empty.dwFlags & WHDR_DONE)); /* in its turn */
    CHECK(done(&one, 1000) && done(&empty, 200));
    queue(out, &loop, part[1], 0, WHDR_BEGINLOOP | WHDR_ENDLOOP, INFINITE); /* must not hang */
    CHECK(done(&loop, 500));
    close_wave(out);
}

int main(void)
{
    remove(output);
    SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "SDL_AUDIO_DRIVER", "disk", true);
    SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "SDL_AUDIO_DISK_OUTPUT_FILE", output, true);
    for (int k = 0; k < LEVELS; ++k) for (int i = 0; i < PART; ++i) part[k][i] = level[k];
    late_end(30);
    late_end(220);
    reset_inside();
    no_end();
    split_frames(16);
    split_frames(24);
    empty_ones();
    fprintf(stderr, failures ? "%d checks failed\n" : "every buffer was played in its turn\n", failures);
    return failures != 0;
}
