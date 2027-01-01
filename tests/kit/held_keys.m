// A key that is held repeats in a game: the Mac's menu of accents stays away. No window is made and nothing comes to the front.
#import <AppKit/AppKit.h>
#include <SDL3/SDL.h>
#include <stdio.h>

#include "../../kit/src/window/held_keys.h"

int main(void)
{
    SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "cocoa");
    if (!kit_start_video()) {
        printf("skipped: there is no screen here: %s\n", SDL_GetError());
        return 0;
    }
    NSNumber *menu = nil; // SDL says it once the program counts as started, which comes with its first events
    for (int i = 0; i < 100 && !menu; ++i, SDL_Delay(10)) {
        SDL_PumpEvents();
        menu = [[NSUserDefaults standardUserDefaults] volatileDomainForName:NSRegistrationDomain][@"ApplePressAndHoldEnabled"];
    }
    SDL_Quit();
    if (menu && !menu.boolValue) return 0;
    fprintf(stderr, "FAILED: a held key opens the menu of accents (%s)\n", menu ? "it is on" : "nothing was said");
    return 1;
}
