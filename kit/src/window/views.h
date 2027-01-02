#ifndef KIT_VIEWS_H
#define KIT_VIEWS_H

#include "view.h"

#include <SDL3/SDL.h>

#define KIT_METAL_VIEW "kit.metal_view" /* the property of the SDL window that keeps the view of Direct3D or OpenGL */

/* SDL's drawing and that of Direct3D or OpenGL each have a view in the window, and SDL's is in front. */
void *kit_metal_layer(void); /* NULL without a window that can be seen */
void kit_show_views(SDL_Renderer *renderer, KitView view);
void kit_guard_view(SDL_Window *window); /* keeps SDL from giving the view of Direct3D or OpenGL to a new renderer */

#endif
