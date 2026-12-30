/* Direct3D 3 to 7 for the kit's windows. The drawing is D7VK's (kit/third_party/d7vk), which wraps the kit's DirectDraw
 * objects and shows its pictures through the Direct3D 9 host. The host here differs in one thing: the window stays shared
 * with DirectDraw, which shows its own screen before, after and between the pictures. */
#include "kit_d3d7.h"
#include "kit_d3d7_host.h"
#include "../ddraw/kit_ddraw.h"
#include "../window/settings.h"
#include "../window/views.h"
#include "../window/window.h"

#include <stdio.h>

static const kit_d3d9_host *usual;

static void *metal_layer(void *hwnd)
{
    void *layer = usual->metal_layer(hwnd);
    kit_share_drawing(kit_show_views);
    return layer;
}

static int present_area(void *hwnd, uint32_t *width, uint32_t *height, int32_t area[4])
{
    uint32_t across, down;
    if (!usual->present_area(hwnd, width, height, area)) return 0;
    if (kit_display_is_open() || !kit_settings_fitted() || !usual->window_size(hwnd, &across, &down)) return 1;
    /* Where DirectDraw's pictures go too. */
    SDL_FRect part = kit_settings_area((int)across, (int)down, true);
    area[0] = (int32_t)(part.x + 0.5f), area[1] = (int32_t)(part.y + 0.5f);
    area[2] = (int32_t)(part.x + part.w + 0.5f), area[3] = (int32_t)(part.y + part.h + 0.5f);
    return 1;
}

static int picture_wanted(void *hwnd)
{
    kit_share_shown(true);
    return usual->picture_wanted(hwnd);
}

/* Without Vulkan the program still has its 2D. */
static HRESULT wrap(void **object, int version)
{
    static kit_d3d9_host host;
    void *wrapped = NULL;
    if (!usual) {
        usual = kit_d3d9_prepared_host();
        host = *usual;
        host.metal_layer = metal_layer, host.present_area = present_area;
        host.picture_wanted = picture_wanted;
        kit_dxvk_wrap_devices(kit_share_devices);
    }
    HRESULT result = version ? kit_dxvk_wrap_ddraw(*object, version, &host, &wrapped) : kit_dxvk_wrap_clipper(*object, &wrapped);
    if (SUCCEEDED(result)) *object = wrapped;
    else fprintf(stderr, "ddraw: no Direct3D (%08x)\n", (unsigned)result);
    return S_OK;
}

void kit_d3d7_enable(void) { kit_ddraw_wrap = wrap; }
