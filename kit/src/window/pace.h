/* Keeps a program from taking the whole Mac: see pace.c. */
#ifndef KIT_PACE_H
#define KIT_PACE_H

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

void kit_pace_frame(void); /* before each picture that is shown, on the thread that shows it */
/* The same after a picture, from a call of the program's where its other threads may run: they get the time of the wait, and one turn at least.
 * Many fill a short sound buffer there. */
void kit_pace_with_threads(void);
/* The same in two parts, for a picture that is shown inside a library: no other thread of the program may run in there. The first part leaves
 * the wait to the second, which comes after the library's call, or else to the next picture. */
void kit_pace_inside(void);
void kit_pace_rest(bool shown); /* a call that failed has no wait */
uint64_t kit_pace_due(void); /* what they all do before they wait, and how long that is in nanoseconds */

void kit_pace_note(uint64_t now, uint64_t wait); /* pace_report.c: a picture is shown, and what follows is held back so long */
#ifndef __cplusplus
double kit_pace_part(const _Atomic uint32_t *counts, int size, double part); /* the first place that `part` of all counts lie at or before */
#endif

int kit_pace_rate(SDL_WindowFlags window, float refresh);              /* the most pictures a second */
uint64_t kit_pace_wait(uint64_t *next, uint64_t now, int rate);        /* nanoseconds to wait before this one */
/* The same with a limit that the player has chosen. The next picture is begun `every` nanoseconds after this one, always at a refresh of the
 * display, one of which was at `beat`. A late picture takes the next refresh, and what it lost is not made up for. */
uint64_t kit_pace_limited(uint64_t *next, uint64_t now, uint64_t beat, uint64_t refresh, uint64_t every);
uint64_t kit_pace_every(uint64_t refresh, int limit);        /* a whole number of refreshes, so many that there are no more pictures than that */
bool kit_beat(uint64_t *at, uint64_t *refresh);              /* beat.c: when the display last showed a picture, and how long it shows one */
bool kit_pace_memory_is_gone(uint64_t used, uint64_t computer);        /* bytes */

#ifdef __cplusplus
}
#endif
#endif
