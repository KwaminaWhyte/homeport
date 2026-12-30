// The label with the pictures a second lies above whatever the game shows, and goes away again. The window is never put on the
// screen: SDL's own is a hidden one, which is told that this is its NSWindow. With a file's name, the picture is kept to look at.
#import <AppKit/AppKit.h>
#import <QuartzCore/CAMetalLayer.h>

#include "../../kit/src/window/rate.h"

#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static NSBitmapImageRep *picture(NSView *view)
{
    NSBitmapImageRep *out = [view bitmapImageRepForCachingDisplayInRect:view.bounds];
    [view cacheDisplayInRect:view.bounds toBitmapImageRep:out];
    return out;
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        [NSApplication.sharedApplication setActivationPolicy:NSApplicationActivationPolicyProhibited];
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        CHECK(SDL_Init(SDL_INIT_VIDEO));
        SDL_Window *window = SDL_CreateWindow("", 320, 200, SDL_WINDOW_HIDDEN);
        CHECK(window);
        kit_rate_label(window, "60 fps"); // a hidden run has no Mac window, and nothing happens
        NSWindow *mac = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 320, 200) styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:YES];
        mac.releasedWhenClosed = NO;
        SDL_SetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, (__bridge void *)mac);
        NSView *content = mac.contentView, *game = [[NSView alloc] initWithFrame:content.bounds];
        game.wantsLayer = YES;
        game.layer = [CAMetalLayer layer]; // as Direct3D's view
        [content addSubview:game];

        kit_rate_label(window, "60 fps");
        NSView *label = content.subviews.lastObject;
        CHECK(content.subviews.count == 2 && label != game);
        CHECK(NSContainsRect(content.bounds, label.frame) && label.frame.origin.x == 8 && NSMaxY(content.bounds) - NSMaxY(label.frame) == 8);
        CHECK(![label hitTest:NSMakePoint(NSMidX(label.frame), NSMidY(label.frame))]); // a click goes to the game
        CHECK([content hitTest:NSMakePoint(NSMidX(label.frame), NSMidY(label.frame))] == game);
        NSBitmapImageRep *drawn = picture(content);
        NSInteger scale = drawn.pixelsWide / 320, bright = 0;
        for (NSInteger y = 8 * scale; y < 30 * scale; ++y) for (NSInteger x = 8 * scale; x < NSMaxX(label.frame) * scale; ++x) bright += [drawn colorAtX:x y:y].brightnessComponent > 0.8;
        CHECK(bright > 20); // the letters
        if (argc > 1) [[drawn representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:@(argv[1]) atomically:YES];

        NSView *next = [[NSView alloc] initWithFrame:content.bounds]; // another view of the game comes over it
        [content addSubview:next];
        kit_rate_label(window, "9 fps");
        CHECK(content.subviews.count == 3 && content.subviews.lastObject == label);
        [mac setContentSize:NSMakeSize(640, 480)];
        CHECK(NSMaxY(content.bounds) - NSMaxY(label.frame) == 8); // it stays in its corner
        kit_rate_label(window, NULL);
        CHECK(content.subviews.count == 2 && !label.superview);
        SDL_Quit();
    }
    return 0;
}
