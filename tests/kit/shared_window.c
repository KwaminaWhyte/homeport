/* A window that Direct3D and the kit share: a dialog shows above Direct3D's picture, with nothing round it, and is gone afterwards. */
#include "../../kit/src/window/window.h"
#include <windows.h>
#include <SDL3/SDL.h>
#include <stdio.h>

const char kit_program_name[] = "kit-shared-test";
_Alignas(4) const unsigned short kit_program_resources[] = {0};
const size_t kit_program_resources_size = 0;
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static int view = -1;
static SDL_Renderer *drawn;
static void show(SDL_Renderer *renderer, KitView how) { drawn = renderer, view = how; }

static int left;
static LRESULT CALLBACK main_window(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    left += message == WM_ACTIVATEAPP && !wparam;
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void turn(void)
{
    MSG message;
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&message);
}

int main(void)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    HBRUSH white = GetStockObject(WHITE_BRUSH);
    WNDCLASSA class = {.lpfnWndProc = main_window, .lpszClassName = "shared test", .hbrBackground = white};
    RegisterClassA(&class);
    HWND window = CreateWindowExA(0, "shared test", "", WS_POPUP | WS_VISIBLE, 0, 0, 320, 240, NULL, NULL, NULL, NULL);
    kit_share_drawing(show);
    kit_share_devices(1);
    turn();
    CHECK(view == KIT_VIEW_WHOLE);
    kit_share_shown(true);
    turn();
    CHECK(view == KIT_VIEW_AWAY);
    HWND dialog = CreateWindowExA(0, "shared test", "", WS_POPUP | WS_VISIBLE, 40, 30, 100, 50, window, NULL, NULL, NULL);
    UpdateWindow(dialog);
    turn();
    CHECK(view == KIT_VIEW_CLEAR && drawn);
    SDL_Surface *all = drawn ? SDL_RenderReadPixels(drawn, NULL) : NULL;
    Uint8 r, g, b, a;
    CHECK(all && SDL_ReadSurfacePixel(all, 60, 50, &r, &g, &b, &a) && r == 255 && g == 255 && b == 255);
    CHECK(all && SDL_ReadSurfacePixel(all, 20, 50, &r, &g, &b, &a) && !r && !g && !b); /* the main window is white too */
    SDL_DestroySurface(all);
    kit_share_shown(false); /* DirectDraw's own screen shows again, with the dialog */
    InvalidateRect(window, NULL, TRUE);
    turn();
    CHECK(view == KIT_VIEW_WHOLE);
    kit_share_shown(true); /* and Direct3D goes on below it */
    turn();
    CHECK(view == KIT_VIEW_CLEAR);
    DestroyWindow(dialog);
    turn();
    CHECK(view == KIT_VIEW_AWAY);
    kit_share_devices(-1);
    turn();
    CHECK(view == KIT_VIEW_WHOLE);
    /* SDL may hide the window and show it again for a new renderer. The player has not gone anywhere. */
    SDL_HideWindow(kit_shown()), SDL_ShowWindow(kit_shown()), SDL_RaiseWindow(kit_shown());
    turn();
    CHECK(!left);
    SDL_HideWindow(kit_shown());
    turn();
    CHECK(left == 1);
    if (!failures) puts("ok");
    return failures;
}
