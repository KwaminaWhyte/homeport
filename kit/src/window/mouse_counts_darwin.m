// The mouse's own movement, from two fields of the events that AppKit hands to this program. Nothing listens to other
// programs' events, which would need the player's permission.
#import <AppKit/AppKit.h>

#include "mouse_counts.h"

enum : Uint32 { STAMPED = 0x4b435453 }; // in SDL's unused field: x and y are the mouse's own movement, not a place

// Adds an event's numbers once, however often it is seen. False: it has none.
bool kit_counts_add(MouseCounts *counts, const void *event)
{
    CGEventRef from = (CGEventRef)event;
    if (!from) return false;
    CGEventType type = CGEventGetType(from);
    if (type != kCGEventMouseMoved && type != kCGEventLeftMouseDragged && type != kCGEventRightMouseDragged && type != kCGEventOtherMouseDragged) return false;
    uint64_t time = CGEventGetTimestamp(from);
    if (time == counts->last) return counts->had;
    double across = CGEventGetDoubleValueField(from, kCGEventUnacceleratedPointerMovementX);
    double down = CGEventGetDoubleValueField(from, kCGEventUnacceleratedPointerMovementY);
    counts->last = time, counts->had = across != 0 || down != 0;
    counts->across += across, counts->down += down;
    return counts->had;
}

bool kit_counts_take(MouseCounts *counts, float *across, float *down)
{
    if (counts->across == 0 && counts->down == 0) return false;
    *across = (float)counts->across, *down = (float)counts->down;
    counts->across = counts->down = 0;
    return true;
}

// Writes the movement into SDL's event, with what came before it. An event without numbers of its own counts as SDL has it.
void kit_counts_stamp(MouseCounts *counts, const void *event, SDL_MouseMotionEvent *motion)
{
    if (!kit_counts_add(counts, event)) counts->across += motion->xrel, counts->down += motion->yrel;
    motion->x = motion->y = 0;
    kit_counts_take(counts, &motion->x, &motion->y);
    motion->reserved = STAMPED;
}

bool kit_counts_of(const SDL_MouseMotionEvent *event, float *across, float *down)
{
    if (event->reserved != STAMPED) return false;
    *across = event->x, *down = event->y;
    return true;
}

static MouseCounts now;
static id monitor;

static bool held(void)
{
    SDL_Window *window = SDL_GetKeyboardFocus();
    return monitor && window && SDL_GetWindowRelativeMouseMode(window);
}

// SDL calls this while it handles the Mac's event.
static bool SDLCALL stamp(void *data, SDL_Event *event)
{
    (void)data;
    if (event->type != SDL_EVENT_MOUSE_MOTION) return true;
    event->motion.reserved = 0;
    if (held()) kit_counts_stamp(&now, NSApp.currentEvent.CGEvent, &event->motion);
    return true;
}

// SDL says nothing of an event that moves the pointer by less than a point, so each is seen here as well.
void kit_counts_follow(bool on)
{
    const char *driver = SDL_GetCurrentVideoDriver();
    if (on && (!driver || SDL_strcmp(driver, "cocoa"))) return;
    if (on == (monitor != nil)) return;
    now = (MouseCounts){0};
    // Two events made into one might keep the numbers of only one.
    static BOOL together;
    if (on) {
        together = NSEvent.mouseCoalescingEnabled;
        NSEvent.mouseCoalescingEnabled = NO;
        monitor = [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskMouseMoved | NSEventMaskLeftMouseDragged | NSEventMaskRightMouseDragged | NSEventMaskOtherMouseDragged
                                                        handler:^NSEvent *(NSEvent *event) {
                                                            if (held()) kit_counts_add(&now, event.CGEvent);
                                                            return event;
                                                        }];
        SDL_AddEventWatch(stamp, NULL);
    } else {
        SDL_RemoveEventWatch(stamp, NULL);
        [NSEvent removeMonitor:monitor];
        monitor = nil;
        NSEvent.mouseCoalescingEnabled = together;
    }
}

bool kit_counts_left(float *across, float *down) { return kit_counts_take(&now, across, down); }
