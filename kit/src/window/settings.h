/* What the player has chosen for this program: see settings.c. Without a settings file every answer is the usual one. */
#ifndef KIT_SETTINGS_H
#define KIT_SETTINGS_H

#include <SDL3/SDL.h>
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif

void kit_settings_start(void);                     /* once, after SDL_Init */
void kit_settings_follow(void);                    /* often, on the main thread */
void kit_settings_sound(SDL_AudioDeviceID device); /* for each sound device that is opened */
SDL_Keycode kit_settings_key(SDL_Keycode key);      /* what a key does for this player */
SDL_ScaleMode kit_settings_scale(SDL_ScaleMode usual);
int kit_settings_limit(void); /* the most pictures a second that the player wants, 0 for no limit */
/* A window of a fixed size that fills the screen: its picture is scaled, and the program is not told. */
bool kit_settings_sharp(void); /* unless the player wants fewer pixels, and a faster game */
bool kit_settings_fitted(void);
SDL_FRect kit_settings_area(int width, int height, bool pixels); /* where a picture of that size goes in the window */

#ifdef __cplusplus
}
#endif
#endif
