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
bool kit_screen_pretend(const char *size); /* --screen 1512x945@2: the display of a hidden run, in window units, and its real pixels to each */
/* On Windows a program that says it knows about sharp displays is told of every pixel, and any other one of a smaller screen that is then
 * drawn larger. Here the smaller one is counted in window units. The player can keep a game at that (`sharp 0` in kit-settings.txt). */
bool kit_screen_says_sharp(const char *manifest, size_t size);
void kit_screen_sharp(void);
SDL_Point kit_screen_told(void); /* the screen as this program knows it */
void kit_screen_look(void); /* tells the program's side how large the display is: at the start, and when that changes */
SDL_Rect kit_screen_room(void); /* the part that the menu bar and the Dock leave to windows */
/* A window without a border that is as large as the screen keeps that size, as on Windows. The Mac shows it as large as there is room. */
bool kit_covers_screen(unsigned style, int width, int height);
SDL_Point kit_screen_shown(unsigned style, int width, int height); /* how large the Mac's window for it is */
float kit_screen_notch(void); /* the height of the strip beside the camera, in window units; 0 without one */

/* The real pixels of the window, and the left, top, right and bottom of the part where Direct3D shows its picture. */
bool kit_picture_area(uint32_t *width, uint32_t *height, int32_t area[4]);

#ifdef __cplusplus
}
#endif
#endif
