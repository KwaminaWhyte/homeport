/* Whether a person plays, and where the kit keeps its own notes about that. They stay on this Mac: Homeport reads them. */
#include "person.h"
#include "clock.h"
#include "window.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

bool kit_person_plays(void)
{
    const char *driver = SDL_GetCurrentVideoDriver();
    return driver && strcmp(driver, "dummy") && strcmp(driver, "offscreen") && !kit_clock_is_virtual() && !kit_scripted();
}

bool kit_person_file(char *out, size_t size, const char *name)
{
    const char *home = getenv("HOME");
    int length = home ? snprintf(out, size, "%s/Library/Application Support/%s", home, kit_program_name) : 0;
    if (length <= 0 || (size_t)length + strlen(name) + 2 > size) return false;
    mkdir(out, 0755);
    out[length] = '/';
    strcpy(out + length + 1, name);
    return true;
}
