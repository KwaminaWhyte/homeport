/* What the player sees: child windows that nobody has drawn on, and the windows that are left when the one of Direct3D goes. */
#include "../../kit/src/window/window.h"
#include <windows.h>
#include <SDL3/SDL.h>
#include <stdio.h>

const char kit_program_name[] = "kit-shows-test";
_Alignas(4) const unsigned short kit_program_resources[] = {0};
const size_t kit_program_resources_size = 0;
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static HWND clicked;
static LRESULT CALLBACK proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_LBUTTONDOWN) clicked = hwnd;
    return DefWindowProcA(hwnd, message, wparam, lparam);
}
static void turn(void)
{
    MSG message;
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&message);
}
static HWND click(int x, int y)
{
    clicked = NULL;
    kit_mouse_move((POINT){x, y});
    kit_mouse_button(0, true), kit_mouse_button(0, false);
    turn();
    return clicked;
}

static char folder[512];
static COLORREF seen(int x, int y) /* in the picture of a --shot */
{
    char file[600];
    snprintf(file, sizeof file, "%s/kit-what-shows.png", folder);
    kit_save_picture(file);
    SDL_Surface *picture = SDL_LoadPNG(file);
    Uint8 r = 1, g = 2, b = 3, a;
    CHECK(picture && SDL_ReadSurfacePixel(picture, x, y, &r, &g, &b, &a));
    SDL_DestroySurface(picture);
    remove(file);
    return RGB(r, g, b);
}

static const char *asked;
static void take_picture(const char *file) { asked = file, kit_picture_waiting = true; } /* Direct3D's, which waits for the next one it shows */

int main(void)
{
    const COLORREF WHITE = RGB(255, 255, 255), RED = RGB(255, 0, 0), BLUE = RGB(0, 0, 255);
    snprintf(folder, sizeof folder, "%s", SDL_getenv("TMPDIR") ? SDL_getenv("TMPDIR") : "/tmp");
    HBRUSH red = CreateSolidBrush(RED), blue = CreateSolidBrush(BLUE);
    RegisterClassA(&(WNDCLASSA){.lpfnWndProc = proc, .lpszClassName = "white", .hbrBackground = GetStockObject(WHITE_BRUSH)});
    RegisterClassA(&(WNDCLASSA){.lpfnWndProc = proc, .lpszClassName = "red", .hbrBackground = red});
    RegisterClassA(&(WNDCLASSA){.lpfnWndProc = proc, .lpszClassName = "nothing"});

    RECT screen = {0}, inside = {0};
    CHECK(GetWindowRect(GetDesktopWindow(), &screen) && screen.right == GetSystemMetrics(SM_CXSCREEN) && screen.bottom == GetSystemMetrics(SM_CYSCREEN) && !screen.left && !screen.top);
    CHECK(GetClientRect(GetDesktopWindow(), &inside) && EqualRect(&screen, &inside));

    HWND main = CreateWindowExA(0, "white", "", WS_POPUP | WS_VISIBLE, 0, 0, 200, 150, NULL, NULL, NULL, NULL);
    HWND below = CreateWindowExA(0, "red", "", WS_CHILD | WS_VISIBLE, 10, 10, 50, 50, main, NULL, NULL, NULL);
    HWND over = CreateWindowExA(0, "nothing", "", WS_CHILD | WS_VISIBLE, 0, 0, 100, 100, main, NULL, NULL, NULL); /* covers the red one */
    turn();
    CHECK(seen(20, 20) == RED && seen(80, 80) == WHITE);
    CHECK(click(20, 20) == below && click(80, 80) == over);
    HDC dc = GetDC(over);
    FillRect(dc, &(RECT){15, 15, 30, 30}, blue);
    ReleaseDC(over, dc);
    turn();
    CHECK(seen(20, 20) == BLUE && seen(12, 12) == RED && seen(80, 80) == WHITE);
    CHECK(click(20, 20) == over && click(12, 12) == below);
    DestroyWindow(over), DestroyWindow(below);

    /* A launcher hides itself while Direct3D draws in a second window, and comes back when that has gone. */
    ShowWindow(main, SW_HIDE);
    HWND game = CreateWindowExA(0, "nothing", "", WS_POPUP | WS_VISIBLE, 0, 0, 120, 90, NULL, NULL, NULL, NULL);
    turn();
    kit_take_picture = take_picture;
    HWND second = CreateWindowExA(0, "nothing", "", WS_POPUP | WS_VISIBLE, 0, 0, 60, 40, game, NULL, NULL, NULL);
    kit_give_up_drawing(game), kit_give_up_drawing(second), kit_give_up_drawing(game);
    DestroyWindow(second); /* the first one still has it */
    CHECK(kit_draws_directly() && kit_main_window() == window_of(game));
    char file[600];
    snprintf(file, sizeof file, "%s/kit-what-shows-2.png", folder);
    kit_shoot(file);
    CHECK(asked && kit_picture_waiting);
    ShowWindow(main, SW_SHOW);
    CHECK(kit_picture_waiting);
    DestroyWindow(game);
    CHECK(!kit_draws_directly() && kit_main_window() == window_of(main) && !kit_picture_waiting); /* or no picture and no key after it would come */
    CHECK(!remove(file));
    InvalidateRect(main, NULL, TRUE);
    turn();
    CHECK(seen(20, 20) == WHITE);
    DestroyWindow(main);
    if (!failures) puts("ok");
    return failures != 0;
}
