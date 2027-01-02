/* Direct3D 8 and later have a window for themselves. A dialog that the program opens then shows above the picture all the same, as it holds
 * the program up until the player answers, and a launcher that is still open below does not. */
#include "../../kit/src/window/window.h"
#include <windows.h>
#include <SDL3/SDL.h>
#include <stdio.h>

const char kit_program_name[] = "kit-direct-dialogs-test";
_Alignas(4) const unsigned short kit_program_resources[] = {0};
const size_t kit_program_resources_size = 0;
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static int view = -1;
static SDL_Renderer *drawn;
static void show(SDL_Renderer *renderer, KitView how) { drawn = renderer, view = how; }

static char asked[600];
static void take_picture(const char *file) { (void)file, kit_picture_waiting = true; } /* Direct3D's, at its next picture: with a dialog open there is none */

static void turn(void)
{
    MSG message;
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&message);
}

static int seen(int x, int y) /* 255: white, 0: nothing there */
{
    SDL_Surface *all = drawn ? SDL_RenderReadPixels(drawn, NULL) : NULL;
    Uint8 r = 1, g, b, a;
    CHECK(all && SDL_ReadSurfacePixel(all, x, y, &r, &g, &b, &a));
    SDL_DestroySurface(all);
    return r;
}

static HWND window(int x, int y, int width, int height, HWND owner)
{
    HWND made = CreateWindowExA(0, "direct test", "", WS_POPUP | WS_VISIBLE, x, y, width, height, owner, NULL, NULL, NULL);
    UpdateWindow(made);
    return made;
}

int main(void)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    RegisterClassA(&(WNDCLASSA){.lpfnWndProc = DefWindowProcA, .lpszClassName = "direct test", .hbrBackground = GetStockObject(WHITE_BRUSH)});
    HWND launcher = window(0, 0, 320, 240, NULL), game = window(0, 0, 320, 240, NULL);
    kit_take_picture = take_picture;
    kit_dialogs_over_direct(show);
    kit_give_up_drawing(game);
    InvalidateRect(launcher, NULL, TRUE);
    turn();
    CHECK(view == KIT_VIEW_AWAY && kit_draws_directly()); /* neither the launcher nor the game's own empty window lies over the picture */

    /* A picture is asked for, and a dialog opens before the next one of Direct3D. Without it nothing after it would happen either. */
    snprintf(asked, sizeof asked, "%s/kit-direct-dialogs.png", SDL_getenv("TMPDIR") ? SDL_getenv("TMPDIR") : "/tmp");
    kit_shoot(asked);
    CHECK(kit_picture_waiting);
    HWND dialog = window(40, 30, 100, 50, game);
    turn();
    CHECK(view == KIT_VIEW_CLEAR && seen(60, 50) == 255 && seen(20, 50) == 0);
    CHECK(!kit_picture_waiting && !remove(asked));

    kit_give_up_drawing(game); /* Direct3D starts anew below it */
    turn();
    CHECK(view == KIT_VIEW_CLEAR && seen(60, 50) == 255);
    DestroyWindow(dialog);
    turn();
    CHECK(view == KIT_VIEW_AWAY);

    dialog = window(40, 30, 100, 50, game);
    turn();
    CHECK(view == KIT_VIEW_CLEAR);
    DestroyWindow(dialog), DestroyWindow(game); /* and the launcher shows again, drawn from here */
    InvalidateRect(launcher, NULL, TRUE);
    turn();
    CHECK(view == KIT_VIEW_WHOLE && !kit_draws_directly() && seen(60, 50) == 255 && seen(20, 50) == 255);
    DestroyWindow(launcher);

    /* A small title picture still shows while Direct3D starts on the game's window, which is shown and then left alone. */
    HWND title = window(0, 0, 100, 60, NULL);
    game = CreateWindowExA(0, "direct test", "", WS_POPUP, 0, 0, 320, 240, NULL, NULL, NULL, NULL);
    kit_give_up_drawing(game);
    CHECK(kit_main_window() == window_of(title)); /* nobody is to see the game yet */
    ShowWindow(title, SW_HIDE), ShowWindow(game, SW_SHOW);
    int width = 0, height = 0;
    CHECK(kit_main_window() == window_of(game) && SDL_GetWindowSize(kit_shown(), &width, &height) && width == 320 && height == 240);
    dialog = window(200, 150, 100, 50, game); /* it would lie outside the title picture */
    turn();
    CHECK(view == KIT_VIEW_CLEAR && seen(220, 170) == 255 && seen(60, 50) == 0);
    DestroyWindow(dialog), DestroyWindow(game), DestroyWindow(title);

    /* The same with the game shown first, above the title picture or below it until that goes. */
    for (int below = 0; below < 2; ++below) {
        title = window(0, 0, 100, 60, NULL);
        game = CreateWindowExA(0, "direct test", "", WS_POPUP, 0, 0, 320, 240, NULL, NULL, NULL, NULL);
        kit_give_up_drawing(game);
        if (below) SetWindowPos(title, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        ShowWindow(game, below ? SW_SHOWNA : SW_SHOW);
        if (!below) CHECK(kit_main_window() == window_of(game));
        ShowWindow(title, SW_HIDE);
        CHECK(kit_main_window() == window_of(game));
        DestroyWindow(game), DestroyWindow(title);
    }
    if (!failures) puts("ok");
    return failures;
}
