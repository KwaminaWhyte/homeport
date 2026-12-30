/* A program that shows an opening picture and then takes the whole screen for another window: that one covers it, and only what is
 * above it shows. */
#include <windows.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#include "../../kit/src/window/kit.h"

const char kit_program_name[] = "full_screen_test";

static int failures;
#define CHECK(condition) do { if (!(condition)) fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition), ++failures; } while (0)

enum { WIDE = 640, HIGH = 480, PICTURE = 0x204060, OPENING = 0xff0000 };

static void paint(uint32_t *pixels, int stride)
{
    for (int y = 0; y < HIGH; ++y) {
        for (int x = 0; x < WIDE; ++x) pixels[y * stride + x] = PICTURE;
    }
}

static LRESULT CALLBACK procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_ERASEBKGND) {
        RECT all;
        GetClientRect(hwnd, &all);
        HBRUSH brush = CreateSolidBrush(RGB(OPENING >> 16, 0, 0));
        FillRect((HDC)wparam, &all, brush);
        return DeleteObject(brush);
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static HWND window(const char *title, int x, int y, int width, int height, HWND owner)
{
    HWND hwnd = CreateWindowExA(0, "plain", title, WS_POPUP | WS_VISIBLE, x, y, width, height, owner, NULL, NULL, NULL);
    UpdateWindow(hwnd);
    return hwnd;
}

static Uint32 shown_at(int x, int y)
{
    static int number;
    char file[1100], *folder = SDL_GetCurrentDirectory(), step[1200];
    snprintf(file, sizeof file, "%sfull_screen_%d.png", folder, ++number);
    SDL_free(folder);
    snprintf(step, sizeof step, "0:%s", file);
    CHECK(kit_test_option("--shot", step) == 2);
    MSG message;
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&message);
    SDL_Surface *picture = SDL_LoadPNG(file);
    Uint8 r = 0, g = 0, b = 0, a = 0;
    CHECK(picture && picture->w == WIDE && picture->h == HIGH && SDL_ReadSurfacePixel(picture, x, y, &r, &g, &b, &a));
    SDL_DestroySurface(picture);
    remove(file);
    return (Uint32)r << 16 | (Uint32)g << 8 | b;
}

int main(void)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    WNDCLASSA info = {.lpfnWndProc = procedure, .lpszClassName = "plain"};
    RegisterClassA(&info);
    HWND opening = window("Opening", 100, 100, 300, 200, NULL), game = window("Game", 0, 0, 320, 240, NULL);
    CHECK(kit_first_window() == opening && GetActiveWindow() == game);

    kit_display_open(game, WIDE, HIGH, paint);
    RECT all;
    CHECK(kit_first_window() == game && GetClientRect(game, &all) && all.right == WIDE && all.bottom == HIGH);
    CHECK(shown_at(10, 10) == PICTURE && shown_at(150, 150) == PICTURE);
    CHECK(WindowFromPoint((POINT){150, 150}) == game);

    HWND question = window("Question", 200, 200, 210, 210, game);
    CHECK(WindowFromPoint((POINT){250, 250}) == question && shown_at(250, 250) == OPENING && shown_at(10, 10) == PICTURE);
    DestroyWindow(question);

    kit_display_close();
    CHECK(WindowFromPoint((POINT){50, 50}) != NULL && IsWindow(opening));
    SDL_Quit();
    return failures != 0;
}
