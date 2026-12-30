/* What the kit writes down about real plays: the time played, which a crash neither loses nor adds to, and how the last run
 * ended. This program starts itself again as the games that play, crash and end. */
#include "../../kit/src/window/clock.h"
#include "../../kit/src/window/kit.h"
#include "../../kit/src/window/person.h"

#include <SDL3/SDL.h>
#include <windows.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

const char kit_program_name[] = "person_test";

#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)

extern char **environ;
static char played[4096], last[4096];

static bool always(void) { return true; }
static bool never(void) { return false; }
static bool now_and_then(void) { return SDL_GetTicks() / 1000 % 2 == 0; }

/* As a game: what it is told to be. */
static int play(const char *how)
{
    if (!strcmp(how, "plays")) kit_played_watch(always, 50), SDL_Delay(60000);
    if (!strcmp(how, "behind")) kit_played_watch(never, 50), SDL_Delay(1500);
    if (!strcmp(how, "comes and goes")) kit_played_watch(now_and_then, 50), SDL_Delay(3500);
    if (!strcmp(how, "hidden")) {
        if (!SDL_Init(SDL_INIT_VIDEO)) return 9;
        kit_played_start(), kit_last_start();
        SDL_Delay(1500);
        return 0;
    }
    kit_last_begin();
    if (!strcmp(how, "waits")) SDL_Delay(800);
    if (!strcmp(how, "crashes")) signal(SIGABRT, SIG_DFL), raise(SIGKILL);
    if (!strcmp(how, "stops")) kit_tell("converted program stopped: %s\n", "it called Nothing in KERNEL32"), _exit(70);
    if (!strcmp(how, "ends itself")) TerminateProcess(GetCurrentProcess(), 0);
    if (!strcmp(how, "asks")) kit_tell("message \"Quit\": Really?\n"), kit_last_message();
    if (!strcmp(how, "fails")) {
        kit_tell("message \"Sorry\": No joystick.\n"), kit_last_message();
        kit_tell("converted program ended with exit code %d\n", 6);
        exit(6);
    }
    return 0;
}

static pid_t start(const char *self, const char *how)
{
    pid_t child = 0;
    char *arguments[] = {(char *)(uintptr_t)self, (char *)(uintptr_t)how, NULL};
    return posix_spawn(&child, self, NULL, NULL, arguments, environ) ? 0 : child;
}
static int over(pid_t child)
{
    int status = 0;
    return waitpid(child, &status, 0) == child ? status : -1;
}
static int code_of(pid_t child)
{
    int status = over(child);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}
static char *text_of(const char *path)
{
    size_t size;
    return SDL_LoadFile(path, &size);
}

/* The lines of kit-played.txt, or -1 when one is not as it should be. */
static int spans(long long from[8], long long to[8])
{
    char *text = text_of(played), *at = text;
    int count = 0, used = 0;
    for (; at && *at; at += used, ++count) {
        if (count == 8 || sscanf(at, "%10lld %10lld%n", &from[count], &to[count], &used) != 2 || used != 21 || at[used++] != '\n' || to[count] < from[count]) return SDL_free(text), -1;
    }
    SDL_free(text);
    return count;
}

static int decisions(void)
{
    KitPlayed p = {0};
    int64_t wall = 1000000;
    uint64_t awake = 5000;
    CHECK(kit_played_look(&p, wall, awake, false) == KIT_PLAYED_NOTHING);
    CHECK(kit_played_look(&p, wall += 5, awake += 5000, true) == KIT_PLAYED_NEW && p.from == wall && p.to == wall);
    for (int i = 0; i < 10; ++i) CHECK(kit_played_look(&p, wall += 5, awake += 5000, true) == KIT_PLAYED_ON);
    CHECK(p.to - p.from == 50);
    CHECK(kit_played_look(&p, wall += 5, awake += 5000, false) == KIT_PLAYED_NOTHING && p.to - p.from == 50); /* behind another program */
    CHECK(kit_played_look(&p, wall += 5, awake += 5000, true) == KIT_PLAYED_NEW && p.from == wall);
    CHECK(kit_played_look(&p, wall += 28800, awake += 5000, true) == KIT_PLAYED_NEW && p.from == wall); /* the Mac slept all night */
    CHECK(kit_played_look(&p, wall += 5, awake += 5000, true) == KIT_PLAYED_ON);
    CHECK(kit_played_look(&p, wall -= 3600, awake += 5000, true) == KIT_PLAYED_NEW && p.from == wall); /* the clock was set back */
    CHECK(kit_played_look(&p, wall += 600, awake += 600000, true) == KIT_PLAYED_NEW && p.from == wall); /* the program was stopped */
    return 0;
}

static int the_time(const char *self)
{
    long long from[8], to[8];
    int64_t before = time(NULL);
    pid_t one = start(self, "plays");
    SDL_Delay(500);
    pid_t two = start(self, "plays"); /* another program of the same game */
    SDL_Delay(2500);
    CHECK(one && two && !kill(one, SIGKILL));
    int64_t killed = time(NULL);
    SDL_Delay(2100);
    CHECK(!kill(two, SIGKILL));
    int64_t after = time(NULL);
    CHECK(over(one) > 0 && over(two) > 0);
    CHECK(spans(from, to) == 2);
    CHECK(from[0] >= before && to[0] <= killed && to[0] - from[0] >= 2 && to[0] - from[0] <= 4); /* it crashed: nothing lost, nothing added */
    CHECK(to[1] <= after && to[1] - from[1] >= 4 && to[1] - from[1] <= 6);
    CHECK(!over(start(self, "behind")) && spans(from, to) == 2);
    CHECK(!over(start(self, "comes and goes")));
    int count = spans(from, to);
    CHECK(count == 4 || count == 5); /* each time in front has a line, and the lines before are as they were */
    CHECK(to[1] - from[1] >= 4 && to[2] - from[2] <= 1);
    SDL_RemovePath(played);
    CHECK(!over(start(self, "hidden")) && spans(from, to) == 0 && !text_of(played) && !text_of(last));
    return 0;
}

static int the_end(const char *self)
{
    char head[64];
    pid_t child = start(self, "crashes");
    snprintf(head, sizeof head, "== %d ", (int)child);
    CHECK(over(child) == SIGKILL);
    char *text = text_of(last);
    CHECK(text && !strncmp(text, head, strlen(head)) && strchr(text, '\n')[1] == 0); /* nothing but that it began */
    CHECK(code_of(start(self, "stops")) == 70);
    text = text_of(last);
    CHECK(text && !strcmp(strchr(text, '\n'), "\nconverted program stopped: it called Nothing in KERNEL32\n")); /* only of this run */
    CHECK(code_of(start(self, "fails")) == 6);
    text = text_of(last);
    CHECK(text && strstr(text, "\nmessage \"Sorry\": No joystick.\nconverted program ended with exit code 6\n") && !strstr(text, "stopped"));
    CHECK(!over(start(self, "ends itself")) && !text_of(last));
    CHECK(!over(start(self, "asks")) && !text_of(last)); /* a good end, whatever it asked */
    pid_t launcher = start(self, "waits");
    SDL_Delay(300);
    CHECK(over(start(self, "stops")) > 0 && !over(launcher));
    text = text_of(last);
    CHECK(text && strstr(text, "it called Nothing")); /* the launcher ended well after that, and leaves it there */
    CHECK(!over(start(self, "good")) && !text_of(last));
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 1) return play(argv[1]);
    CHECK(kit_person_file(played, sizeof played, "kit-played.txt") && kit_person_file(last, sizeof last, "kit-last.txt"));
    SDL_RemovePath(played), SDL_RemovePath(last);
    if (decisions() || the_time(argv[0]) || the_end(argv[0])) return 1;
    CHECK(SDL_Init(SDL_INIT_VIDEO) && !kit_person_plays());
    return 0;
}
