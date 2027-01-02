/* What DXVK asks the kit about windows and displays. Included by the kit and, through our patch, by
 * DXVK, whose windows.h differs from the kit's; so only plain types here. */
#ifndef KIT_D3D9_HOST_H
#define KIT_D3D9_HOST_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct kit_d3d9_mode {
    uint32_t width, height, refresh;
} kit_d3d9_mode;

typedef struct kit_d3d9_host {
    /* The client area as the game sees it. */
    int (*window_size)(void *hwnd, uint32_t *width, uint32_t *height);
    /* The real pixels the window has, and the left, top, right and bottom of the part to draw in. */
    int (*present_area)(void *hwnd, uint32_t *width, uint32_t *height, int32_t area[4]);
    int (*is_window)(void *hwnd);
    int (*is_minimized)(void *hwnd);
    int (*resize_window)(void *hwnd, uint32_t width, uint32_t height);
    /* As the kit does for DirectDraw: the image is scaled to a large window and the display's own mode
     * never changes. width and height are the size the game asked for, which its window then reports. */
    int (*set_fullscreen)(void *hwnd, int fullscreen, uint32_t width, uint32_t height);
    /* The window's CAMetalLayer, or NULL when nothing can be shown (SDL's dummy driver). */
    void *(*metal_layer)(void *hwnd);
    /* index -1 is the current mode; others count up until this returns 0. */
    int (*display_mode)(int32_t index, kit_d3d9_mode *mode);
    /* Asked at each Present; after a yes, picture gets the image as 32-bit XRGB, or NULL if it failed. */
    int (*picture_wanted)(void *hwnd);
    void (*picture)(void *hwnd, const void *pixels, int32_t pitch, uint32_t width, uint32_t height);
    /* Memory for what the program maps, in whole pages, or NULL to use Vulkan's own. Any thread may call these. */
    void *(*take_memory)(size_t size);
    void (*give_memory)(void *memory, size_t size);
} kit_d3d9_host;

/* What DXVK has done since a device was made. Pipelines are made by tasks of their own, so there are tasks still to be done. */
typedef struct kit_graphics_counts {
    uint64_t draws, dispatches, passes, pipelines, tasks, tasks_done;
} kit_graphics_counts;
/* Called at each Present, on the thread that presents. */
typedef void (*kit_graphics_counted)(const kit_graphics_counts *counts);
/* Exported by libdxvk_d3d9 and libdxvk_d3d11: void kit_dxvk_d3d9_count(kit_graphics_counted), NULL for no more. The kit looks for
 * them by name, and not through the host above, so that a kit and libraries of different age still go together. */

struct IDirect3D9;
struct IDirect3D9Ex;

/* The kit's own, with its settings made: for Direct3D 8, which DXVK draws with its Direct3D 9. */
const kit_d3d9_host *kit_d3d9_prepared_host(void);

/* Exported by DXVK as built by the kit. */
struct IDirect3D9 *kit_dxvk_create(unsigned sdk_version, const kit_d3d9_host *host);
int32_t kit_dxvk_create_ex(unsigned sdk_version, struct IDirect3D9Ex **d3d, const kit_d3d9_host *host);

#ifdef __cplusplus
}
#endif

#endif
