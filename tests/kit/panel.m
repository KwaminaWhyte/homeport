// The panel lies above whatever the game shows, fits the window, lets clicks through and goes away again. The window is never put on the
// screen: SDL's own is a hidden one, which is told that this is its NSWindow. With a folder's name, the pictures are kept to look at.
#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>

#include "../../kit/src/window/panel.h"

#include <pthread.h>

#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static KitNumbers numbers = {
    .frames = {.count = 1380, .rate = 46, .now = 21.7, .mean = 19.9, .least = 17.8, .most = 27.8, .late = 24.7, .low1 = 38, .low01 = 36, .all = 136068},
    .held = KIT_HELD_PROCESSOR, .refresh = 120, .processor = "Apple M4 Pro", .cores = 14, .fast = 10, .slow = 4, .game = 0.38f, .whole = 0.61f, .busiest = 0.97f,
    .core = {0.9f, 0.3f, 0.5f, 0.2f, 1, 0.8f, 0.7f, 0.65f, 0.6f, 0.3f, 0.2f, 0.1f, 0.05f, 0}, .graphics = "Apple M4 Pro", .graphics_cores = 20, .graphics_whole = 0.86f, .graphics_game = 0.8f,
    .graphics_ms = 17.4, .graphics_memory = 3ll << 30, .graphics_most = 17ll << 30, .memory = 24ll << 30, .memory_used = 15ll << 30, .memory_game = 5ll << 30, .swap = 978 << 20,
    .pressure = 1, .heat = KIT_HEAT_WARM, .read_all = 900 << 20, .reads = 3.4e6, .writes = 0, .counted = true,
    .counts = {.draws = 2491, .passes = 31, .dispatches = 4, .pipelines = 13924, .making = 12}, .told_across = 1280, .told_down = 720, .across = 2560, .down = 1440};

static void *from_its_thread(void *given) { return kit_panel_draw(given, true), NULL; }
static void draw(const KitNumbers *given) // as the kit does
{
    pthread_t thread;
    pthread_create(&thread, NULL, from_its_thread, (void *)given), pthread_join(thread, NULL);
}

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
        CHECK(window && !kit_panel_show(window, true) && !kit_panel_show(NULL, true)); // a hidden run has no Mac window, and nothing happens
        draw(&numbers);
        NSWindow *mac = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 320, 200) styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:YES];
        mac.releasedWhenClosed = NO;
        SDL_SetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, (__bridge void *)mac);
        NSView *content = mac.contentView, *game = [[NSView alloc] initWithFrame:content.bounds];
        game.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
        game.wantsLayer = YES;
        game.layer = [CAMetalLayer layer]; // as Direct3D's view
        [content addSubview:game];
        content.wantsLayer = YES;
        NSView *mark = [[NSView alloc] initWithFrame:NSMakeRect(0, 192, 4, 8)]; // at the top left, which AppKit counts from below
        mark.autoresizingMask = NSViewMinYMargin;
        mark.wantsLayer = YES, mark.layer.backgroundColor = NSColor.redColor.CGColor;
        [game addSubview:mark];
        CHECK(!kit_panel_show(window, true) && content.subviews.count == 1); // no room: the caller shows the label

        uint64_t at = 1;
        kit_frames_follow(true);
        for (int i = 0; i < 400; ++i) kit_frames_note(at += (uint64_t)(20 + 3 * sin(i * 0.9) + (i % 97 == 0 ? 14 : 0)) * 1000000);
        const struct { int across, down; CGFloat wide; } sizes[] = {{320, 240, 304}, {640, 480, 604}, {480, 640, 304}, {1280, 800, 604}};
        for (int i = 0; i < 4; ++i) {
            [mac setContentSize:NSMakeSize(sizes[i].across, sizes[i].down)];
            CHECK(kit_panel_show(window, true));
            NSView *panel = content.subviews.lastObject;
            CHECK(content.subviews.count == 2 && panel != game && NSEqualRects(panel.frame, content.bounds));
            CHECK([content hitTest:NSMakePoint(40, sizes[i].down - 40)] == game); // a click goes to the game
            draw(&numbers);
            CALayer *body = panel.layer.sublayers.firstObject;
            CHECK(!body.hidden && body.contents && body.frame.size.width == sizes[i].wide && CGRectContainsRect(content.bounds, body.frame));
            CALayer *graph = body.sublayers.firstObject;
            CHECK(graph.contents && CGRectContainsRect(body.bounds, graph.frame));
            NSBitmapImageRep *drawn = picture(content);
            if (argc > 1) [[drawn representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:[NSString stringWithFormat:@"%s/panel-%d.png", argv[1], sizes[i].across] atomically:YES];
            NSInteger bright = 0;
            for (NSInteger y = 40; y < 110; ++y) for (NSInteger x = 48; x < 160; ++x) bright += [drawn colorAtX:x y:y].brightnessComponent > 0.9;
            CHECK(bright > 200); // the large number
        }

        // Nothing known, as on a Mac that no longer tells: nothing falls over, and nothing is made up.
        KitNumbers none = {.game = -1, .whole = -1, .busiest = -1, .graphics_whole = -1, .graphics_game = -1, .graphics_ms = -1, .graphics_memory = -1, .graphics_most = -1,
            .memory = -1, .memory_used = -1, .memory_game = -1, .swap = -1, .read_all = -1, .reads = -1, .writes = -1};
        draw(&none);
        if (argc > 1) [[picture(content) representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:[NSString stringWithFormat:@"%s/panel-none.png", argv[1]] atomically:YES];

        NSView *panel = content.subviews.lastObject, *next = [[NSView alloc] initWithFrame:content.bounds]; // another view of the game comes over it
        [content addSubview:next];
        CHECK(kit_panel_show(window, true) && content.subviews.count == 3 && content.subviews.lastObject == panel);
        draw(NULL);
        CHECK(panel.layer.sublayers.firstObject.hidden); // opened again: the old numbers are not shown
        CHECK(!kit_panel_show(window, false) && content.subviews.count == 2 && !panel.superview);
        SDL_Quit();
    }
    return 0;
}
