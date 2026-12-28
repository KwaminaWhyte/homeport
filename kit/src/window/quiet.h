/* Notices a program that has stopped answering, and writes down where it is: see quiet.c. */
#ifndef KIT_QUIET_H
#define KIT_QUIET_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void kit_quiet_start(void);        /* once, on the main thread. Does nothing on a virtual clock */
void kit_quiet_alive(void);        /* a picture was shown, or the program asked for a message. Any thread; costs next to nothing */
void kit_quiet_seen(bool can_be);  /* false while the window is hidden, minimized or covered */
void kit_quiet_outside(bool on);   /* true while the Mac or the player holds the program up: a message box, the title bar held down */
uint64_t kit_quiet_now(void);      /* milliseconds of real time that the Mac was awake */

/* For a converted program: writes one line for each of its own threads. Called on another thread than the program's, so it
 * may only read what is safe to read there. */
extern void (*kit_quiet_threads)(void (*line)(const char *text));
extern int kit_quiet_after; /* ms without a sign of life that make a report. Tests set less */

/* What decides, apart from the clock and the threads. `beats` counts the signs of life. */
typedef struct KitQuiet { uint64_t looked, since, beats; bool told; } KitQuiet;
typedef enum { KIT_QUIET_NOTHING, KIT_QUIET_TELL, KIT_QUIET_BACK } KitQuietNews;
KitQuietNews kit_quiet_look(KitQuiet *quiet, uint64_t now, uint64_t beats, bool counts, uint64_t after);

#ifdef __cplusplus
}
#endif
#endif
