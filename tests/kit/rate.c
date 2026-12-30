/* The pictures a second: counted only while they are shown, once a second, and never on the program's time. */
#include <windows.h>
#include <SDL3/SDL.h>
#include <stdio.h>

#include "../../kit/src/window/clock.h"
#include "../../kit/src/window/kit.h"
#include "../../kit/src/window/pace.h"
#include "../../kit/src/window/rate.h"

const char kit_program_name[] = "rate_test";

#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main(void)
{
    const uint64_t second = 1000000000, start = 5 * second;
    CHECK(SDL_Init(SDL_INIT_VIDEO));
    for (int i = 0; i < 9; ++i) kit_rate_frame();
    CHECK(!kit_rate_shown() && kit_rate_take(start) == -1);
    kit_rate_show(true);
    kit_rate_frame();
    CHECK(kit_rate_take(start) == -1); /* it counts from here */
    for (int i = 0; i < 60; ++i) kit_rate_frame();
    CHECK(kit_rate_take(start + second / 2) == -1 && kit_rate_take(start + second) == 60);
    for (int i = 0; i < 45; ++i) kit_rate_frame();
    CHECK(kit_rate_take(start + second * 5 / 2) == 30);
    CHECK(kit_rate_take(start + second * 7 / 2) == 0); /* a still picture */
    kit_rate_show(false);
    kit_rate_frame(), kit_rate_show(true);
    CHECK(kit_rate_take(start + 9 * second) == -1);
    kit_rate_show(false);

    /* Every way of drawing comes through here. */
    kit_clock_virtual();
    kit_rate_show(true);
    CHECK(kit_rate_take(start) == -1);
    uint64_t before = kit_ticks();
    for (int i = 0; i < 25; ++i) kit_pace_frame();
    CHECK(kit_ticks() == before && kit_rate_take(start + second) == 25);
    kit_rate_step(); /* no label in a hidden run, and no harm */
    SDL_Quit();
    return 0;
}
