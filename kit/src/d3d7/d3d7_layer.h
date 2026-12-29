#ifndef D3D7_LAYER_H
#define D3D7_LAYER_H

#include <SDL3/SDL.h>
#include <stdbool.h>

/* SDL's drawing and Direct3D's each have a view in the window, and SDL's is in front. */
void kit_d3d7_hide_layer(SDL_Renderer *renderer, bool hidden);

#endif
