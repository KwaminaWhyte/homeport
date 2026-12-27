/* Timers a program waits for like an event. They count on the game's own clock, so they also work on a test's virtual one. */
#include "internal.h"

#include <stdlib.h>
#include <string.h>

typedef struct RRTimer {
    RRObject base;
    struct RRTimer *next;
    bool manual, named, armed, signaled;
    LONGLONG due, period; /* in the units of QueryPerformanceCounter, 100 ns */
} RRTimer;

static RRTimer *timers; /* all of them, kept by the wait lock */

static LONGLONG game_time(void)
{
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return now.QuadPart;
}

static void timer_destroy(RRObject *object)
{
    RRTimer *timer = (RRTimer *)object;
    if (timer->named) rr95_forget_named(object);
    rr95_wait_lock();
    for (RRTimer **link = &timers; *link; link = &(*link)->next) {
        if (*link == timer) {
            *link = timer->next;
            break;
        }
    }
    rr95_wait_unlock();
}

static bool timer_signaled(RRObject *object)
{
    RRTimer *timer = (RRTimer *)object;
    LONGLONG now = timer->armed ? game_time() : 0;
    if (timer->armed && now >= timer->due) {
        timer->signaled = true;
        timer->armed = timer->period != 0;
        if (timer->armed) timer->due += ((now - timer->due) / timer->period + 1) * timer->period;
    }
    return timer->signaled;
}

static void timer_acquire(RRObject *object)
{
    RRTimer *timer = (RRTimer *)object;
    if (!timer->manual) timer->signaled = false;
}

int64_t rr95_timer_left(RRObject *object)
{
    int64_t least = INT64_MAX;
    LONGLONG now = 0;
    for (RRTimer *timer = object ? (RRTimer *)object : timers; timer; timer = object ? NULL : timer->next) {
        if (!timer->armed) continue;
        if (!now) now = game_time();
        int64_t left = timer->due > now ? (timer->due - now) * 100 : 0;
        if (left < least) least = left;
    }
    return least;
}

int64_t rr95_timers_left(void)
{
    rr95_wait_lock();
    int64_t left = rr95_timer_left(NULL);
    rr95_wait_unlock();
    return left;
}

static HANDLE create_timer(BOOL manual, const char *name)
{
    bool named = name && *name, stop = false;
    RRObject *existing = named ? rr95_open_named(name, RR_OBJECT_TIMER, &stop) : NULL;
    if (stop) return existing;
    RRTimer *timer = rr95_object_new(sizeof *timer, RR_OBJECT_TIMER, timer_destroy);
    if (!timer) return NULL;
    timer->base.signaled = timer_signaled;
    timer->base.acquire = timer_acquire;
    timer->manual = manual != 0;
    rr95_wait_lock();
    timer->next = timers;
    timers = timer;
    rr95_wait_unlock();
    if (named) {
        timer->named = true;
        rr95_remember_named(name, &timer->base);
    }
    SetLastError(ERROR_SUCCESS);
    return timer;
}

HANDLE WINAPI CreateWaitableTimerA(LPSECURITY_ATTRIBUTES security, BOOL manual, LPCSTR name)
{
    (void)security;
    return create_timer(manual, name);
}
HANDLE WINAPI CreateWaitableTimerW(LPSECURITY_ATTRIBUTES security, BOOL manual, LPCWSTR name)
{
    (void)security;
    char narrow[128] = "";
    if (name) rr95_wide_to_acp(name, -1, narrow, sizeof narrow);
    return create_timer(manual, narrow);
}
HANDLE WINAPI CreateWaitableTimerExA(LPSECURITY_ATTRIBUTES security, LPCSTR name, DWORD flags, DWORD access)
{
    (void)access;
    return CreateWaitableTimerA(security, flags & CREATE_WAITABLE_TIMER_MANUAL_RESET, name);
}
HANDLE WINAPI CreateWaitableTimerExW(LPSECURITY_ATTRIBUTES security, LPCWSTR name, DWORD flags, DWORD access)
{
    (void)access;
    return CreateWaitableTimerW(security, flags & CREATE_WAITABLE_TIMER_MANUAL_RESET, name);
}

static RRTimer *timer_from(HANDLE handle)
{
    RRTimer *timer = (RRTimer *)rr95_object_from(handle, RR_OBJECT_TIMER);
    if (!timer) SetLastError(ERROR_INVALID_HANDLE);
    return timer;
}

BOOL WINAPI SetWaitableTimer(HANDLE handle, const LARGE_INTEGER *due, LONG period, PTIMERAPCROUTINE routine, LPVOID argument, BOOL resume)
{
    (void)argument, (void)resume;
    RRTimer *timer = timer_from(handle);
    if (!timer) return FALSE;
    if (!due || period < 0) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (routine) { /* it would run inside a wait of the thread that asked, which no game has needed so far */
        SetLastError(ERROR_NOT_SUPPORTED);
        return FALSE;
    }
    LONGLONG after = -due->QuadPart; /* below zero counts from now, otherwise it is a date */
    if (due->QuadPart >= 0) {
        FILETIME date;
        GetSystemTimeAsFileTime(&date);
        after = due->QuadPart - (LONGLONG)((uint64_t)date.dwHighDateTime << 32 | date.dwLowDateTime);
        if (after < 0) after = 0;
    }
    rr95_wait_lock();
    timer->due = game_time() + after;
    timer->period = (LONGLONG)period * 10000;
    timer->armed = true;
    timer->signaled = false;
    rr95_wait_broadcast();
    rr95_wait_unlock();
    return TRUE;
}

BOOL WINAPI CancelWaitableTimer(HANDLE handle)
{
    RRTimer *timer = timer_from(handle);
    if (!timer) return FALSE;
    rr95_wait_lock();
    (void)timer_signaled(&timer->base); /* one that already went off stays that way */
    timer->armed = false;
    rr95_wait_unlock();
    return TRUE;
}
