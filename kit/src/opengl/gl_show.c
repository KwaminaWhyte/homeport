/* OpenGL's pictures on their way to the player: into the window, or into the picture of a window inside it, and to --shot. */
#include "gl_local.h"
#include "../window/pace.h"
#include "../window/settings.h"
#include "../window/views.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static char picture_file[1024];
static bool shares; /* the window, with the dialogs of the window layer */

/* --shot: the picture is taken when the program shows its next one. */
static void take_picture(const char *file)
{
    snprintf(picture_file, sizeof picture_file, "%s", file);
    kit_picture_waiting = true;
}
bool kit_gl_shot_wanted(void) { return kit_picture_waiting; }

bool kit_gl_shows_window(HWND window) { return window && window == kit_first_window(); }

void kit_gl_no_context(void)
{
    if (shares) kit_share_devices(-1);
    shares = false;
}

/* The gamma that a program sets is for its own picture only, never for the Mac's display. */
static WORD ramp[3][256];
static float levels[768];
static bool ramp_set, bent;

BOOL WINAPI SetDeviceGammaRamp(HDC dc, LPVOID table)
{
    int count;
    const Context *all = kit_gl_contexts(&count);
    bool any = false;
    for (int i = 0; i < count; ++i) any |= all[i].used;
    if (!dc || !table || !any) return FALSE; /* only OpenGL's pictures go through it */
    memcpy(ramp, table, sizeof ramp);
    ramp_set = true, bent = false;
    for (int i = 0; i < 768; ++i) {
        WORD value = ramp[i / 256][i % 256];
        levels[i] = (float)value / 65535.0f;
        bent |= value >> 8 != i % 256;
    }
    return TRUE;
}

BOOL WINAPI GetDeviceGammaRamp(HDC dc, LPVOID table)
{
    if (!dc || !table) return FALSE;
    for (int i = 0; i < 768 && !ramp_set; ++i) ramp[i / 256][i % 256] = (WORD)(i % 256 * 257);
    memcpy(table, ramp, sizeof ramp);
    return TRUE;
}

static void save(const uint32_t *pixels, int width, int height)
{
    SDL_Surface *surface = pixels ? SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_XRGB8888, (void *)(uintptr_t)pixels, width * 4) : NULL;
    if (!surface || !SDL_SavePNG(surface, picture_file)) fprintf(stderr, "no picture: %s\n", SDL_GetError());
    SDL_DestroySurface(surface);
    kit_picture_waiting = false;
}

/* A window inside another one, or beside the main one, is put together with the rest by the window layer. */
static void show_inside(const Window *window, const uint32_t *pixels, int width, int height)
{
    uint32_t *out;
    int across, down, stride;
    if (!pixels || !kit_bitmap_pixels(window->bitmap, &out, &across, &down, &stride)) return;
    for (int y = 0; y < min(height, down); ++y) memcpy(out + (ptrdiff_t)y * stride, pixels + (ptrdiff_t)y * width, (size_t)min(width, across) * 4);
    kit_window_changed();
}

void kit_gl_show(Context *context, void *surface)
{
    const Window *window = window_of(context->window);
    int width = context->frame.width, height = context->frame.height;
    if (!window) return;
    kit_take_over(context->window);
    bool whole = kit_gl_shows_window(context->window);
    uint32_t *pixels = NULL;
    if (whole && !shares) {
        kit_give_up_drawing(NULL);
        kit_take_picture = take_picture;
        kit_share_drawing(kit_show_views);
        kit_share_devices(1);
        shares = true;
    }
    if (kit_picture_waiting || !whole) {
        pixels = SDL_malloc((size_t)width * (size_t)height * 4);
        if (pixels && !kit_gl_mac_picture(surface, width, height, bent ? levels : NULL, pixels)) SDL_free(pixels), pixels = NULL;
    }
    if (!whole) show_inside(window, pixels, width, height);
    else {
        if (kit_picture_waiting) save(pixels, width, height);
        kit_share_shown(true);
        void *layer = SDL_GetWindowFlags(kit_shown()) & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED) ? NULL : kit_metal_layer();
        int across, down;
        if (layer && SDL_GetWindowSizeInPixels(kit_shown(), &across, &down)) {
            SDL_FRect part = kit_display_is_open() ? kit_display_area() : kit_settings_fitted() ? kit_settings_area(width, height, true)
                                                                                               : (SDL_FRect){0, 0, (float)across, (float)down};
            const int area[4] = {(int)lroundf(part.x), (int)lroundf(part.y), (int)lroundf(part.x + part.w), (int)lroundf(part.y + part.h)};
            bool same = area[2] - area[0] == width && area[3] - area[1] == height;
            bool smooth = !same && kit_settings_scale(SDL_SCALEMODE_LINEAR) != SDL_SCALEMODE_NEAREST;
            kit_gl_mac_show(layer, surface, across, down, area, smooth, bent ? levels : NULL, context->interval != 0);
        }
    }
    SDL_free(pixels);
}
