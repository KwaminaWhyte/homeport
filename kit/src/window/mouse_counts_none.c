/* Where the movement from SDL is all there is. */
#include "mouse_counts.h"

void kit_counts_follow(bool on) { (void)on; }
bool kit_counts_of(const SDL_MouseMotionEvent *event, float *across, float *down) { (void)event, (void)across, (void)down; return false; }
bool kit_counts_left(float *across, float *down) { (void)across, (void)down; return false; }
