/* A program is held to what the display can show, and to less when its window is behind another or cannot be seen. */
#include <windows.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../../kit/src/window/clock.h"
#include "../../kit/src/window/kit.h"
#include "../../kit/src/window/pace.h"
#include "../../kit/src/window/settings.h"
#include "../../kit/src/window/window.h"

const char kit_program_name[] = "pace_test";

#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static Uint64 time_of(int pictures)
{
    kit_pace_frame();
    Uint64 start = SDL_GetTicksNS();
    for (int i = 0; i < pictures; ++i) kit_pace_frame();
    return (SDL_GetTicksNS() - start) / 1000000;
}

/* A converted program's other threads: they get the time of the wait, and use a part of it. */
static uint64_t given;
static int turns;
static int others(uint64_t until)
{
    const uint64_t now = kit_ticks();
    given += until > now ? until - now : 0, ++turns;
    SDL_Delay(1);
    return 1;
}

/* A limit that the player has chosen: pictures begin at the display's refreshes, evenly, and never more than that. */
static int limits(void)
{
    const uint64_t second = 1000000000ull;
    static const struct { double display; int limit, refreshes; } rates[] = {
        {120, 30, 4}, {120, 40, 3}, {120, 60, 2}, {60, 30, 2}, {60, 40, 2}, {59.94, 60, 1}, {59.94, 30, 2}, {144, 40, 4}, {75, 60, 2}, {60, 1, 60}, {50, 60, 1}};
    for (size_t i = 0; i < sizeof rates / sizeof *rates; ++i) {
        const uint64_t one = (uint64_t)(1e9 / rates[i].display), every = kit_pace_every(one, rates[i].limit);
        CHECK(every == one * (uint64_t)rates[i].refreshes);
        /* Work that takes from nothing to nearly all of the time, and a beat that drifts and is told a little late. */
        uint64_t next = 0, now = 5 * second, begun = now + kit_pace_limited(&next, now, 12345, one, every);
        CHECK((begun - 12345) % one == 0);
        for (int n = 0; n < 200; ++n) {
            now = begun + every * (uint64_t)(n * 37 % 90) / 100;
            const uint64_t start = now + kit_pace_limited(&next, now, 12345 + (uint64_t)n * 100, one, every);
            CHECK(start - begun >= every - 200 && start - begun <= every + 200);
            begun = start;
        }
        /* A late one begins at the next refresh, and the one after it does not hurry. */
        now = begun + every + one / 2;
        const uint64_t late = now + kit_pace_limited(&next, now, 12345, one, every);
        CHECK(late > now && late - now <= one && next == late + every);
        CHECK(kit_pace_limited(&next, late, 12345, one, every) == every);
    }
    return 0;
}

/* The same through the player's file, with this Mac's own display. */
static int limit_chosen(void)
{
    char home[] = "/tmp/pace_test.XXXXXX", path[256];
    CHECK(mkdtemp(home) && !setenv("HOME", home, 1));
    static const char *const parts[] = {"/Library", "/Application Support", "/pace_test"};
    snprintf(path, sizeof path, "%s", home);
    for (int i = 0; i < 3; ++i) strlcat(path, parts[i], sizeof path), mkdir(path, 0700);
    strlcat(path, "/kit-settings.txt", sizeof path);
    CHECK(!kit_settings_limit());
    static const struct { const char *line; int limit; } lines[] = {{"limit\t0\n", 0}, {"limit\t-30\n", 0}, {"limit\t9\n", 0}, {"limit\t1001\n", 0}, {"limit\t99999999999999999999\n", 0},
        {"limit\t30.5\n", 0}, {"limit\tfast\n", 0}, {"limit\t\n", 0}, {"limit\n", 0}, {"limit\t10\n", 10}, {"limit\t60\nlimit\t40\n", 40}, {"volume\t60\nlimit\t30", 30}};
    for (size_t i = 0; i < sizeof lines / sizeof *lines; ++i) {
        FILE *file = fopen(path, "w");
        CHECK(file && fputs(lines[i].line, file) >= 0 && !fclose(file));
        kit_settings_start();
        CHECK(kit_settings_limit() == lines[i].limit);
    }
    const Uint64 limited = time_of(15);
    CHECK(limited >= 440 && limited < 900); /* 15 pictures at 30 a second */
    unlink(path);
    kit_settings_start();
    CHECK(!kit_settings_limit() && time_of(15) < limited);
    return 0;
}

int main(void)
{
    if (limits()) return 1;
    const SDL_WindowFlags front = SDL_WINDOW_INPUT_FOCUS;
    CHECK(kit_pace_rate(front, 120) == 126 && kit_pace_rate(front, 60) == 63 && kit_pace_rate(front, 0) == 63);
    CHECK(kit_pace_rate(0, 120) == 30);
    CHECK(kit_pace_rate(front | SDL_WINDOW_OCCLUDED, 120) == 20 && kit_pace_rate(SDL_WINDOW_MINIMIZED, 120) == 20 && kit_pace_rate(SDL_WINDOW_HIDDEN, 120) == 20);

    uint64_t next = 0, now = 5000000000ull, second = 1000000000ull;
    CHECK(!kit_pace_wait(&next, now, 100) && next == now + second / 100);
    CHECK(kit_pace_wait(&next, now + 4000000, 100) == 6000000);  /* early by 6 ms */
    CHECK(next == now + 20000000);                               /* and the one after is on time */
    CHECK(!kit_pace_wait(&next, now + 90000000, 100));           /* a late one does not wait */
    CHECK(kit_pace_wait(&next, now + 90000000, 100) == 10000000); /* nor does the next hurry */
    next = now + second;
    CHECK(kit_pace_wait(&next, now, 100) == 10000000); /* back in front after a slow time */

    CHECK(!kit_pace_memory_is_gone(17ull << 30, 24ull << 30) && kit_pace_memory_is_gone(19ull << 30, 24ull << 30));
    CHECK(!kit_pace_memory_is_gone(19ull << 30, 0));

    SDL_Init(SDL_INIT_VIDEO);
    WNDCLASSA type = {.lpfnWndProc = DefWindowProcA, .lpszClassName = "pace"};
    RegisterClassA(&type);
    HWND hwnd = CreateWindowA("pace", "pace", WS_OVERLAPPED, 0, 0, 200, 100, NULL, NULL, NULL, NULL);
    CHECK(hwnd && kit_shown());
    ShowWindow(hwnd, SW_SHOW);
    SDL_HideWindow(kit_shown());
    Uint64 unseen = time_of(10);
    CHECK(unseen >= 440); /* 10 pictures at 20 a second */
    SDL_ShowWindow(kit_shown());
    SDL_RaiseWindow(kit_shown());
    SDL_PumpEvents();
    CHECK(SDL_GetWindowFlags(kit_shown()) & SDL_WINDOW_INPUT_FOCUS);
    Uint64 seen = time_of(10);
    CHECK(seen >= 60 && seen < unseen);
    if (limit_chosen()) return 1;
    kit_other_threads = others;
    kit_pace_with_threads();
    given = 0, turns = 0;
    const Uint64 start = SDL_GetTicks();
    for (int i = 0; i < 10; ++i) kit_pace_with_threads();
    const Uint64 took = SDL_GetTicks() - start;
    CHECK(turns == 10 && given >= took / 2);    /* nearly all of the wait was theirs */
    CHECK(took + 20 >= seen && took <= seen + 100); /* and the pace is the same */
    given = 0, turns = 0;
    kit_pace_inside(), kit_pace_rest(true);
    const Uint64 inside = SDL_GetTicks();
    for (int i = 0; i < 10; ++i) {
        const int before = turns;
        kit_pace_inside();
        CHECK(turns == before); /* no thread's turn within the library */
        kit_pace_rest(true);
    }
    const Uint64 two_parts = SDL_GetTicks() - inside;
    CHECK(turns >= 10 && two_parts + 20 >= seen && two_parts <= seen + 100);
    const int tried = turns;
    kit_pace_inside();
    const Uint64 failed = SDL_GetTicksNS();
    kit_pace_rest(false); /* a picture that failed */
    CHECK(turns == tried && SDL_GetTicksNS() - failed < 1000000);
    kit_pace_rest(true); /* and nothing is left of it */
    CHECK(turns == tried);
    const Uint64 alone = SDL_GetTicks(); /* and the pace holds when nobody comes for the rest */
    for (int i = 0; i < 10; ++i) kit_pace_inside();
    CHECK(SDL_GetTicks() - alone + 40 >= seen);
    kit_other_threads = NULL;
    puts("ok");
    /* A test's clock: a window's own drawing takes no time, a Direct3D picture a sixtieth of a second, and no time that passed anyway. */
    kit_clock_virtual();
    uint64_t before = kit_ticks();
    for (int i = 0; i < 60; ++i) kit_pace_frame();
    CHECK(kit_ticks() == before);
    kit_give_up_drawing(NULL);
    kit_pace_frame();
    before = kit_ticks();
    for (int i = 0; i < 60; ++i) kit_pace_frame();
    CHECK(kit_ticks() == before + 1000);
    kit_clock_advance(kit_ticks() + 500);
    before = kit_ticks();
    kit_pace_frame();
    CHECK(kit_ticks() <= before + 17);
    return 0;
}
