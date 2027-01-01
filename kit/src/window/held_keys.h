#pragma once
#include <stdbool.h>

/* SDL_Init for the kit's window. A key that is held repeats, as on Windows. SDL 3.4 would leave the Mac's menu of accents to it, which
 * comes for a letter such as Z when the program takes typed text, and the kit always does, because games read WM_CHAR too. */
bool kit_start_video(void);
