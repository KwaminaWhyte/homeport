/* The report of pace that KIT_TRACE ends with: how long the middle picture took, the 95th and the 99th of a hundred, and what a
 * picture cost. A mean hides what a player sees, which is the few pictures that came late. */
#include "pace.h"
#include "kit.h"

#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#ifdef __APPLE__
#include <mach/mach.h>
#include <mach/mach_time.h>
#endif

enum { STEP = 50000 /* ns */, STEPS = 10000 }; /* to half a second; what takes longer counts as that, and as the longest */
static _Atomic uint32_t taken[STEPS];
static _Atomic uint64_t last, longest, waited, pictures, late;
static uint64_t processor_before;

double kit_pace_part(const _Atomic uint32_t *counts, int size, double part)
{
    uint64_t all = 0, seen = 0;
    for (int i = 0; i < size; ++i) all += counts[i];
    for (int i = 0; i < size && all; ++i) if ((double)(seen += counts[i]) >= part * (double)all) return i;
    return 0;
}

/* The whole program's time on all cores of the processor together, in nanoseconds. What macOS counts for the graphics chip
 * here (TASK_POWER_INFO_V2) stays 0 on an M4 Pro; graphics_time_darwin.m has it from Metal. */
static uint64_t processor_time(void)
{
#ifdef __APPLE__
    struct task_absolutetime_info times;
    mach_timebase_info_data_t base;
    mach_msg_type_number_t count = TASK_ABSOLUTETIME_INFO_COUNT;
    mach_timebase_info(&base);
    if (!task_info(mach_task_self(), TASK_ABSOLUTETIME_INFO, (task_info_t)&times, &count)) return (times.total_user + times.total_system) * base.numer / base.denom;
#endif
    return 0;
}

static void report(void)
{
    const uint64_t all = pictures;
    if (!all) return;
    const double ms = STEP / 1e6, each = 1e6 * (double)all;
    kit_trace("pace", "%llu pictures: middle %.1f ms, 95th %.1f, 99th %.1f, longest %.1f, %llu over 50 ms; for each %.2f ms of the processor, %.2f held back",
        (unsigned long long)all, kit_pace_part(taken, STEPS, 0.5) * ms, kit_pace_part(taken, STEPS, 0.95) * ms, kit_pace_part(taken, STEPS, 0.99) * ms, (double)longest / 1e6,
        (unsigned long long)late, (double)(processor_time() - processor_before) / each, (double)waited / each);
}

void kit_pace_note(uint64_t now, uint64_t wait)
{
    static _Atomic int wanted; /* 1: yes, 2: no */
    int want = wanted;
    if (!want) {
        const char *trace = getenv("KIT_TRACE");
        want = trace && *trace ? 1 : 2;
        int none = 0;
        if (atomic_compare_exchange_strong(&wanted, &none, want) && want == 1) processor_before = processor_time(), atexit(report);
    }
    if (want != 1) return;
    const uint64_t before = atomic_exchange(&last, now), took = now > before ? now - before : 0;
    if (!before) return;
    ++pictures, waited += wait, late += took > 50000000;
    ++taken[took / STEP < STEPS ? took / STEP : STEPS - 1];
    for (uint64_t most = longest; took > most && !atomic_compare_exchange_weak(&longest, &most, took);) {}
}
