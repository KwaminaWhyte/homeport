/* A Windows game often draws as fast as it can, and goes on when nobody can see it. On a computer that is shared with the
 * window server and other programs that costs everyone, so each picture may have to wait here: never more than the display
 * can show, fewer behind another program, and few when the window cannot be seen at all. The program itself never stops,
 * so that its sound and its network go on.
 * The same place looks at the memory once a second. A program that takes nearly all of it stops the whole computer; it is
 * ended first. */
#include "pace.h"
#include "clock.h"
#include "kit.h"
#include "window.h"

#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#ifdef __APPLE__
#include <mach/mach.h>
#include <sys/sysctl.h>
#endif

enum { BEHIND = 30, UNSEEN = 20, SECOND = 1000000000 };

int kit_pace_rate(SDL_WindowFlags window, float refresh)
{
    if (window & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED | SDL_WINDOW_OCCLUDED)) return UNSEEN;
    if (!(window & SDL_WINDOW_INPUT_FOCUS)) return BEHIND;
    /* A little above the display: a program that waits for the display itself never waits here too. */
    return (int)((refresh > 0 ? refresh : 60) * 1.05f + 0.5f);
}

uint64_t kit_pace_wait(uint64_t *next, uint64_t now, int rate)
{
    uint64_t period = SECOND / (uint64_t)rate, wait = *next > now ? *next - now : 0;
    if (wait > period) wait = period; /* back in front: not the long wait of before */
    *next = now + wait + period;      /* a late picture is not made up for */
    return wait;
}

bool kit_pace_memory_is_gone(uint64_t used, uint64_t computer) { return computer && used > computer / 4 * 3; }

static void look_at_memory(void)
{
#ifdef __APPLE__
    uint64_t computer = 0;
    size_t size = sizeof computer;
    task_vm_info_data_t info;
    mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
    if (sysctlbyname("hw.memsize", &computer, &size, NULL, 0)) return;
    if (task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&info, &count)) return;
    if (!kit_pace_memory_is_gone(info.phys_footprint, computer)) return;
    fprintf(stderr, "%s: ended, because it uses %llu MB of this Mac's memory\n", kit_program_name, info.phys_footprint >> 20);
    abort();
#endif
}

void kit_pace_frame(void)
{
    static _Atomic uint64_t due, look;
    static _Atomic float refresh;
    if (kit_clock_advance(0) || !kit_shown()) return; /* a test on a virtual clock takes no time */
    uint64_t now = SDL_GetTicksNS();
    if (now >= look) {
        const SDL_DisplayMode *mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
        look = now + SECOND;
        refresh = mode ? mode->refresh_rate : 0;
        look_at_memory();
    }
    uint64_t next = due, wait = kit_pace_wait(&next, now, kit_pace_rate(SDL_GetWindowFlags(kit_shown()), refresh));
    due = next;
    if (wait) SDL_DelayNS(wait);
}
