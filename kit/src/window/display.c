/* The screen of a program that sets a display mode: a picture of that size, scaled to fill the SDL window. */
#include "window.h"
#include "settings.h"

#include <math.h>

static struct {
    bool open;
    int width, height;
    void (*paint)(uint32_t *pixels, int stride);
} display;

bool kit_display_is_open(void) { return display.open; }

void kit_display_open(HWND hwnd, int width, int height, void (*paint)(uint32_t *pixels, int stride))
{
    Window *window = kit_main_window();
    bool resized = !display.open || display.width != width || display.height != height;
    display.open = true;
    display.width = width, display.height = height;
    display.paint = paint;
    rr95_set_screen_size(width, height);
    if (!window || !resized) return;
    SDL_Rect area = {0, 0, width, height};
    SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &area);
    float scale = fminf((float)area.w / (float)width, ((float)area.h - 40.0f) / (float)height);
    SDL_SetWindowSize(kit_shown(), (int)((float)width * scale), (int)((float)height * scale));
    SDL_SetWindowPosition(kit_shown(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    /* A full-screen program's window covers its screen, whatever size it was made. */
    if (window == window_of(hwnd)) kit_place(window, 0, 0, width, height);
}

void kit_display_close(void)
{
    if (!display.open) return;
    display.open = false;
    rr95_set_screen_size(0, 0);
    Window *window = kit_main_window();
    if (window) SDL_SetWindowSize(kit_shown(), width_of(window), height_of(window) + kit_menu_height());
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
