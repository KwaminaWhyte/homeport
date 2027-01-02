/* Where there is no AppKit the numbers are only traced. */
#include "panel.h"

bool kit_panel_show(SDL_Window *window, bool on) { return (void)window, (void)on, false; }
void kit_panel_draw(const KitNumbers *numbers, bool all) { (void)numbers, (void)all; }
