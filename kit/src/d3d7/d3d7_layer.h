#ifndef D3D7_LAYER_H
#define D3D7_LAYER_H

#include "../window/view.h"

#include <SDL3/SDL.h>

/* SDL's drawing and Direct3D's each have a view in the window, and SDL's is in front. */
void kit_d3d7_show_layer(SDL_Renderer *renderer, KitView view);

#endif
