/* The Mac's display as a program is told about it, and the place of a Direct3D picture in the window.
 *
 * On a Mac with a notch, macOS keeps a window that fills the screen below the camera. A program that was told of the whole panel
 * would make a picture with too many rows, which is then squeezed. So it is told of the part that shows. */
#include "screen.h"
#include "settings.h"
#include "window.h"

#include <stdio.h>

SDL_Point kit_screen_below(const SDL_DisplayMode *mode, float notch, bool pixels)
{
    float density = pixels && mode->pixel_density > 0 ? mode->pixel_density : 1;
    return (SDL_Point){(int)((float)mode->w * density + 0.5f), (int)(((float)mode->h - notch) * density + 0.5f)};
}

static SDL_DisplayMode pretended = {.w = 1280, .h = 800, .pixel_density = 1}; /* the same on every Mac, so that hidden runs are alike */

bool kit_screen_pretend(const char *size)
{
    int width, height, used = 0;
    float density = 1;
    if (sscanf(size, "%dx%d%n@%f%n", &width, &height, &used, &density, &used) < 2 || size[used] || width < 320 || height < 200 || density < 1 || density > 4) return false;
    pretended.w = width, pretended.h = height, pretended.pixel_density = density;
    return true;
}

static bool real(void)
{
    const char *driver = SDL_GetCurrentVideoDriver();
    return driver && !SDL_strcmp(driver, "cocoa");
}

SDL_Point kit_screen_size(bool pixels)
{
    if (!real()) return kit_screen_below(&pretended, 0, pixels);
    const SDL_DisplayMode *mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
    return mode ? kit_screen_below(mode, kit_screen_notch(), pixels) : (SDL_Point){0, 0};
}

static _Atomic bool sharp;

/* The text of an element, with any name space in front and any attributes: `<dpiAware xmlns="...">True/PM</dpiAware>`. */
static bool element(const char *text, size_t size, const char *name, char *out, size_t room)
{
    const size_t length = SDL_strlen(name);
    for (size_t at = 1; at + length < size; ++at) {
        const char before = text[at - 1], after = text[at + length];
        if ((before != '<' && before != ':') || SDL_strncasecmp(text + at, name, length) || (after != '>' && after != ' ' && after != '\t' && after != '\r' && after != '\n')) continue;
        for (at += length; at < size && text[at] != '>'; ++at) {}
        size_t count = 0;
        for (++at; at < size && text[at] != '<' && count + 1 < room; ++at) {
            if (!SDL_isspace(text[at])) out[count++] = text[at];
        }
        return out[count] = 0, true;
    }
    return false;
}

/* The newer element comes first, and the first word in it that Windows knows. */
bool kit_screen_says_sharp(const char *manifest, size_t size)
{
    char said[128], *rest = said;
    if (element(manifest, size, "dpiAwareness", said, sizeof said)) {
        for (char *word; (word = SDL_strtok_r(rest, ",", &rest));) {
            if (!SDL_strncasecmp(word, "permonitor", 10) || !SDL_strcasecmp(word, "system")) return true;
            if (!SDL_strcasecmp(word, "unaware")) return false;
        }
    }
    if (!element(manifest, size, "dpiAware", said, sizeof said)) return false;
    return !SDL_strncasecmp(said, "true", 4) || !SDL_strcasecmp(said, "permonitor");
}

void kit_screen_sharp(void)
{
    if (kit_settings_sharp()) sharp = true, kit_screen_look();
}

SDL_Point kit_screen_told(void) { return kit_screen_size(sharp); }

void kit_screen_look(void)
{
    SDL_Point size = kit_screen_told();
    if (size.x > 0 && size.y > 0) rr95_set_desktop_size(size.x, size.y);
}

SDL_Rect kit_screen_room(void)
{
    SDL_Point size = kit_screen_size(false);
    SDL_Rect room = {0, 0, size.x ? size.x : 640, size.y ? size.y : 480};
    if (real()) SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &room);
    return room;
}

bool kit_covers_screen(unsigned style, int width, int height)
{
    return !has_caption(style) && !(style & (WS_THICKFRAME | WS_CHILD)) && !kit_display_is_open() &&
           width >= GetSystemMetrics(SM_CXSCREEN) && height >= GetSystemMetrics(SM_CYSCREEN);
}

SDL_Point kit_screen_shown(unsigned style, int width, int height)
{
    if (!kit_covers_screen(style, width, height)) return (SDL_Point){width, height};
    SDL_Rect room = kit_screen_room();
    float scale = SDL_min(1, SDL_min((float)room.w / (float)width, (float)room.h / (float)height));
    return (SDL_Point){(int)((float)width * scale + 0.5f), (int)((float)height * scale + 0.5f)};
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
