/* A program is held to what the display can show, and to less when its window is behind another or cannot be seen. */
#include <windows.h>
#include <SDL3/SDL.h>
#include <stdio.h>

#include "../kit/src/window/clock.h"
#include "../kit/src/window/kit.h"
#include "../kit/src/window/pace.h"
#include "../kit/src/window/window.h"

const char kit_program_name[] = "pace_test";

#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static Uint64 time_of(int pictures)
{
    kit_pace_frame();
    Uint64 start = SDL_GetTicksNS();
    for (int i = 0; i < pictures; ++i) kit_pace_frame();
    return (SDL_GetTicksNS() - start) / 1000000;
}

int main(void)
{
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
    puts("ok");
    /* A test's clock: a window's own drawing takes no time, a Direct3D picture a sixtieth of a second, and no time that passed anyway. */
    kit_clock_virtual();
    uint64_t before = kit_ticks();
    for (int i = 0; i < 60; ++i) kit_pace_frame();
    CHECK(kit_ticks() == before);
    kit_give_up_drawing();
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
