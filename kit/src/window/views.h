#ifndef KIT_VIEWS_H
#define KIT_VIEWS_H

#include "view.h"

#include <SDL3/SDL.h>

/* SDL's drawing and that of Direct3D or OpenGL each have a view in the window, and SDL's is in front. */
void *kit_metal_layer(void); /* NULL without a window that can be seen */
void kit_show_views(SDL_Renderer *renderer, KitView view);

#endif
