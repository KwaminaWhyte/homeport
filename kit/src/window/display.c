/* The screen of a program that sets a display mode: a picture of that size, scaled to fill the SDL window. */
#include "window.h"
#include "screen.h"
#include "settings.h"

#include <math.h>
#include <stdio.h>

static struct {
    bool open;
    int width, height;
    void (*paint)(uint32_t *pixels, int stride);
    HWND covers; /* a window that was made as large as the screen of ChangeDisplaySettings */
    int before_width, before_height;
} display;

bool kit_display_is_open(void) { return display.open; }

void kit_display_windows(uint32_t *pixels, int stride) { (void)pixels, (void)stride; }
bool kit_display_shows_windows(void) { return !display.open || display.paint == kit_display_windows; }

/* The largest that keeps the shape and fits the Mac's display. */
static void size_shown(void)
{
    const SDL_Rect area = kit_screen_room();
    float scale = fminf((float)area.w / (float)display.width, ((float)area.h - 40.0f) / (float)display.height);
    SDL_SetWindowSize(kit_shown(), (int)((float)display.width * scale), (int)((float)display.height * scale));
    SDL_SetWindowPosition(kit_shown(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
}

bool kit_display_take(Window *window, int width, int height)
{
    if (!display.open || width != display.width || height != display.height) return false;
    size_shown();
    window->place = (RECT){0, 0, width, height};
    return true;
}

/* Without a border to pull at, a window never gets larger than the program made it: some write their picture into memory of just
 * that size. The Mac may still make it smaller, to fit its display. */
bool kit_can_grow(int width, int height)
{
    const Window *window = kit_main_window();
    return !window || window->style & WS_THICKFRAME || (width <= max(width_of(window), SMALLEST) && height <= max(height_of(window), SMALLEST) + kit_menu_height());
}

void kit_test_size(int width, int height)
{
    const Window *window = kit_main_window();
    if (window && !(window->style & WS_THICKFRAME) && !kit_display_is_open()) fprintf(stderr, "--size: a person cannot resize this window\n");
    else SDL_SetWindowSize(kit_shown(), width, height);
}

/* A program may begin to draw on a window that it has not shown yet. There is no SDL window then, if the one that was seen before has closed. */
SDL_Window *kit_drawn_on(HWND hwnd)
{
    if (!window_of(hwnd)) return NULL;
    if (!kit_shown() && SDL_IsMainThread()) kit_give_screen(hwnd);
    return kit_shown();
}

void kit_display_open(HWND hwnd, int width, int height, void (*paint)(uint32_t *pixels, int stride))
{
    if (paint != kit_display_windows) kit_give_screen(hwnd);
    Window *window = kit_main_window();
    bool resized = !display.open || display.width != width || display.height != height;
    display.open = true;
    display.width = width, display.height = height;
    display.paint = paint;
    rr95_set_screen_size(width, height);
    if (!window || !resized) return;
    size_shown();
    /* A full-screen program's window covers its screen, whatever size it was made. */
    if (window != window_of(hwnd)) return;
    if (paint != kit_display_windows) display.covers = NULL;
    else if (display.covers != hwnd) display.covers = hwnd, display.before_width = width_of(window), display.before_height = height_of(window);
    kit_place(window, 0, 0, width, height);
}

void kit_display_close(void)
{
    if (!display.open) return;
    display.open = false;
    rr95_set_screen_size(0, 0);
    Window *window = kit_main_window(), *covers = window_of(display.covers);
    /* Unless the program gave it another size since, it gets back the one it had: Windows had not touched it. */
    if (covers && width_of(covers) == display.width && height_of(covers) == display.height)
        kit_place(covers, covers->place.left, covers->place.top, display.before_width, display.before_height);
    display.covers = NULL;
    if (!window) return;
    const SDL_Point size = kit_screen_shown(window->style, width_of(window), height_of(window));
    SDL_SetWindowSize(kit_shown(), size.x, size.y + kit_menu_height());
}

void kit_display_changed(bool now)
{
    kit_share_shown(false);
    if (now) kit_present();
    else kit_window_changed();
}

SDL_Surface *kit_display_picture(void)
{
    if (!display.paint) return NULL; /* Direct3D shows the picture itself */
    SDL_Surface *picture = SDL_CreateSurface(display.width, display.height, SDL_PIXELFORMAT_XRGB8888);
    if (picture) display.paint(picture->pixels, picture->pitch / 4);
    return picture;
}

static SDL_FRect fit(int width, int height)
{
    float scale = fminf((float)width / (float)display.width, (float)height / (float)display.height);
    SDL_FRect area = {0, 0, (float)display.width * scale, (float)display.height * scale};
    area.x = ((float)width - area.w) / 2, area.y = ((float)height - area.h) / 2;
    return area;
}

SDL_FRect kit_display_area(void)
{
    int width, height;
    SDL_GetWindowSizeInPixels(kit_shown(), &width, &height);
    return fit(width, height);
}

POINT kit_display_point(float x, float y)
{
    if (!display.open && kit_settings_fitted()) {
        Window *window = kit_main_window();
        int across = max(width_of(window), 1), down = max(height_of(window) + kit_menu_height(), 1);
        SDL_FRect at = kit_settings_area(across, down, false);
        x = SDL_clamp((x - at.x) * (float)across / at.w, 0, (float)across - 1), y = SDL_clamp((y - at.y) * (float)down / at.h, 0, (float)down - 1);
    }
    if (!display.open) return (POINT){(LONG)SDL_floorf(x), (LONG)SDL_floorf(y) - kit_menu_height()};
    int width, height;
    SDL_GetWindowSize(kit_shown(), &width, &height);
    SDL_FRect area = fit(width, height);
    LONG across = (LONG)((x - area.x) * (float)display.width / area.w), down = (LONG)((y - area.y) * (float)display.height / area.h);
    return (POINT){min(max(across, 0), display.width - 1), min(max(down, 0), display.height - 1)};
}

float kit_display_scale(void)
{
    if (display.open) {
        int width, height;
        SDL_GetWindowSize(kit_shown(), &width, &height);
        return (float)display.width / fit(width, height).w;
    }
    if (!kit_settings_fitted()) return 1;
    const Window *window = kit_main_window();
    int across = max(width_of(window), 1);
    return (float)across / kit_settings_area(across, max(height_of(window) + kit_menu_height(), 1), false).w;
}
