// The label with the pictures a second. A view of its own above the views of SDL, Metal and the game, so the Mac puts it there
// and no game has to be drawn again for it. It lets every click through.
#import <AppKit/AppKit.h>

#include "rate.h"

@interface KitRateLabel : NSTextField
@end
@implementation KitRateLabel
- (NSView *)hitTest:(NSPoint)point { (void)point; return nil; }
@end

static KitRateLabel *label;

void kit_rate_label(SDL_Window *window, const char *text)
{
    NSWindow *in = window ? (__bridge NSWindow *)SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, NULL) : nil;
    if (!text || !in) return [label removeFromSuperview]; // there is no such window in a hidden run
    @autoreleasepool {
        if (!label) {
            label = [KitRateLabel labelWithString:@""];
            label.font = [NSFont monospacedDigitSystemFontOfSize:13 weight:NSFontWeightSemibold];
            label.textColor = NSColor.whiteColor;
            label.alignment = NSTextAlignmentCenter;
            label.wantsLayer = YES;
            label.layer.backgroundColor = [NSColor colorWithWhite:0 alpha:0.6].CGColor;
            label.layer.cornerRadius = 6;
            label.autoresizingMask = NSViewMaxXMargin | NSViewMinYMargin;
            label.accessibilityElement = NO; // a number that changes each second is only in the way of VoiceOver
        }
        label.stringValue = @(text);
        [label sizeToFit];
        NSView *content = in.contentView;
        NSSize size = NSMakeSize(ceil(label.frame.size.width) + 12, ceil(label.frame.size.height) + 4);
        CGFloat top = content.isFlipped ? 8 : content.bounds.size.height - size.height - 8;
        label.frame = NSMakeRect(8, top, size.width, size.height);
        // A game that turns to Direct3D or opens another window brings a new view, which would cover this one.
        if (label.superview != content || content.subviews.lastObject != label) [content addSubview:label positioned:NSWindowAbove relativeTo:nil];
    }
}
