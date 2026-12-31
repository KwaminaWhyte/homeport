/* What a test played into the file of SDL's "disk" driver: 16-bit stereo at 44100. */
#ifndef TEST_HEARD_H
#define TEST_HEARD_H

#include <SDL3/SDL.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

enum { HEARD_RATE = 44100 };
typedef struct Heard { int16_t *data; int frames; } Heard; /* left and right by turns */

static inline Heard heard_since(const char *file, int first)
{
    size_t bytes = 0;
    int16_t *all = (int16_t *)SDL_LoadFile(file, &bytes);
    Heard h = {NULL, (int)(bytes / 4) - first};
    if (!all || h.frames <= 0) {
        SDL_free(all);
        h.data = NULL, h.frames = 0;
        return h;
    }
    h.data = (int16_t *)malloc((size_t)h.frames * 4);
    SDL_memcpy(h.data, all + first * 2, (size_t)h.frames * 4);
    SDL_free(all);
    return h;
}
static inline int heard_frames(const char *file)
{
    SDL_PathInfo info;
    return SDL_GetPathInfo(file, &info) ? (int)(info.size / 4) : 0;
}
/* The root of the mean square of one side (0, 1) between two moments in seconds. */
static inline double heard_level(const Heard *h, int side, double from, double to)
{
    double sum = 0;
    int count = 0;
    for (int i = (int)(from * HEARD_RATE); i < (int)(to * HEARD_RATE) && i < h->frames; ++i, ++count) sum += (double)h->data[i * 2 + side] * h->data[i * 2 + side];
    return count ? sqrt(sum / count) : 0;
}
/* The pitch in Hz between two moments, by how far the sound must be moved to fit on itself: 0 when there is none. */
static inline double heard_pitch(const Heard *h, double from, double to)
{
    const int first = (int)(from * HEARD_RATE), last = (int)(to * HEARD_RATE), least = HEARD_RATE / 2000, most = HEARD_RATE / 60;
    double fit[HEARD_RATE / 60 + 2] = {0}, best = 0;
    if (last > h->frames || last - first < 3 * most) return 0;
    for (int move = least; move <= most + 1; ++move) {
        double same = 0, one = 1, two = 1;
        for (int i = first; i + move < last; ++i) {
            const double a = h->data[i * 2], b = h->data[(i + move) * 2];
            same += a * b, one += a * a, two += b * b;
        }
        fit[move] = same / sqrt(one * two), best = fmax(best, fit[move]);
    }
    if (best < 0.8) return 0;
    for (int move = least + 1; move <= most; ++move) {
        if (fit[move] < best * 0.97 || fit[move] < fit[move - 1] || fit[move] < fit[move + 1]) continue;
        const double curve = fit[move - 1] - 2 * fit[move] + fit[move + 1]; /* the top lies between whole samples */
        return HEARD_RATE / (move + (curve < 0 ? (fit[move - 1] - fit[move + 1]) / (2 * curve) : 0));
    }
    return 0;
}
/* When sounds begin after at least 30 ms of near silence: seconds, as many as fit. */
static inline int heard_starts(const Heard *h, int loud, double *out, int most)
{
    int count = 0, quiet = HEARD_RATE;
    for (int i = 0; i < h->frames; ++i) {
        if (abs(h->data[i * 2]) < loud && abs(h->data[i * 2 + 1]) < loud) { ++quiet; continue; }
        if (quiet > HEARD_RATE * 30 / 1000 && count < most) out[count++] = (double)i / HEARD_RATE;
        quiet = 0;
    }
    return count;
}

#endif
