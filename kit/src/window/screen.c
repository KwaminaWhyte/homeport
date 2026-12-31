/* The Mac's display as a program is told about it, and the place of a Direct3D picture in the window.
 *
 * On a Mac with a notch, macOS keeps a window that fills the screen below the camera. A program that was told of the whole panel
 * would make a picture with too many rows, which is then squeezed. So it is told of the part that shows. */
#include "screen.h"
#include "settings.h"
#include "window.h"

SDL_Point kit_screen_below(const SDL_DisplayMode *mode, float notch, bool pixels)
{
    float density = pixels && mode->pixel_density > 0 ? mode->pixel_density : 1;
    return (SDL_Point){(int)((float)mode->w * density + 0.5f), (int)(((float)mode->h - notch) * density + 0.5f)};
}

SDL_Point kit_screen_size(bool pixels)
{
    const SDL_DisplayMode *mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
    const char *driver = SDL_GetCurrentVideoDriver();
    if (!mode) return (SDL_Point){0, 0};
    return kit_screen_below(mode, driver && !SDL_strcmp(driver, "cocoa") ? kit_screen_notch() : 0, pixels); /* the display of a hidden run has none */
}

bool kit_picture_area(uint32_t *width, uint32_t *height, int32_t area[4])
{
    int across, down;
    if (!kit_shown() || !SDL_GetWindowSizeInPixels(kit_shown(), &across, &down)) return false;
    SDL_FRect part = {0, 0, (float)across, (float)down};
    const Window *window = kit_main_window();
    if (kit_display_is_open()) part = kit_display_area();
    else if (window && kit_settings_fitted()) part = kit_settings_area(max(width_of(window), 1), max(height_of(window) + kit_menu_height(), 1), true); /* as kit_display_point */
    *width = (uint32_t)across, *height = (uint32_t)down;
    area[0] = (int32_t)(part.x + 0.5f), area[1] = (int32_t)(part.y + 0.5f);
    area[2] = (int32_t)(part.x + part.w + 0.5f), area[3] = (int32_t)(part.y + part.h + 0.5f);
    return true;
}
