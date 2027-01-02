/* Takes the numbers for the panel over the game, twice a second on a thread of its own, and has them drawn there too. The game's
 * threads only count pictures, and the main thread only makes room for the panel: see rate.c.
 *
 * With KIT_TRACE each set of numbers is a line too, so a hidden run has them as well. */
#include "numbers.h"
#include "kit.h"
#include "panel.h"
#include "../d3d9/kit_d3d9_host.h"

#include <dlfcn.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>

enum { EACH = 250 /* ms: the graph */, TURNS = 2 /* so many of them: everything else */ };

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed = PTHREAD_COND_INITIALIZER;
static atomic_bool on;
static bool runs;
static KitCounts given;
static uint64_t gifts;
static struct { int told_across, told_down, across, down, refresh, limit; } sizes;

bool kit_counts_wanted(void) { return atomic_load_explicit(&on, memory_order_relaxed); }

void kit_counts_give(const KitCounts *counts)
{
    if (!kit_counts_wanted()) return;
    pthread_mutex_lock(&lock);
    given = *counts, ++gifts;
    pthread_mutex_unlock(&lock);
}

static void from_dxvk(const kit_graphics_counts *counts)
{
    kit_counts_give(&(KitCounts){counts->draws, counts->dispatches, counts->passes, counts->pipelines,
        counts->tasks > counts->tasks_done ? counts->tasks - counts->tasks_done : 0});
}

/* By name: a program may be without Direct3D, or with libraries from before they could count. */
static void ask_dxvk(bool count)
{
    static const char *const names[] = {"kit_dxvk_d3d9_count", "kit_dxvk_d3d11_count"};
    for (int i = 0; i < 2; ++i) {
        void (*ask)(kit_graphics_counted) = (void (*)(kit_graphics_counted))dlsym(RTLD_DEFAULT, names[i]);
        if (ask) ask(count ? from_dxvk : NULL);
    }
}

KitHeld kit_numbers_held(const KitNumbers *n)
{
    const KitFrames *f = &n->frames;
    if (f->rate <= 0) return KIT_HELD_UNKNOWN;
    if (n->limit && (!n->refresh || n->limit < n->refresh) && f->rate >= n->limit * 0.95) return KIT_HELD_LIMIT;
    if (n->refresh && f->rate >= n->refresh * 0.95) return KIT_HELD_DISPLAY;
    /* Other programs take their part of the graphics chip, so a full one with mostly this game on it is this game's. */
    if (n->graphics_ms >= f->now * 0.9 || (n->graphics_whole >= 0.95f && n->graphics_ms >= f->now * 0.6)) return KIT_HELD_GRAPHICS;
    if (n->busiest >= 0.9f) return KIT_HELD_PROCESSOR;
    return KIT_HELD_UNKNOWN;
}

/* What was done since the last time, for each picture. */
static void take_counts(KitNumbers *numbers)
{
    static KitCounts before;
    static uint64_t gifts_before;
    pthread_mutex_lock(&lock);
    const KitCounts now = given;
    const uint64_t pictures = gifts - gifts_before;
    gifts_before = gifts;
    numbers->told_across = sizes.told_across, numbers->told_down = sizes.told_down, numbers->across = sizes.across, numbers->down = sizes.down;
    numbers->refresh = sizes.refresh, numbers->limit = sizes.limit;
    pthread_mutex_unlock(&lock);
    numbers->counted = gifts_before != 0;
    numbers->counts = (KitCounts){.pipelines = now.pipelines, .making = now.making};
    /* A new device begins at nothing again. */
    if (pictures && before.draws && now.draws >= before.draws && now.passes >= before.passes && now.dispatches >= before.dispatches) {
        numbers->counts.draws = (now.draws - before.draws) / pictures, numbers->counts.passes = (now.passes - before.passes) / pictures;
        numbers->counts.dispatches = (now.dispatches - before.dispatches) / pictures;
    }
    before = now;
}

static void tell(const KitNumbers *n)
{
    static const char *const held[] = {"", ", held by the limit", ", held by the display", ", held by the graphics chip", ", held by the processor"};
    const KitFrames *f = &n->frames;
    kit_trace("numbers", "%.1f a second, %.2f ms (mean %.2f, least %.2f, most %.2f, 99th %.2f, lows %.1f %.1f)%s; processor %.0f%% of %.0f%%, busiest thread %.0f%%; "
        "graphics %.2f ms, %.0f%% of %.0f%%, %lld MB; memory %lld of %lld MB in use of %lld; %.1f MB/s read; %llu draws, %llu passes, %llu pipelines and %llu to make",
        f->rate, f->now, f->mean, f->least, f->most, f->late, f->low1, f->low01, held[n->held], n->game * 100, n->whole * 100, n->busiest * 100, n->graphics_ms,
        n->graphics_game * 100, n->graphics_whole * 100, (long long)n->graphics_memory >> 20, (long long)n->memory_game >> 20, (long long)n->memory_used >> 20,
        (long long)n->memory >> 20, n->reads / 1e6, (unsigned long long)n->counts.draws, (unsigned long long)n->counts.passes, (unsigned long long)n->counts.pipelines,
        (unsigned long long)n->counts.making);
}

static void *follow(void *unused)
{
    static KitNumbers numbers;
    (void)unused;
#ifdef __APPLE__
    pthread_setname_np("kit numbers");
    pthread_set_qos_class_self_np(QOS_CLASS_UTILITY, 0);
#endif
    for (unsigned turn = 0;; ++turn) {
        pthread_mutex_lock(&lock);
        if (!on) {
            pthread_mutex_unlock(&lock);
            ask_dxvk(false);
            kit_graphics_worked(false);
            pthread_mutex_lock(&lock);
            while (!on) pthread_cond_wait(&changed, &lock);
            turn = 0;
        }
        pthread_mutex_unlock(&lock);
        if (turn % TURNS == 0) {
            ask_dxvk(true); /* each time: the game may have opened Direct3D only now */
            numbers.frames = kit_frames_read(SDL_GetTicksNS());
            kit_numbers_take(&numbers, numbers.frames.all);
            take_counts(&numbers);
            numbers.held = kit_numbers_held(&numbers);
            if (turn) tell(&numbers); /* the first has nothing to compare with */
        }
        kit_panel_draw(turn < TURNS ? NULL : &numbers, turn % TURNS == 0);
        SDL_Delay(EACH);
    }
    return NULL;
}

void kit_numbers_follow(bool follows)
{
    pthread_mutex_lock(&lock);
    if (on != follows) {
        kit_frames_follow(follows);
        on = follows, given = (KitCounts){0}, gifts = 0;
        pthread_t thread;
        if (follows && !runs && !pthread_create(&thread, NULL, follow, NULL)) pthread_detach(thread), runs = true;
        pthread_cond_signal(&changed);
    }
    pthread_mutex_unlock(&lock);
}

void kit_numbers_size(int told_across, int told_down, int across, int down, int refresh, int limit)
{
    pthread_mutex_lock(&lock);
    sizes.told_across = told_across, sizes.told_down = told_down, sizes.across = across, sizes.down = down, sizes.refresh = refresh, sizes.limit = limit;
    pthread_mutex_unlock(&lock);
}
