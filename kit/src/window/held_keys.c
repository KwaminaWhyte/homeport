#include "held_keys.h"

#include <SDL3/SDL.h>

bool kit_start_video(void)
{
    SDL_SetHint(SDL_HINT_MAC_PRESS_AND_HOLD, "0"); /* read once, by SDL_Init */
    return SDL_Init(SDL_INIT_VIDEO);
}
