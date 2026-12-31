/* The Mac's display as a program is told about it: see screen.c. */
#ifndef KIT_SCREEN_H
#define KIT_SCREEN_H

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

SDL_Point kit_screen_size(bool pixels); /* what a program that fills the screen can show */
SDL_Point kit_screen_below(const SDL_DisplayMode *mode, float notch, bool pixels);
float kit_screen_notch(void); /* the height of the strip beside the camera, in window units; 0 without one */

/* The real pixels of the window, and the left, top, right and bottom of the part where Direct3D shows its picture. */
bool kit_picture_area(uint32_t *width, uint32_t *height, int32_t area[4]);

#ifdef __cplusplus
}
#endif
#endif
