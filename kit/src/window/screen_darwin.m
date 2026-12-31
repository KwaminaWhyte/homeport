// The strip beside the camera of a Mac with a notch.
#import <AppKit/AppKit.h>

#include "screen.h"

float kit_screen_notch(void)
{
    static _Atomic float known = -1;
    if (NSThread.isMainThread || known < 0) { // a drawing thread takes what was last seen
        CGDirectDisplayID main = CGMainDisplayID();
        float top = 0;
        for (NSScreen *screen in NSScreen.screens) {
            if ([screen.deviceDescription[@"NSScreenNumber"] unsignedIntValue] == main) top = (float)screen.safeAreaInsets.top;
        }
        known = top;
    }
    return known;
}
