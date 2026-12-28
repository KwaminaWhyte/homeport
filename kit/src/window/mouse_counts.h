/* How far the mouse itself went, before the Mac makes a fast hand go further. SDL only has the movement after that. It
 * comes with the events that the Mac gives this program anyway, so the player is asked for nothing. */
#ifndef KIT_MOUSE_COUNTS_H
#define KIT_MOUSE_COUNTS_H

#include <SDL3/SDL.h>
#include <stdbool.h>

void kit_counts_follow(bool on); /* while a program holds the mouse */
/* For a movement from SDL: its own numbers in, the mouse's out. False: they stay as they are, for the Mac has none. True:
 * the event's x and y are no place, also when the program has let go of the mouse since. */
bool kit_counts_of(const SDL_MouseMotionEvent *event, float *across, float *down);
/* What is left after all events: movement too small for SDL to have told of. */
bool kit_counts_left(float *across, float *down);

/* The parts, for tests. An event is a CGEventRef, or NULL. */
typedef struct MouseCounts {
    double across, down; /* not given to the program yet */
    uint64_t last;       /* the time of the last event counted, which may be seen twice */
    bool had;            /* and whether it had numbers */
} MouseCounts;
bool kit_counts_add(MouseCounts *counts, const void *event);
void kit_counts_stamp(MouseCounts *counts, const void *event, SDL_MouseMotionEvent *motion);
bool kit_counts_take(MouseCounts *counts, float *across, float *down);

#endif
