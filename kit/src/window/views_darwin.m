#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>

#include "views.h"

static NSView *direct_view(SDL_Window *window)
{
    return (__bridge NSView *)SDL_GetPointerProperty(SDL_GetWindowProperties(window), KIT_METAL_VIEW, NULL);
}

// SDL leaves a renderer's view in the window when the renderer goes, and gives a new one the first view there, if Metal draws in it.
// Another view at that place keeps it from taking Direct3D's, and both from drawing in the same one.
void kit_guard_view(SDL_Window *window)
{
    NSView *view = direct_view(window), *all = view.superview;
    if (!all || all.subviews.firstObject != view) return;
    [all addSubview:[[NSView alloc] initWithFrame:NSZeroRect] positioned:NSWindowBelow relativeTo:nil];
}

// The view that came last is in front, which is Direct3D's when there was a renderer before it, or even above the panel. The place is right
// above Direct3D's. Views that earlier renderers left behind go.
static void put_in_front(SDL_Renderer *renderer, CALayer *layer)
{
    NSView *under = direct_view(SDL_GetRenderWindow(renderer));
    NSView *view = [(id)layer.delegate isKindOfClass:NSView.class] ? (NSView *)layer.delegate : nil, *all = view.superview;
    if (!under || !all || under == view || under.superview != all) return;
    NSUInteger place = [all.subviews indexOfObject:under] + 1;
    if (all.subviews.count > place && all.subviews[place] == view) return;
    for (NSView *other in all.subviews.copy) {
        if (other != view && other != under && [other.layer isKindOfClass:CAMetalLayer.class]) [other removeFromSuperview];
    }
    [all addSubview:view positioned:NSWindowAbove relativeTo:under];
    kit_guard_view(SDL_GetRenderWindow(renderer));
}

void kit_show_views(SDL_Renderer *renderer, KitView view)
{
    CALayer *layer = (__bridge CALayer *)SDL_GetRenderMetalLayer(renderer);
    bool hidden = view == KIT_VIEW_AWAY, opaque = view != KIT_VIEW_CLEAR;
    if (layer && !hidden) put_in_front(renderer, layer);
    if (!layer || (layer.hidden == hidden && layer.opaque == opaque)) return;
    [CATransaction begin];
    [CATransaction setDisableActions:YES]; // at once, without fading
    layer.opaque = opaque;
    layer.hidden = hidden;
    [CATransaction commit];
}
