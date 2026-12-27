/* Included before every game source. The Mac and Linux C libraries have functions that Windows does
 * not, so games use those names for their own. The system headers come first, then the names move. */
#ifndef KIT_GAME_NAMES_H
#define KIT_GAME_NAMES_H

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define KIT_GAME_PRELUDE
#include <windows.h>
#undef KIT_GAME_PRELUDE

#define random game_random
/* A windowed program starts at WinMain, even if its source has a main for other builds. */
#define main game_main

/* time() follows the kit's clock, which a test can make virtual. */
#ifdef __cplusplus
#include <ctime>
extern "C" long kit_time(void *out);
namespace std { using ::kit_time; }
#else
#include <time.h>
long kit_time(void *out);
#endif
#define time(out) kit_time(out)

#endif
