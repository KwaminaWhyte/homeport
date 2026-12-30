/* The Mac's keys as Windows numbers them, and what the test options call the mouse's buttons. */
#include "window.h"

#include <string.h>

static WPARAM virtual_key(SDL_Keycode key)
{
    static const struct { SDL_Keycode key; WPARAM code; } keys[] = {
        {SDLK_LEFT, VK_LEFT}, {SDLK_RIGHT, VK_RIGHT}, {SDLK_UP, VK_UP}, {SDLK_DOWN, VK_DOWN}, {SDLK_HOME, VK_HOME},
        {SDLK_END, VK_END}, {SDLK_PAGEUP, VK_PRIOR}, {SDLK_PAGEDOWN, VK_NEXT}, {SDLK_INSERT, VK_INSERT},
        {SDLK_RETURN, VK_RETURN}, {SDLK_KP_ENTER, VK_RETURN}, {SDLK_ESCAPE, VK_ESCAPE}, {SDLK_SPACE, VK_SPACE},
        {SDLK_KP_0, VK_NUMPAD0},
        {SDLK_BACKSPACE, VK_BACK}, {SDLK_TAB, VK_TAB}, {SDLK_DELETE, VK_DELETE}, {SDLK_CAPSLOCK, VK_CAPITAL},
        {SDLK_LSHIFT, VK_LSHIFT}, {SDLK_RSHIFT, VK_RSHIFT}, {SDLK_LCTRL, VK_LCONTROL}, {SDLK_RCTRL, VK_RCONTROL},
        {SDLK_LALT, VK_LMENU}, {SDLK_RALT, VK_RMENU}, {SDLK_PAUSE, VK_PAUSE}, {SDLK_KP_PLUS, VK_ADD},
        {SDLK_KP_MINUS, VK_SUBTRACT}, {SDLK_KP_MULTIPLY, VK_MULTIPLY}, {SDLK_KP_DIVIDE, VK_DIVIDE}, {SDLK_KP_PERIOD, VK_DECIMAL},
        {SDLK_SEMICOLON, VK_OEM_1}, {SDLK_EQUALS, VK_OEM_PLUS}, {SDLK_COMMA, VK_OEM_COMMA}, {SDLK_MINUS, VK_OEM_MINUS},
        {SDLK_PERIOD, VK_OEM_PERIOD}, {SDLK_SLASH, VK_OEM_2}, {SDLK_GRAVE, VK_OEM_3}, {SDLK_LEFTBRACKET, VK_OEM_4},
        {SDLK_BACKSLASH, VK_OEM_5}, {SDLK_RIGHTBRACKET, VK_OEM_6}, {SDLK_APOSTROPHE, VK_OEM_7}};
    for (size_t i = 0; i < SDL_arraysize(keys); ++i) {
        if (keys[i].key == key) return keys[i].code;
    }
    if (key >= SDLK_KP_1 && key <= SDLK_KP_9) return VK_NUMPAD0 + 1 + (key - SDLK_KP_1);
    if (key >= SDLK_F1 && key <= SDLK_F12) return VK_F1 + (key - SDLK_F1);
    if (key >= 'a' && key <= 'z') return key - 'a' + 'A';
    return key >= '0' && key <= '9' ? key : 0;
}

/* The two Enter keys have one code on Windows too, and differ in the scan code. */
void kit_change_key(SDL_Keycode key, bool down, bool repeat)
{
    enum { NUMPAD_ENTER = 0x9C };
    if (down) kit_box_after_input();
    if (key == SDLK_KP_ENTER) kit_key_at(VK_RETURN, NUMPAD_ENTER, down, repeat);
    else kit_key(virtual_key(key), down, repeat);
}

/* A mouse button's name in the test options, or -1. */
int kit_button_named(const char *name)
{
    static const char *const names[] = {"Mouse", "Mouse Right", "Mouse Middle", "Mouse 4", "Mouse 5"};
    for (int i = 0; i < (int)SDL_arraysize(names); ++i) {
        if (!strcmp(name, names[i])) return i;
    }
    return -1;
}
