/* A program whose first window is a small dialog, and that opens a larger one from it with its settings: all of the larger one shows. */
#include <windows.h>
#include <SDL3/SDL.h>
#include <stdio.h>

#include "../../kit/src/window/kit.h"
#include "../../kit/src/window/window.h"

const char kit_program_name[] = "large_dialog_test";

static int failures;
#define CHECK(condition) do { if (!(condition)) fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition), ++failures; } while (0)
#define DIALOG(wide, high) {LOWORD(WS_POPUP | WS_CAPTION), HIWORD(WS_POPUP | WS_CAPTION), 0, 0, 0, 0, 0, wide, high, 0, 0, 0}

static HWND marked; /* is red */
static INT_PTR CALLBACK procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void)lparam;
    static HBRUSH red;
    if (message == WM_CTLCOLORDLG && hwnd == marked) return (INT_PTR)(red ? red : (red = CreateSolidBrush(RGB(255, 0, 0))));
    (void)wparam;
    return message == WM_INITDIALOG;
}
static HWND open_dialog(const WORD *shape, HWND owner)
{
    HWND made = CreateDialogIndirectParamA(NULL, (const DLGTEMPLATE *)shape, owner, procedure, 0);
    ShowWindow(made, SW_SHOW);
    return made;
}
static Uint32 seen_at(int x, int y) /* the color, in a picture of the Mac's window */
{
    char file[1100], *folder = SDL_GetCurrentDirectory(), step[1200];
    snprintf(file, sizeof file, "%slarge_dialog.png", folder);
    SDL_free(folder);
    snprintf(step, sizeof step, "0:%s", file);
    MSG message;
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&message); /* it paints itself */
    CHECK(kit_test_option("--shot", step) == 2);
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&message);
    SDL_Surface *picture = SDL_LoadPNG(file);
    Uint8 r = 0, g = 0, b = 0, a = 0;
    CHECK(picture && SDL_ReadSurfacePixel(picture, x, y, &r, &g, &b, &a));
    SDL_DestroySurface(picture);
    remove(file);
    return (Uint32)r << 16 | (Uint32)g << 8 | b;
}
static bool seen_whole(HWND hwnd) /* in the Mac's window */
{
    RECT inside;
    int width = 0, height = 0;
    GetClientRect(hwnd, &inside);
    return kit_first_window() == hwnd && SDL_GetWindowSize(kit_shown(), &width, &height) && width == inside.right && height == inside.bottom;
}

int main(void)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    static const WORD small_one[] = DIALOG(200, 80), larger[] = DIALOG(240, 160), tiny[] = DIALOG(60, 40);
    static const WORD higher[] = DIALOG(140, 160); /* no window is lower than 200 pixels */
    HWND first = open_dialog(small_one, NULL);
    CHECK(seen_whole(first));
    marked = first, InvalidateRect(first, NULL, TRUE);
    CHECK(seen_at(20, 20) == 0xff0000);
    const WORD *const shapes[] = {larger, higher};
    for (int i = 0; i < 2; ++i) {
        HWND settings = open_dialog(shapes[i], first), asks = open_dialog(tiny, settings);
        CHECK(seen_whole(settings) && IsWindowVisible(first) && GetWindow(settings, GW_OWNER) == first);
        CHECK(seen_at(90, 20) != 0xff0000); /* the small one lies behind */
        CHECK(asks && IsWindowVisible(asks)); /* a smaller one lies inside, as ever */
        DestroyWindow(asks);
        CHECK(seen_whole(settings));
        DestroyWindow(settings);
        CHECK(seen_whole(first) && seen_at(90, 20) == 0xff0000);
    }
    HWND asks = open_dialog(tiny, first);
    CHECK(asks && seen_whole(first));
    DestroyWindow(asks), DestroyWindow(first);
    return failures;
}
