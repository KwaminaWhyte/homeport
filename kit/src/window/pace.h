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

int kit_pace_rate(SDL_WindowFlags window, float refresh);              /* the most pictures a second */
uint64_t kit_pace_wait(uint64_t *next, uint64_t now, int rate);        /* nanoseconds to wait before this one */
bool kit_pace_memory_is_gone(uint64_t used, uint64_t computer);        /* bytes */

#ifdef __cplusplus
}
#endif
#endif
