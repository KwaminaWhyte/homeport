/* PlaySound through SDL's "disk" audio driver, which writes the samples to a file and plays nothing. */
#include <windows.h>
#include <mmsystem.h>
#include <SDL3/SDL.h>
#include <stdio.h>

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

int main(void)
{
    static BYTE a[200000], b[200000], broken[64];
    SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "disk", SDL_HINT_OVERRIDE); /* the test runner asks for "dummy" */
    SDL_SetHint(SDL_HINT_AUDIO_DISK_OUTPUT_FILE, output);
    SDL_SetHint(SDL_HINT_AUDIO_FORMAT, "S16");
    SDL_SetHint(SDL_HINT_AUDIO_CHANNELS, "2");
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
    return failures;
}
