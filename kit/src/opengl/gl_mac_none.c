/* Where the kit has no OpenGL. */
#include "gl_mac.h"
#include "../window/views.h"

bool kit_gl_mac_start(void) { return false; }
void *kit_gl_mac_function(const char *name) { (void)name; return NULL; }
void *kit_gl_mac_create(bool core, void *share) { (void)core, (void)share; return NULL; }
void kit_gl_mac_destroy(void *context) { (void)context; }
bool kit_gl_mac_copy(void *from, void *to, unsigned mask) { (void)from, (void)to, (void)mask; return false; }
void kit_gl_mac_current(void *context) { (void)context; }
void *kit_gl_mac_surface(int width, int height) { (void)width, (void)height; return NULL; }
void kit_gl_mac_surface_done(void *surface) { (void)surface; }
bool kit_gl_mac_attach(void *surface) { (void)surface; return false; }
void kit_gl_mac_show(void *layer, void *surface, int width, int height, const int area[4], bool smooth, const float *levels, bool wait)
{
    (void)layer, (void)surface, (void)width, (void)height, (void)area, (void)smooth, (void)levels, (void)wait;
}
bool kit_gl_mac_picture(void *surface, int width, int height, const float *levels, uint32_t *out)
{
    (void)surface, (void)width, (void)height, (void)levels, (void)out;
    return false;
}
void kit_show_views(SDL_Renderer *renderer, KitView view) { (void)renderer, (void)view; }
void kit_guard_view(SDL_Window *window) { (void)window; }
