#import <QuartzCore/QuartzCore.h>

#include "d3d7_layer.h"

void kit_d3d7_hide_layer(SDL_Renderer *renderer, bool hidden)
{
    CALayer *layer = (__bridge CALayer *)SDL_GetRenderMetalLayer(renderer);
    if (!layer || layer.hidden == hidden) return;
    [CATransaction begin];
    [CATransaction setDisableActions:YES]; // at once, without fading
    layer.hidden = hidden;
    [CATransaction commit];
}
