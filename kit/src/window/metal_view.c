/* The view that Direct3D and OpenGL show their pictures in, behind that of the window layer. */
#include "views.h"
#include "window.h"

#include <SDL3/SDL_metal.h>
#include <stdio.h>
#include <string.h>

static void SDLCALL destroy_view(void *user, void *view) { (void)user, SDL_Metal_DestroyView(view); }

void *kit_metal_layer(void)
{
    static const char name[] = KIT_METAL_VIEW; /* kept with the window, and destroyed with it */
    SDL_Window *window = kit_shown();
    const char *driver = SDL_GetCurrentVideoDriver();
    if (!window || (driver && (!strcmp(driver, "dummy") || !strcmp(driver, "offscreen")))) return NULL;
    SDL_PropertiesID properties = SDL_GetWindowProperties(window);
    SDL_MetalView view = SDL_GetPointerProperty(properties, name, NULL);
    if (!view) {
        view = SDL_Metal_CreateView(window);
        if (!view) return fprintf(stderr, "no Metal view: %s\n", SDL_GetError()), NULL;
        SDL_SetPointerPropertyWithCleanup(properties, name, view, destroy_view, NULL);
        kit_guard_view(window);
    }
    return SDL_Metal_GetLayer(view);
}
