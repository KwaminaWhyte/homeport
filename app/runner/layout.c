/* A runner only runs code that was built for it. Registers, tables and calls change from one Homeport to the next, and old code would go
 * wrong without a word. The library is linked weakly, and build_code.py's loosen() makes its calls weak, so both load whatever is missing on
 * either side, and this is said before main. GUEST_LAYOUT comes from build_code.py's layout(). */
#include "layout.h"
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#undef main /* window/game_names.h, which every file of the runner includes, gives a game's own another name */
int main(int argc, char **argv);
extern const char guest_layout[] __attribute__((weak_import)); /* games made before it was there have none */

/* From the Finder nobody reads stderr. A run without windows, as Homeport's own trial is, shows none. */
static void tell_player(void)
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (!driver) driver = getenv("SDL_VIDEODRIVER");
    if (driver && !strcmp(driver, "dummy")) return;
    CFStringRef name = CFBundleGetValueForInfoDictionaryKey(CFBundleGetMainBundle(), kCFBundleNameKey);
    CFStringRef title = CFStringCreateWithFormat(NULL, NULL, CFSTR("%@ needs to be converted again"), name ? name : CFSTR("This game"));
    CFOptionFlags answer;
    CFUserNotificationDisplayAlert(0, kCFUserNotificationStopAlertLevel, NULL, NULL, NULL, title,
        CFSTR("This app was put together from two versions of Homeport, which do not fit. Open Homeport and make the game again."),
        CFSTR("OK"), NULL, NULL, &answer);
}

/* Where the runner begins (see app_runner in CMakeLists.txt), and not a constructor: Foundation makes no strings that early. */
int layout_main(int argc, char **argv)
{
    if (guest_layout && !strcmp(guest_layout, GUEST_LAYOUT)) return main(argc, argv);
    fputs("converted program stopped: this game's code was made by another version of Homeport than its runner. Convert this game again\n", stderr);
    fflush(stderr);
    tell_player();
    _exit(70);
}
