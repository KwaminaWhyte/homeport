/* How long the game was played. Players start it from Finder and the Dock too, so the game counts by itself, and Homeport only
 * reads. Each line of kit-played.txt is a span, "<from> <to>" in seconds since 1970, while the game was in front of the other
 * programs and the Mac was awake. The line is written when the span begins, and its end is put forward every few seconds in
 * place. So a program that crashes loses those seconds at most, and none are added.
 * Several programs of one game may run at a time. Each has lines of its own, and whoever adds up counts a moment once.
 * All of it is on a thread that does nothing else. */
#include "person.h"
#include "quiet.h"

#include <SDL3/SDL.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

enum { EVERY = 5000, SPAN = 22 };

KitPlayedNews kit_played_look(KitPlayed *played, int64_t wall, uint64_t awake, bool front)
{
    if (!front) return played->open = false, KIT_PLAYED_NOTHING;
    /* When the two clocks went on by different times, the Mac slept or its clock was set. That time is nobody's play. */
    int64_t apart = (wall - played->to) * 1000 - (int64_t)(awake - played->awake);
    bool whole = played->open && apart > -2000 && apart < 2000 && awake - played->awake < 4 * EVERY;
    if (!whole) played->from = wall;
    played->to = wall, played->awake = awake, played->open = true;
    return whole ? KIT_PLAYED_ON : KIT_PLAYED_NEW;
}

static bool (*in_front)(void);
static int look_every;

static void *watch(void *unused)
{
    (void)unused;
    char path[4096], line[SPAN + 2];
    KitPlayed played = {0};
    int more = -1, there = -1; /* one to add lines, one to change them: writing at a place is not possible with the first */
    off_t place = 0;
#ifdef __APPLE__
    pthread_setname_np("kit played");
    pthread_set_qos_class_self_np(QOS_CLASS_UTILITY, 0);
#endif
    for (;; usleep((useconds_t)look_every * 1000)) {
        KitPlayedNews news = kit_played_look(&played, time(NULL), kit_quiet_now(), in_front());
        if (news == KIT_PLAYED_NOTHING) continue;
        if (more < 0) {
            if (!kit_person_file(path, sizeof path, "kit-played.txt")) return NULL;
            more = open(path, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
            there = open(path, O_WRONLY | O_CLOEXEC);
            if (more < 0 || there < 0) return NULL; /* a play that cannot be counted is still a play */
        }
        snprintf(line, sizeof line, "%010lld %010lld\n", (long long)played.from, (long long)played.to);
        if (news == KIT_PLAYED_NEW) {
            if (write(more, line, SPAN) != SPAN) played.open = false;
            else place = lseek(more, 0, SEEK_CUR) - SPAN;
        } else if (pwrite(there, line, SPAN, place) != SPAN) played.open = false;
    }
    return NULL;
}

void kit_played_watch(bool (*front)(void), int every)
{
    static bool started;
    pthread_t thread;
    if (started) return;
    started = true, in_front = front, look_every = every;
    if (!pthread_create(&thread, NULL, watch, NULL)) pthread_detach(thread);
}

static bool window_in_front(void) { return SDL_GetKeyboardFocus() != NULL; }
void kit_played_start(void) { if (kit_person_plays()) kit_played_watch(window_in_front, EVERY); }
