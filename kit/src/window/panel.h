/* The panel over the game with what numbers.h knows. Like the label it is a view of the Mac's above the game's own: nothing is drawn
 * into the game's picture, and pictures of --shot never have it. */
#ifndef KIT_PANEL_H
#define KIT_PANEL_H

#include "numbers.h"

#include <SDL3/SDL.h>
#ifdef __cplusplus
extern "C" {
#endif

/* On the main thread, often: puts the panel over what the window shows, or takes it away. False when the window has no room for it. */
bool kit_panel_show(SDL_Window *window, bool on);
/* On the thread of the numbers. NULL while there are none yet; `all`: not only the graph. */
void kit_panel_draw(const KitNumbers *numbers, bool all);

#ifdef __cplusplus
}
#endif
#endif
