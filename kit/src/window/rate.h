/* The pictures a second, shown over the game: see rate.c. */
#ifndef KIT_RATE_H
#define KIT_RATE_H

#include <SDL3/SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

void kit_rate_show(bool on);
bool kit_rate_shown(void);
void kit_rate_frame(void);              /* for each picture, on any thread. Costs next to nothing */
void kit_rate_step(void);               /* often, on the main thread */
int kit_rate_take(uint64_t now);        /* what to show, or -1 while there is nothing new; `now` in nanoseconds */

/* rate_label_darwin.m: a small label above everything in the window. NULL takes it away. */
void kit_rate_label(SDL_Window *window, const char *text);

#ifdef __cplusplus
}
#endif
#endif
