/* Direct3D 11 and DXGI entry points for the kit's windows. The drawing is DXVK's (kit/third_party/dxvk);
 * d3d11_host.c tells it about windows, displays and screenshots in terms of the kit's window layer and SDL. */
#include "../window/window.h"
#include "../window/pace.h"
#include "../d3d9/kit_d3d9_host.h"
#include "kit_d3d11_host.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_metal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static char picture_file[1024];

/* DXVK entry points from libdxvk_d3d11.dylib and libdxvk_dxgi.dylib. */
int32_t kit_dxvk_create_d3d11(const void *adapter, uint32_t driver_type, void *software, uint32_t flags,
    const void *feature_levels, uint32_t feature_level_count, uint32_t sdk_version, void **device,
    void *chosen_feature_level, void **immediate_context, const kit_d3d9_host *host);
int32_t kit_dxvk_create_d3d11_swapchain(const void *adapter, uint32_t driver_type, void *software, uint32_t flags,
    const void *feature_levels, uint32_t feature_level_count, uint32_t sdk_version, const void *swap_chain_desc,
    void **swap_chain, void **device, void *chosen_feature_level, void **immediate_context, const kit_d3d9_host *host);
void kit_dxvk_d3d11_set_host(const kit_d3d9_host *host);
int32_t kit_dxvk_create_dxgi_factory(uint32_t flags, const void *iid, void **factory, const kit_d3d9_host *host);
void kit_dxvk_dxgi_set_host(const kit_d3d9_host *host);

static SDL_Window *sdl_window(void *hwnd) { return window_of((HWND)hwnd) ? kit_shown() : NULL; }

static int window_size(void *hwnd, uint32_t *width, uint32_t *height)
{
    RECT client;
    if (!sdl_window(hwnd) || !GetClientRect((HWND)hwnd, &client)) return 0;
    *width = (uint32_t)client.right, *height = (uint32_t)client.bottom;
    return 1;
}

static int present_area(void *hwnd, uint32_t *width, uint32_t *height, int32_t area[4])
{
    int across, down;
    if (!sdl_window(hwnd) || !SDL_GetWindowSizeInPixels(sdl_window(hwnd), &across, &down)) return 0;
    *width = (uint32_t)across, *height = (uint32_t)down;
    SDL_FRect part = kit_display_is_open() ? kit_display_area() : (SDL_FRect){0, 0, (float)across, (float)down};
    area[0] = (int32_t)(part.x + 0.5f), area[1] = (int32_t)(part.y + 0.5f);
    area[2] = (int32_t)(part.x + part.w + 0.5f), area[3] = (int32_t)(part.y + part.h + 0.5f);
    return 1;
}

static int is_window(void *hwnd) { return sdl_window(hwnd) != NULL; }

static int is_minimized(void *hwnd)
{
    SDL_Window *window = sdl_window(hwnd);
    return window && (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED);
}

static int resize_window(void *hwnd, uint32_t width, uint32_t height)
{
    SDL_Window *window = sdl_window(hwnd);
    return window && SDL_SetWindowSize(window, (int)width, (int)height);
}

static int set_fullscreen(void *hwnd, int fullscreen, uint32_t width, uint32_t height)
{
    if (!sdl_window(hwnd)) return 0;
    if (fullscreen) kit_display_open((HWND)hwnd, (int)width, (int)height, NULL);
    else kit_display_close();
    return 1;
}

static void SDLCALL destroy_view(void *user, void *view) { (void)user, SDL_Metal_DestroyView(view); }

static void *metal_layer(void *hwnd)
{
    static const char name[] = "kit.metal_view";
    SDL_Window *window = sdl_window(hwnd);
    const char *driver = SDL_GetCurrentVideoDriver();
    if (!window) return NULL;
    kit_give_up_drawing((HWND)hwnd);
    if (driver && (!strcmp(driver, "dummy") || !strcmp(driver, "offscreen"))) return NULL;
    SDL_PropertiesID properties = SDL_GetWindowProperties(window);
    SDL_MetalView view = SDL_GetPointerProperty(properties, name, NULL);
    if (!view) {
        view = SDL_Metal_CreateView(window);
        if (!view) return fprintf(stderr, "d3d11: no Metal view: %s\n", SDL_GetError()), NULL;
        SDL_SetPointerPropertyWithCleanup(properties, name, view, destroy_view, NULL);
    }
    return SDL_Metal_GetLayer(view);
}

static int display_mode(int32_t index, kit_d3d9_mode *mode)
{
    static const uint16_t sizes[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1152, 864}, {1280, 720}, {1280, 800},
        {1280, 960}, {1280, 1024}, {1440, 900}, {1600, 900}, {1600, 1200}, {1680, 1050}, {1920, 1080}, {1920, 1200},
        {2560, 1440}, {2560, 1600}, {3840, 2160}};
    const SDL_DisplayMode *desktop = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
    uint32_t width = desktop ? (uint32_t)desktop->w : 1024, height = desktop ? (uint32_t)desktop->h : 768;
    float density = desktop && desktop->pixel_density > 0 ? desktop->pixel_density : 1;
    uint32_t most_across = (uint32_t)((float)width * density + 0.5f), most_down = (uint32_t)((float)height * density + 0.5f);
    mode->refresh = desktop && desktop->refresh_rate > 0 ? (uint32_t)(desktop->refresh_rate + 0.5f) : 60;
    mode->width = width, mode->height = height;
    if (index < 0) { /* the one now, which may be the program's own */
        if (kit_display_is_open()) mode->width = (uint32_t)GetSystemMetrics(SM_CXSCREEN), mode->height = (uint32_t)GetSystemMetrics(SM_CYSCREEN);
        return 1;
    }
    for (size_t i = 0; i < SDL_arraysize(sizes); ++i) {
        if (sizes[i][0] > most_across || sizes[i][1] > most_down || index--) continue;
        mode->width = sizes[i][0], mode->height = sizes[i][1];
        return 1;
    }
    if (index == 0) return 1;
    mode->width = most_across, mode->height = most_down;
    return index == 1 && density != 1;
}

static void take_picture(const char *file)
{
    snprintf(picture_file, sizeof picture_file, "%s", file);
    kit_picture_waiting = true;
}

/* Asked at each Present, so this is also where a program is held back. */
static int picture_wanted(void *hwnd)
{
    (void)hwnd;
    kit_pace_inside();
    return kit_picture_waiting;
}

static void picture(void *hwnd, const void *pixels, int32_t pitch, uint32_t width, uint32_t height)
{
    (void)hwnd;
    SDL_Surface *surface = !pixels ? NULL
        : SDL_CreateSurfaceFrom((int)width, (int)height, SDL_PIXELFORMAT_XRGB8888, (void *)(uintptr_t)pixels, pitch);
    if (!surface || !SDL_SavePNG(surface, picture_file)) fprintf(stderr, "no picture: %s\n", SDL_GetError());
    SDL_DestroySurface(surface);
    kit_picture_waiting = false;
}

static void *take_memory(size_t size) { return kit_take_memory ? kit_take_memory(size) : NULL; }
static void give_memory(void *memory, size_t size) { kit_give_memory(memory, size); }

static const kit_d3d9_host host = {window_size, present_area, is_window, is_minimized, resize_window, set_fullscreen,
    metal_layer, display_mode, picture_wanted, picture, take_memory, give_memory};

static void prepare(void)
{
    char folder[1024];
    const char *home = getenv("HOME");
    kit_take_picture = take_picture;
    if (home && snprintf(folder, sizeof folder, "%s/Library/Application Support/%s", home, kit_program_name) < (int)sizeof folder) {
        mkdir(folder, 0700);
        SDL_setenv_unsafe("DXVK_SHADER_CACHE_PATH", folder, 0);
    }
    SDL_setenv_unsafe("MVK_CONFIG_LOG_LEVEL", "1", 0);
}

const kit_d3d9_host *kit_d3d11_prepare(void)
{
    prepare();
    return &host;
}

const struct kit_d3d9_host *kit_d3d11_window_host(void) { return &host; }

int32_t kit_d3d11_create_device(const void *adapter, uint32_t driver_type, void *software, uint32_t flags,
    const uint32_t *feature_levels, uint32_t feature_level_count, uint32_t sdk_version, void **device,
    uint32_t *chosen_feature_level, void **immediate_context)
{
    prepare();
    return kit_dxvk_create_d3d11(adapter, driver_type, software, flags, feature_levels, feature_level_count,
        sdk_version, device, chosen_feature_level, immediate_context, &host);
}

int32_t kit_d3d11_create_device_and_swap_chain(const void *adapter, uint32_t driver_type, void *software,
    uint32_t flags, const uint32_t *feature_levels, uint32_t feature_level_count, uint32_t sdk_version,
    const kit_d3d11_swap_chain_desc *swap_chain_desc, void **swap_chain, void **device,
    uint32_t *chosen_feature_level, void **immediate_context)
{
    prepare();
    return kit_dxvk_create_d3d11_swapchain(adapter, driver_type, software, flags, feature_levels, feature_level_count,
        sdk_version, swap_chain_desc, swap_chain, device, chosen_feature_level, immediate_context, &host);
}

int32_t kit_dxgi_create_factory(const void *iid, void **factory)
{
    prepare();
    return kit_dxvk_create_dxgi_factory(0, iid, factory, &host);
}

int32_t kit_dxgi_create_factory1(const void *iid, void **factory)
{
    prepare();
    return kit_dxvk_create_dxgi_factory(0, iid, factory, &host);
}

int32_t kit_dxgi_create_factory2(uint32_t flags, const void *iid, void **factory)
{
    prepare();
    return kit_dxvk_create_dxgi_factory(flags, iid, factory, &host);
}
