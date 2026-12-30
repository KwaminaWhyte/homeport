/* The player quits. A program hears of it by WM_CLOSE and may ask back, save, or stay. The windows that were open are asked one
 * after another, each when the one before has gone, as a title picture may close and leave a dialog. When a window stays, that is
 * the program's right, but a player who asks a second time may end it.
 * Some close their window and then go round in a loop that waits for its next picture: on Windows such a one stays behind unseen.
 * Here it is ended, once it has had time for what is left to do and still only asks for messages. */
#include "window.h"
#include "clock.h"

#include <stdio.h>

enum { TIME_LEFT = 3000, FORGOTTEN = 60000, AGAIN = 500 /* closing the last window counts as a second wish at once */,
       HIDDEN_WAITS = 30000, STILL_THERE = 79 };
static bool asked;
static Uint64 since; /* when the player asked, or when the window was last there after that */
static bool gone;

static HWND open_then[WINDOWS]; /* those still to be asked */
static int left;
static HWND stays; /* the one that was asked last */
static Uint64 stays_since;
static Uint64 hidden_since;

static bool shows(HWND hwnd)
{
    const Window *window = window_of(hwnd);
    return window && window->visible && !window->empty;
}

/* One under an open dialog has its turn after that. */
static void ask_next(void)
{
    for (int i = 0; i < left; ++i) {
        HWND next = open_then[i];
        if (shows(next) && !IsWindowEnabled(next)) continue;
        SDL_memmove(&open_then[i], &open_then[i + 1], (size_t)(--left - i) * sizeof next);
        if (shows(next)) return (void)PostMessageA(stays = next, WM_CLOSE, 0, 0);
        --i;
    }
}

/* `hwnd` is NULL when the program has no window. */
void kit_leave(HWND hwnd)
{
    Uint64 now = kit_ticks();
    if (stays_since && shows(stays) && now - stays_since < FORGOTTEN) {
        if (now - stays_since < AGAIN) return;
        stays_since = now;
        if (kit_ask("The game was asked to close and is still there. End it now? What it has not saved is lost.")) ExitProcess(0);
        return;
    }
    Window *order[WINDOWS];
    asked = true, gone = false, since = stays_since = now, left = 0, stays = NULL;
    if (hwnd) open_then[left++] = hwnd;
    for (int i = kit_in_order(order); i--;) {
        HWND other = handle_of(order[i]);
        if (other != hwnd && !(order[i]->style & WS_CHILD) && shows(other) && left < WINDOWS) open_then[left++] = other;
    }
    ask_next();
}

void kit_leave_hidden(HWND hwnd)
{
    hidden_since = kit_ticks();
    kit_leave(hwnd);
}

/* Each time the program asks for messages. A window that stays means that it wants to go on. */
void kit_leave_step(bool window)
{
    if (!asked && !hidden_since && !left && !stays) return; /* without a look at the clock, which each look moves on in virtual time */
    Uint64 now = kit_ticks();
    if (hidden_since && kit_script_next() == UINT64_MAX && now - hidden_since > HIDDEN_WAITS) { /* nobody is there to ask again */
        char title[256] = "";
        if (window_of(stays)) GetWindowTextA(stays, title, sizeof title);
        fprintf(stderr, "%s: this hidden run ends here, as the program is still there %d seconds after --quit; asked last: \"%s\"\n",
                kit_program_name, HIDDEN_WAITS / 1000, title);
        ExitProcess(STILL_THERE);
    }
    if (stays && !shows(stays)) { /* forgotten at once: the next window may get its handle */
        stays = NULL, stays_since = left ? now : 0;
    }
    if (left && !stays) ask_next();
    if (!asked) return;
    if (window) {
        if (gone || now - since > FORGOTTEN) asked = false;
        return;
    }
    if (!gone) gone = true, since = now;
    if (now - since < TIME_LEFT) return;
    asked = false;
    fprintf(stderr, "%s: ended, as it closed its window and went on without one\n", kit_program_name);
    ExitProcess(0);
}
