/* How many pictures a second the game shows, for a player who wants to see it: alone in a small label, or in a panel with what else
 * there is to know (panel.h). Every way of drawing comes through kit_pace_frame, whether GDI, DirectDraw, Direct3D or OpenGL, so they
 * are counted there. What is shown is a view of the Mac's above the game's own: nothing is drawn into the game's picture, and
 * pictures of --shot never have it.
 * Off, a picture costs a look at two numbers. On, one or two more writes; once a second the main thread writes the label. The panel
 * is drawn by a thread of its own. */
#include "rate.h"
#include "panel.h"
#include "screen.h"
#include "settings.h"
#include "window.h"

#include <stdatomic.h>
#include <stdio.h>

static const uint64_t SECOND = 1000000000;
static _Atomic KitRate shown;
static _Atomic uint32_t frames;
static uint64_t since, looked;
static bool labelled, panelled;

void kit_rate_frame(void)
{
    if (atomic_load_explicit(&shown, memory_order_relaxed)) atomic_fetch_add_explicit(&frames, 1, memory_order_relaxed);
}

KitRate kit_rate_shown(void) { return shown; }
void kit_rate_show(KitRate what)
{
    if (shown == what) return;
    shown = what, frames = 0, since = looked = 0;
    kit_numbers_follow(what == KIT_RATE_PANEL);
}

int kit_rate_take(uint64_t now)
{
    if (!shown) return -1;
    if (!since) return since = now, atomic_store(&frames, 0), -1;
    uint64_t passed = now - since;
    if (passed < SECOND) return -1;
    since = now;
    return (int)((double)atomic_exchange(&frames, 0) * (double)SECOND / (double)passed + 0.5);
}

/* Room for the panel, and what only the main thread may ask. */
static void step_panel(uint64_t now)
{
    if (looked && now - looked < SECOND / 4) return;
    looked = now;
    uint32_t across, down;
    int32_t area[4];
    const Window *window = kit_main_window();
    const SDL_DisplayMode *mode = kit_shown() ? SDL_GetDesktopDisplayMode(SDL_GetDisplayForWindow(kit_shown())) : NULL;
    RECT told = {0};
    if (window) GetClientRect(handle_of(window), &told);
    if (kit_picture_area(&across, &down, area))
        kit_numbers_size(told.right, told.bottom, area[2] - area[0], area[3] - area[1], mode ? (int)(mode->refresh_rate + 0.5f) : 0, kit_settings_limit());
    panelled = kit_panel_show(kit_shown(), true);
}

void kit_rate_step(void)
{
    const uint64_t now = SDL_GetTicksNS();
    if (shown == KIT_RATE_PANEL) step_panel(now);
    else if (panelled) kit_panel_show(kit_shown(), false), panelled = false;
    if (!shown || panelled) {
        if (labelled) kit_rate_label(kit_shown(), NULL), labelled = false;
        return;
    }
    int rate = kit_rate_take(now);
    if (rate < 0 || !kit_shown()) return;
    char text[24];
    snprintf(text, sizeof text, "%d fps", rate);
    kit_rate_label(kit_shown(), text);
    labelled = true;
}
