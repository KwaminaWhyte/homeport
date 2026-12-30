/* How many pictures a second the game shows, for a player who wants to see it. Every way of drawing comes through
 * kit_pace_frame, whether GDI, DirectDraw, Direct3D or OpenGL, so they are counted there. What is shown is a view of the Mac's
 * above the game's own: nothing is drawn into the game's picture, and pictures of --shot never have it.
 * Off, a picture costs one look at a number. On, one more addition; once a second the main thread writes the label. */
#include "rate.h"
#include "window.h"

#include <stdatomic.h>
#include <stdio.h>

enum { SECOND = 1000000000 };
static atomic_bool on;
static _Atomic uint32_t frames;
static uint64_t since;
static bool labelled;

void kit_rate_frame(void)
{
    if (atomic_load_explicit(&on, memory_order_relaxed)) atomic_fetch_add_explicit(&frames, 1, memory_order_relaxed);
}

bool kit_rate_shown(void) { return on; }
void kit_rate_show(bool show)
{
    if (on == show) return;
    on = show, frames = 0, since = 0;
}

int kit_rate_take(uint64_t now)
{
    if (!on) return -1;
    if (!since) return since = now, atomic_store(&frames, 0), -1;
    uint64_t passed = now - since;
    if (passed < SECOND) return -1;
    since = now;
    return (int)((double)atomic_exchange(&frames, 0) * SECOND / (double)passed + 0.5);
}

void kit_rate_step(void)
{
    if (!on) {
        if (labelled) kit_rate_label(kit_shown(), NULL), labelled = false;
        return;
    }
    int rate = kit_rate_take(SDL_GetTicksNS());
    if (rate < 0 || !kit_shown()) return;
    char text[24];
    snprintf(text, sizeof text, "%d fps", rate);
    kit_rate_label(kit_shown(), text);
    labelled = true;
}
