#import <QuartzCore/QuartzCore.h>

#include "d3d7_layer.h"

void kit_d3d7_show_layer(SDL_Renderer *renderer, KitView view)
{
    CALayer *layer = (__bridge CALayer *)SDL_GetRenderMetalLayer(renderer);
    bool hidden = view == KIT_VIEW_AWAY, opaque = view != KIT_VIEW_CLEAR;
    if (!layer || (layer.hidden == hidden && layer.opaque == opaque)) return;
    [CATransaction begin];
    [CATransaction setDisableActions:YES]; // at once, without fading
    layer.opaque = opaque;
    layer.hidden = hidden;
    [CATransaction commit];
}
