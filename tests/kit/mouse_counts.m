// The mouse's own movement, read from events made here. None of them is given to the system.
#import <AppKit/AppKit.h>
#include <stdio.h>

#include "../../kit/src/window/mouse_counts.h"

static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static CGEventRef event(CGEventType type, uint64_t time, double across, double down)
{
    CGEventRef made = CGEventCreateMouseEvent(NULL, type, CGPointMake(10, 10), kCGMouseButtonLeft);
    CGEventSetTimestamp(made, time);
    CGEventSetDoubleValueField(made, kCGEventUnacceleratedPointerMovementX, across);
    CGEventSetDoubleValueField(made, kCGEventUnacceleratedPointerMovementY, down);
    return (CGEventRef)CFAutorelease(made);
}
// What SDL says of an event, and what the program is told then.
static bool told(MouseCounts *counts, CGEventRef from, float sdl_across, float sdl_down, float across, float down)
{
    SDL_MouseMotionEvent motion = {.x = 500, .y = 400, .xrel = sdl_across, .yrel = sdl_down};
    kit_counts_stamp(counts, from, &motion);
    float x = motion.xrel, y = motion.yrel;
    return kit_counts_of(&motion, &x, &y) && x == across && y == down && motion.xrel == sdl_across && motion.yrel == sdl_down;
}

int main(void)
{
    @autoreleasepool {
        MouseCounts counts = {0};
        float x = 7, y = 7;
        CHECK(told(&counts, event(kCGEventMouseMoved, 1, 3, -2), 9, -6, 3, -2)); // a fast hand
        CHECK(told(&counts, event(kCGEventLeftMouseDragged, 2, 4, 0), 1, 0, 4, 0));
        CHECK(!kit_counts_take(&counts, &x, &y) && x == 7);

        // Too slow for SDL, which says nothing: it comes with the next one, or at the end.
        CHECK(kit_counts_add(&counts, event(kCGEventMouseMoved, 3, 1, 0)) && kit_counts_add(&counts, event(kCGEventMouseMoved, 4, 1, 1)));
        CHECK(told(&counts, event(kCGEventMouseMoved, 5, 1, 0), 1, 0, 3, 1));
        CHECK(kit_counts_add(&counts, event(kCGEventMouseMoved, 6, 1, 0)) && kit_counts_take(&counts, &x, &y) && x == 1 && y == 0);

        // Seen by SDL and by the program, in either order, it counts once.
        CGEventRef twice = event(kCGEventMouseMoved, 7, 5, 5);
        CHECK(told(&counts, twice, 8, 8, 5, 5) && kit_counts_add(&counts, twice) && !kit_counts_take(&counts, &x, &y));
        twice = event(kCGEventMouseMoved, 8, 6, 6);
        CHECK(kit_counts_add(&counts, twice) && told(&counts, twice, 8, 8, 6, 6) && !kit_counts_take(&counts, &x, &y));

        // Without numbers, or without an event of the right kind, SDL's stand.
        CHECK(told(&counts, event(kCGEventMouseMoved, 9, 0, 0), 2, -3, 2, -3));
        CHECK(told(&counts, NULL, 2.5f, 1, 2.5f, 1));
        CHECK(told(&counts, event(kCGEventLeftMouseDown, 10, 9, 9), 1, 1, 1, 1));
        CHECK(kit_counts_add(&counts, event(kCGEventMouseMoved, 11, 2, 0)) && told(&counts, event(kCGEventMouseMoved, 12, 0, 0), 1, 1, 3, 1)); // two mice
        // An event that nobody looked at is as SDL made it.
        SDL_MouseMotionEvent plain = {.x = 500, .y = 400, .xrel = 1, .yrel = 2};
        x = 1, y = 2;
        CHECK(!kit_counts_of(&plain, &x, &y) && x == 1 && y == 2);

        // The fields live through AppKit's own events, which is how they come to a program.
        NSEvent *wrapped = [NSEvent eventWithCGEvent:event(kCGEventMouseMoved, 13, 11, -12)];
        CHECK(wrapped && kit_counts_add(&counts, wrapped.CGEvent) && kit_counts_take(&counts, &x, &y) && x == 11 && y == -12);
    }
    return failures != 0;
}
