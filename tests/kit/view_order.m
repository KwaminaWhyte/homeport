// The dialogs of the window layer lie in front of Direct3D's picture, in whatever order the two views came, and below the panel over the
// game. The window is a real one of the Mac that is never shown.
#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>

#include "../../kit/src/window/views.h"

#include <SDL3/SDL_metal.h>
#include <stdio.h>

#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static NSView *view_of(SDL_Renderer *renderer) { return (NSView *)((__bridge CALayer *)SDL_GetRenderMetalLayer(renderer)).delegate; }

int main(void)
{
    @autoreleasepool {
        SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "cocoa");
        if (!SDL_Init(SDL_INIT_VIDEO)) return printf("skipped: no display (%s)\n", SDL_GetError()), 77;
        for (int before = 0; before < 2; ++before) { // with a renderer from before Direct3D, whose view stays, and without
            SDL_Window *window = SDL_CreateWindow("", 320, 200, SDL_WINDOW_HIDDEN);
            CHECK(window);
            if (before) SDL_DestroyRenderer(SDL_CreateRenderer(window, "metal"));
            SDL_MetalView direct = SDL_Metal_CreateView(window);
            CHECK(direct && SDL_SetPointerProperty(SDL_GetWindowProperties(window), KIT_METAL_VIEW, direct));
            kit_guard_view(window);
            NSView *under = (__bridge NSView *)direct, *content = under.superview, *panel = [[NSView alloc] initWithFrame:content.bounds];
            [content addSubview:panel];
            for (int again = 0; again < 3; ++again) { // as when Direct3D starts anew
                SDL_Renderer *renderer = SDL_CreateRenderer(window, "metal");
                CHECK(renderer);
                kit_show_views(renderer, KIT_VIEW_CLEAR);
                NSView *over = view_of(renderer);
                NSArray<NSView *> *views = content.subviews;
                CHECK(over && over != under && over.superview == content && [views indexOfObject:over] > [views indexOfObject:under]);
                CHECK([views indexOfObject:over] < [views indexOfObject:panel] && views.firstObject != under);
                CHECK(!over.layer.hidden && !over.layer.opaque && over.window && SDL_RenderClear(renderer) && SDL_RenderPresent(renderer));
                kit_show_views(renderer, KIT_VIEW_WHOLE);
                CHECK(!over.layer.hidden && over.layer.opaque);
                kit_show_views(renderer, KIT_VIEW_AWAY);
                CHECK(over.layer.hidden && !under.layer.hidden);
                SDL_DestroyRenderer(renderer);
            }
            int metal = 0;
            for (NSView *view in content.subviews) metal += [view.layer isKindOfClass:CAMetalLayer.class];
            CHECK(metal == 2); // none is left from the renderers before
            SDL_Metal_DestroyView(direct), SDL_DestroyWindow(window);
        }
        SDL_Quit();
        puts("ok");
    }
    return 0;
}
