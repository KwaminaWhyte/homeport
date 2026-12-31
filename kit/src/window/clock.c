#include "clock.h"

#include <SDL3/SDL.h>
#include <sched.h>
#include <stdatomic.h>
#include <time.h>
#include <windows.h>

enum {
    VIRTUAL_START = 946684800, /* 1 January 2000 */
    SINCE_BOOT = 600000 /* Windows counts from when it started, and games take a small number for "long ago" */
};

void rr95_wall_clock(struct timespec *now);
void rr95_sleep_ms(DWORD milliseconds);
long kit_time(void *out);

static atomic_bool is_virtual;
static _Atomic uint64_t now, reads;

void kit_clock_virtual(void) { is_virtual = true; }
void kit_clock_real(void) { is_virtual = false; }
bool kit_clock_is_virtual(void) { return is_virtual; }

uint64_t kit_ticks(void)
{
    if (!is_virtual) return SDL_GetTicks();
    /* A program that only reads the clock while it waits must still see it move. */
    if (++reads % 10000 == 0) ++now;
    return now;
}
uint64_t kit_ticks_ns(void) { return is_virtual ? kit_ticks() * 1000000u : SDL_GetTicksNS(); }

int (*kit_other_threads)(uint64_t until);
void (*kit_handle_sent)(void);
bool kit_threads_take_turns;
static void (*_Atomic told[4])(void);
int kit_clock_step;

void kit_clock_tells(void (*moved)(void))
{
    for (int i = 0; i < 4 && told[i] != moved; ++i) {
        void (*none)(void) = NULL;
        if (atomic_compare_exchange_strong(&told[i], &none, moved)) return;
    }
}

int kit_clock_skip_to(uint64_t ticks)
{
    return (kit_other_threads && kit_other_threads(ticks)) || kit_clock_advance(ticks);
}

int kit_clock_advance(uint64_t ticks)
{
    if (!is_virtual) return 0;
    while (ticks > now) {
        now = kit_clock_step && now + (uint64_t)kit_clock_step < ticks ? now + (uint64_t)kit_clock_step : ticks;
        for (int i = 0; i < 4 && told[i]; ++i) told[i]();
    }
    return 1;
}

ULONGLONG WINAPI GetTickCount64(void) { return kit_ticks() + SINCE_BOOT; }
DWORD WINAPI GetTickCount(void) { return (DWORD)GetTickCount64(); }
BOOL WINAPI QueryPerformanceCounter(LARGE_INTEGER *count)
{
    if (!count) return FALSE;
    count->QuadPart = (LONGLONG)(kit_ticks_ns() / 100u + SINCE_BOOT * 10000ull);
    return TRUE;
}

void rr95_wall_clock(struct timespec *out)
{
    if (!is_virtual) {
        clock_gettime(CLOCK_REALTIME, out);
        return;
    }
    uint64_t ms = kit_ticks();
    *out = (struct timespec){VIRTUAL_START + (time_t)(ms / 1000), (long)(ms % 1000) * 1000000L};
}

void rr95_sleep_ms(DWORD milliseconds)
{
    if (kit_clock_skip_to(kit_ticks() + milliseconds)) return;
    if (milliseconds) SDL_Delay(milliseconds);
    else sched_yield();
}

/* What time() is in a game's source, see game_names.h. */
long kit_time(void *out)
{
    struct timespec wall;
    rr95_wall_clock(&wall);
    if (out) *(time_t *)out = wall.tv_sec;
    return wall.tv_sec;
}
