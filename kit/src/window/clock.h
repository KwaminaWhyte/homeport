#ifndef KIT_CLOCK_H
#define KIT_CLOCK_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Milliseconds since the start. With --clock virtual, time moves only when the program waits or finds no
 * message, and starts at a fixed date, so a run is the same every time and as fast as the computer can go. */
uint64_t kit_ticks(void);
uint64_t kit_ticks_ns(void);
void kit_clock_virtual(void);
bool kit_clock_is_virtual(void);
/* Moves a virtual clock forward to this time. False when the clock is real and the caller must wait. */
int kit_clock_skip_to(uint64_t ticks);
int kit_clock_advance(uint64_t ticks); /* the same, without letting other threads run */
/* Set when a program's threads take turns on this one (converted programs): runs the others until the given time,
 * or gives each one turn when it has passed. False when none wanted it. */
extern int (*kit_other_threads)(uint64_t until);

#ifdef __cplusplus
}
#endif
#endif
