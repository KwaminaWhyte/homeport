// The strip beside a Mac's camera: a small height, or none, and the same for a drawing thread.
#import <AppKit/AppKit.h>

#include "../../kit/src/window/screen.h"

#include <stdio.h>

int main(void)
{
    @autoreleasepool {
        __block float there = -1;
        float here = kit_screen_notch();
        dispatch_group_t group = dispatch_group_create();
        dispatch_group_async(group, dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{ there = kit_screen_notch(); });
        dispatch_group_wait(group, DISPATCH_TIME_FOREVER);
        printf("notch: %g\n", here);
        return here >= 0 && here < 100 && there == here ? 0 : 1;
    }
}
