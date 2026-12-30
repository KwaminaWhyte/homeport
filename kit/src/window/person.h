/* What the kit writes down for Homeport about real plays: see person.c, played.c and last_time.c. */
#ifndef KIT_PERSON_H
#define KIT_PERSON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Whether somebody plays. False in runs without a visible window, with test options or on a virtual clock: those write nothing. */
bool kit_person_plays(void);
/* "<home>/Library/Application Support/<program>/<name>", with its folder made. False without a home. */
bool kit_person_file(char *out, size_t size, const char *name);

/* played.c: spans of time in which the game was played, in kit-played.txt */
void kit_played_start(void);
typedef struct KitPlayed { int64_t from, to; uint64_t awake; bool open; } KitPlayed;
typedef enum { KIT_PLAYED_NOTHING, KIT_PLAYED_NEW, KIT_PLAYED_ON } KitPlayedNews;
/* What decides: the wall clock in seconds, milliseconds that the Mac was awake, and whether the game is in front. */
KitPlayedNews kit_played_look(KitPlayed *played, int64_t wall, uint64_t awake, bool front);
void kit_played_watch(bool (*front)(void), int every); /* for tests: starts whoever plays. `every` in ms */

/* last_time.c: how the last run ended, in kit-last.txt, when it did not end well */
void kit_last_start(void);
void kit_last_told(const char *text); /* by kit_tell */
void kit_last_message(void);          /* what was told last was only a message box, and no reason to end */
void kit_last_end(void);              /* the program ends itself now, without what exit() does */
void kit_last_begin(void);            /* for tests: starts whoever plays */

#ifdef __cplusplus
}
#endif
#endif
