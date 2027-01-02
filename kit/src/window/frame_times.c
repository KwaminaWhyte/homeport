/* How long the last pictures took, for the panel over the game. The thread that shows a picture only writes one number into a ring;
 * whoever reads does the sums. A reader may meet a picture that is being written, which is then one of the old ones. */
#include "numbers.h"

#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

static const uint64_t SECOND = 1000000000;
static atomic_bool on;
static _Atomic uint32_t took[KIT_FRAMES_KEPT]; /* ns; what takes over 4 seconds counts as that */
static _Atomic uint64_t written, last;

void kit_frames_follow(bool follow)
{
    on = false;
    written = last = 0;
    on = follow;
}

void kit_frames_note(uint64_t now)
{
    if (!atomic_load_explicit(&on, memory_order_relaxed)) return;
    const uint64_t before = atomic_exchange(&last, now);
    if (!before || now <= before) return;
    const uint64_t passed = now - before, place = atomic_load(&written);
    took[place % KIT_FRAMES_KEPT] = passed < UINT32_MAX ? (uint32_t)passed : UINT32_MAX;
    atomic_store(&written, place + 1); /* two threads that show pictures at once may lose one of them, no more */
}

static int longer(const void *a, const void *b)
{
    const uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? 1 : x > y ? -1 : 0;
}

/* Pictures a second over the slowest `part` of them, which are the first ones. */
static double low(const uint32_t *sorted, int count, int part)
{
    const int some = count / part;
    uint64_t sum = 0;
    for (int i = 0; i < some; ++i) sum += sorted[i];
    return sum ? (double)some * (double)SECOND / (double)sum : 0;
}

KitFrames kit_frames_read(uint64_t now)
{
    static uint32_t sorted[KIT_FRAMES_KEPT]; /* one thread reads */
    KitFrames out = {.all = written};
    const uint64_t newest = last, most = out.all < KIT_FRAMES_KEPT ? out.all : KIT_FRAMES_KEPT;
    const uint64_t quiet = newest && now > newest ? now - newest : 0;
    uint64_t sum = 0, recent = 0;
    int in_second = 0;
    for (uint64_t i = 0; i < most && quiet + sum < KIT_FRAMES_SECONDS * SECOND; ++i) {
        const uint32_t one = took[(out.all - 1 - i) % KIT_FRAMES_KEPT];
        if (quiet + sum < SECOND) recent += one, ++in_second;
        sum += one, sorted[out.count++] = one;
    }
    if (!out.count || !sum) return (KitFrames){.all = out.all};
    /* A picture that is long in coming makes the rate fall before it is there. */
    if (in_second) {
        const uint64_t mean = recent / (uint64_t)in_second, span = recent + (quiet > mean ? quiet - mean : 0);
        if (span) out.rate = in_second * (double)SECOND / (double)span, out.now = 1000 / out.rate;
    }
    qsort(sorted, (size_t)out.count, sizeof *sorted, longer);
    out.mean = (double)sum / out.count / 1e6, out.most = sorted[0] / 1e6, out.least = sorted[out.count - 1] / 1e6;
    out.late = sorted[out.count / 100] / 1e6;
    if (out.count >= 100) out.low1 = low(sorted, out.count, 100);
    if (out.count >= 1000) out.low01 = low(sorted, out.count, 1000);
    return out;
}

int kit_frames_recent(float *ms, int most)
{
    const uint64_t all = written, kept = all < KIT_FRAMES_KEPT ? all : KIT_FRAMES_KEPT;
    const int count = kept < (uint64_t)most ? (int)kept : most;
    for (int i = 0; i < count; ++i) ms[i] = (float)(took[(all - (uint64_t)(count - i)) % KIT_FRAMES_KEPT] / 1e6);
    return count;
}
