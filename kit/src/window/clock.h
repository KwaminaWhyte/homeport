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
void kit_clock_real(void);
bool kit_clock_is_virtual(void);
/* Moves a virtual clock forward to this time. False when the clock is real and the caller must wait. */
int kit_clock_skip_to(uint64_t ticks);
int kit_clock_advance(uint64_t ticks); /* the same, without letting other threads run */
/* Set when a program's threads take turns on this one (converted programs): runs the others until the given time,
 * or gives each one turn when it has passed. False when none wanted it. */
extern int (*kit_other_threads)(uint64_t until);
extern void (*kit_handle_sent)(void); /* what other threads have sent to windows of this one, before it looks for messages */
extern bool kit_threads_take_turns; /* a converted program, even while it has only one */

/* Sound that such a program plays follows a virtual clock as well: a sound device keeps real time, and would wake the program's threads at
 * another moment in each run. `moved` is told whenever the clock has moved on, by at most `kit_clock_step` milliseconds when that is not 0. */
void kit_clock_tells(void (*moved)(void));
extern int kit_clock_step;

#ifdef __cplusplus
}
#endif
#endif
