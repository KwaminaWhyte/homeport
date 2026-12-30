/* When the display shows its pictures. Only a program with a limit on its pictures asks: the answer comes from a thread that macOS runs once
 * for each refresh. */
#include "pace.h"

#ifdef __APPLE__
#pragma clang diagnostic ignored "-Wdeprecated-declarations" /* the newer one needs a view, macOS 14 and Objective-C */
#include <CoreVideo/CVDisplayLink.h>
#include <mach/mach_time.h>
#include <stdatomic.h>

static _Atomic uint64_t shown_at, one_refresh;

static CVReturn refreshed(CVDisplayLinkRef link, const CVTimeStamp *now, const CVTimeStamp *output, CVOptionFlags in, CVOptionFlags *out, void *user)
{
    (void)link, (void)in, (void)out, (void)user;
    static mach_timebase_info_data_t base;
    if (!base.denom) mach_timebase_info(&base);
    const uint64_t since = (mach_absolute_time() - now->hostTime) * base.numer / base.denom;
    if (output->videoTimeScale > 0 && output->videoRefreshPeriod > 0)
        one_refresh = (uint64_t)output->videoRefreshPeriod * 1000000000u / (uint64_t)output->videoTimeScale;
    shown_at = SDL_GetTicksNS() - since;
    return kCVReturnSuccess;
}

bool kit_beat(uint64_t *at, uint64_t *refresh)
{
    static CVDisplayLinkRef link;
    static bool asked;
    if (!asked) {
        asked = true;
        if (CVDisplayLinkCreateWithActiveCGDisplays(&link)) link = NULL;
        else if (CVDisplayLinkSetOutputCallback(link, refreshed, NULL) || CVDisplayLinkStart(link)) CVDisplayLinkRelease(link), link = NULL;
    }
    *at = shown_at, *refresh = one_refresh;
    return link && *at && *refresh && SDL_GetTicksNS() - *at < 1000000000u; /* none while the display sleeps */
}
#else
bool kit_beat(uint64_t *at, uint64_t *refresh) { return *at = *refresh = 0, false; }
#endif
