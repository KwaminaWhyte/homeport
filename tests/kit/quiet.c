/* A program that shows nothing and asks for nothing is reported once, with the reason it stands still, and again when it
 * goes on. Nothing is said while it cannot be seen, shows a message box, or was itself stopped. */
#include <windows.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../kit/src/window/kit.h"
#include "../../kit/src/window/pace.h"
#include "../../kit/src/window/quiet.h"

const char kit_program_name[] = "quiet_test";

#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static char path[4096];

static int count(const char *text, const char *what)
{
    int found = 0;
    for (; text && (text = strstr(text, what)); ++text) ++found;
    return found;
}
static char *read_log(void)
{
    size_t size;
    return SDL_LoadFile(path, &size);
}

/* What is looked for in the stack of the report. */
__attribute__((noinline)) void a_long_load(int milliseconds)
{
    SDL_Delay((Uint32)milliseconds);
    __asm__ volatile("");
}

static int decisions(void)
{
    KitQuiet q = {.looked = 1000, .since = 1000};
    uint64_t now = 1000, beats = 0;
    for (int i = 1; i < 10; ++i) CHECK(kit_quiet_look(&q, now += 1000, beats, true, 10000) == KIT_QUIET_NOTHING);
    CHECK(kit_quiet_look(&q, now += 1000, beats, true, 10000) == KIT_QUIET_TELL);
    for (int i = 0; i < 100; ++i) CHECK(kit_quiet_look(&q, now += 1000, beats, true, 10000) == KIT_QUIET_NOTHING); /* once */
    CHECK(kit_quiet_look(&q, now += 1000, ++beats, true, 10000) == KIT_QUIET_BACK);
    for (int i = 0; i < 100; ++i) CHECK(kit_quiet_look(&q, now += 1000, ++beats, true, 10000) == KIT_QUIET_NOTHING);
    for (int i = 0; i < 100; ++i) CHECK(kit_quiet_look(&q, now += 1000, beats, false, 10000) == KIT_QUIET_NOTHING); /* hidden */
    for (int i = 1; i < 10; ++i) CHECK(kit_quiet_look(&q, now += 1000, beats, true, 10000) == KIT_QUIET_NOTHING); /* it counts from there */
    CHECK(kit_quiet_look(&q, now += 60000, beats, true, 10000) == KIT_QUIET_NOTHING); /* the whole program was stopped */
    for (int i = 1; i < 10; ++i) CHECK(kit_quiet_look(&q, now += 1000, beats, true, 10000) == KIT_QUIET_NOTHING);
    CHECK(kit_quiet_look(&q, now += 1000, beats, true, 10000) == KIT_QUIET_TELL); /* the next one has its own */
    return 0;
}

int main(void)
{
    if (decisions()) return 1;
    snprintf(path, sizeof path, "%s/Library/Application Support/quiet_test/kit-log.txt", getenv("HOME"));
    SDL_RemovePath(path);
    CHECK(SDL_Init(SDL_INIT_VIDEO));
    kit_quiet_after = 1000;
    kit_quiet_start();
    for (int i = 0; i < 15; ++i) kit_quiet_alive(), SDL_Delay(100);
    CHECK(!read_log());
    kit_quiet_outside(true); /* as a message box does */
    SDL_Delay(1600);
    kit_quiet_outside(false);
    kit_quiet_seen(false);
    SDL_Delay(1600);
    kit_quiet_seen(true);
    CHECK(!read_log());

    a_long_load(2600);
    kit_pace_frame(); /* a picture is a sign of life */
    MSG message;
    for (int i = 0; i < 5; ++i) SDL_Delay(100), PeekMessageA(&message, NULL, 0, 0, PM_REMOVE); /* and so is this */
    char *text = read_log();
    CHECK(text);
    CHECK(count(text, "== ") == 2 && count(text, "no answer for 1 seconds") == 1 && count(text, "answers again after") == 1);
    CHECK(strstr(text, "may only be loading"));
#ifdef __APPLE__
    CHECK(strstr(text, "a_long_load") && strstr(text, "The main thread is waiting"));
#endif
    CHECK(!strstr(text, "/Users/") && !strstr(text, getenv("HOME")));
    SDL_free(text);
    return 0;
}
