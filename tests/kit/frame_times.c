/* The figures of the panel: what they say about pictures whose times are known, and what is said to hold a game back. */
#include <windows.h>
#include <math.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#include "../../kit/src/window/kit.h"
#include "../../kit/src/window/numbers.h"
#include "../../kit/src/window/pace.h"
#include "../../kit/src/window/rate.h"

const char kit_program_name[] = "frame_times_test";

#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)
#define CLOSE(a, b) (fabs((double)(a) - (double)(b)) < 0.01)

static const uint64_t ms = 1000000;
static uint64_t now = 77;
static void show(int count, uint64_t took) { for (int i = 0; i < count; ++i) kit_frames_note(now += took); }

static KitHeld held(double rate, int refresh, int limit, double graphics_ms, float graphics_whole, float busiest)
{
    KitNumbers n = {.refresh = refresh, .limit = limit, .graphics_ms = graphics_ms, .graphics_whole = graphics_whole, .busiest = busiest};
    n.frames.rate = rate, n.frames.now = rate > 0 ? 1000 / rate : 0;
    return kit_numbers_held(&n);
}

int main(void)
{
    /* Nothing is kept while nobody asks. */
    show(5, 16 * ms);
    CHECK(!kit_frames_read(now).count && !kit_frames_read(now).all);
    kit_frames_follow(true);
    CHECK(!kit_frames_read(now).count && !kit_frames_read(now).rate);
    show(1, 16 * ms); /* the first has nothing before it */
    CHECK(!kit_frames_read(now).count);

    show(99, 10 * ms);
    KitFrames f = kit_frames_read(now);
    CHECK(f.count == 99 && f.all == 99 && CLOSE(f.rate, 100) && CLOSE(f.now, 10) && CLOSE(f.mean, 10) && CLOSE(f.least, 10) && CLOSE(f.most, 10));
    CHECK(!f.low1 && !f.low01); /* too few to say */
    show(1, 50 * ms);
    f = kit_frames_read(now);
    CHECK(f.count == 100 && CLOSE(f.low1, 20) && !f.low01 && CLOSE(f.most, 50) && CLOSE(f.mean, 10.4) && CLOSE(f.late, 10));

    /* A thousand, ten of them slow and one of those slower still. */
    kit_frames_follow(true);
    show(1, 0), show(989, 10 * ms), show(10, 20 * ms), show(1, 100 * ms);
    f = kit_frames_read(now);
    CHECK(f.count == 1000 && CLOSE(f.low01, 10) && CLOSE(f.low1, 10 * 1000.0 / (100 + 9 * 20)) && CLOSE(f.late, 20));

    /* A picture that does not come: the rate falls while one waits for it, and ends at nothing. */
    const double before = f.rate, later = kit_frames_read(now + 500 * ms).rate;
    CHECK(later < before && later > 0 && !kit_frames_read(now + 1500 * ms).rate);
    /* What is over 30 seconds old is forgotten. */
    CHECK(!kit_frames_read(now + 31000 * ms).count);
    show(1, 5000 * ms), show(3000, 10 * ms);
    f = kit_frames_read(now);
    CHECK(f.count == 3000 && CLOSE(f.most, 10));

    /* The ring is full and goes round. */
    show(KIT_FRAMES_KEPT + 10, ms);
    f = kit_frames_read(now);
    CHECK(f.count == KIT_FRAMES_KEPT && CLOSE(f.rate, 1000) && CLOSE(f.most, 1));
    show(1, 2 * ms), show(1, 3 * ms);
    float last[3];
    CHECK(kit_frames_recent(last, 3) == 3 && CLOSE(last[0], 1) && CLOSE(last[1], 2) && CLOSE(last[2], 3));
    show(1, 9000 * ms); /* longer than the ring can say */
    CHECK(kit_frames_recent(last, 1) == 1 && last[0] > 4000);
    kit_frames_follow(true);
    show(1, 0), show(2, 7 * ms);
    CHECK(kit_frames_recent(last, 3) == 2 && CLOSE(last[0], 7));
    kit_frames_follow(false);

    /* Only what is certain. */
    CHECK(held(0, 60, 0, 5, 1, 1) == KIT_HELD_UNKNOWN);
    CHECK(held(30, 60, 30, 5, 0.3f, 0.3f) == KIT_HELD_LIMIT && held(60, 60, 120, 5, 0.3f, 0.3f) == KIT_HELD_DISPLAY);
    CHECK(held(59.5, 60, 0, 16, 1, 1) == KIT_HELD_DISPLAY);
    CHECK(held(40, 120, 0, 24, 0.97f, 0.5f) == KIT_HELD_GRAPHICS && held(40, 120, 0, 16, 0.97f, 1) == KIT_HELD_GRAPHICS);
    CHECK(held(40, 120, 0, 10, 0.5f, 0.99f) == KIT_HELD_PROCESSOR);
    CHECK(held(30, 120, 0, 10, 0.5f, 0.4f) == KIT_HELD_UNKNOWN); /* a game that wants no more */
    CHECK(held(40, 0, 0, -1, -1, -1) == KIT_HELD_UNKNOWN);

    /* Every way of drawing comes through here, and only the panel asks for it. */
    CHECK(SDL_Init(SDL_INIT_VIDEO));
    kit_rate_show(KIT_RATE_LABEL);
    for (int i = 0; i < 5; ++i) kit_pace_frame(), SDL_Delay(2);
    CHECK(!kit_counts_wanted() && !kit_frames_read(SDL_GetTicksNS()).count);
    kit_rate_show(KIT_RATE_PANEL);
    for (int i = 0; i < 5; ++i) kit_pace_frame(), SDL_Delay(2);
    CHECK(kit_counts_wanted() && kit_frames_read(SDL_GetTicksNS()).count == 4);
    kit_rate_step(); /* no panel in a hidden run, and no harm */
    kit_rate_show(KIT_RATE_OFF), kit_rate_show(KIT_RATE_PANEL); /* quicker than the thread looks */
    SDL_Delay(300);
    kit_rate_show(KIT_RATE_OFF);
    CHECK(!kit_counts_wanted());
    SDL_Quit();
    return 0;
}
