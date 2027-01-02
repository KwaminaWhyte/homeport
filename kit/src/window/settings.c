/* The player's settings for a program, from Application Support/<program>/kit-settings.txt. Whatever starts the program
 * writes that file; the kit only reads it, at the start and when the player comes back to the window.
 * One setting a line, its parts divided by tabs. Keys have SDL's names, controller parts have SDL's names for them:
 *     screen  full          the window fills the screen
 *     smooth  1             a scaled picture is smooth, not sharp
 *     volume  60            in percent
 *     limit   30            at most so many pictures a second: a whole number from 10 to 1000, else it is as if it were not there
 *     awake   0             the display may go dark while the game is open. SDL keeps it on otherwise
 *     network 0             the game cannot reach other computers. It is read once, at the start: see platform/posix/network.c
 *     rate    1             the pictures a second are shown over the game, or with 2 a panel with more. Command, Shift and F goes
 *                           from nothing to the number, to the panel and back to nothing
 *     key     W      Up     the W key does what the up arrow does
 *     pad     a      Space  a controller's button is a key; sticks and triggers are "leftx-", "leftx+", "righttrigger+" */
#include "kit.h"
#include "rate.h"
#include "settings.h"
#include "window.h"
#include "screen.h"
#include "../platform/posix/host.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

enum { MOST = 64, DEVICES = 8, FROM_PAD = 0x6b69, PRESSED = 16000 };
typedef struct { SDL_Keycode from, to; } KeyChange;
typedef struct { bool axis; int part, side; SDL_Keycode key; bool down; } PadKey;

static struct {
    bool full, smooth, dark, coarse;
    KitRate rate;
    int limit;
    float volume;
    KeyChange keys[MOST];
    PadKey pads[MOST];
    int key_count, pad_count;
} choice = {.volume = 1.0f};
static SDL_AudioDeviceID devices[DEVICES];
static struct timespec read_at;
static bool started, back, fill; /* the player came back to the window; the window has still to change */
static bool swallow;             /* the letter typed by a key that now does something else */

static bool settings_path(char *out, size_t size)
{
    const char *home = getenv("HOME");
    int length = home ? snprintf(out, size, "%s/Library/Application Support/%s/kit-settings.txt", home, kit_program_name) : 0;
    return length > 0 && (size_t)length < size;
}

/* SDL calls the Alt keys Option on a Mac's own keyboard driver, and Alt elsewhere. */
static SDL_Keycode key_named(const char *name)
{
    SDL_Keycode key = SDL_GetKeyFromName(name);
    if (!key && !strcmp(name, "Left Alt")) key = SDLK_LALT;
    if (!key && !strcmp(name, "Right Alt")) key = SDLK_RALT;
    return key;
}

static void read_pad(const char *part, SDL_Keycode key)
{
    char name[32];
    size_t length = strlen(part);
    if (!length || length >= sizeof name || choice.pad_count == MOST) return;
    memcpy(name, part, length + 1);
    int side = name[length - 1] == '+' ? 1 : name[length - 1] == '-' ? -1 : 0;
    if (side) name[length - 1] = 0;
    int number = side ? (int)SDL_GetGamepadAxisFromString(name) : (int)SDL_GetGamepadButtonFromString(name);
    if (number >= 0) choice.pads[choice.pad_count++] = (PadKey){side != 0, number, side, key, false};
}

static int read_limit(const char *text)
{
    char *end;
    const long limit = strtol(text, &end, 10);
    return end != text && !*end && limit >= 10 && limit <= 1000 ? (int)limit : 0;
}

static void read_settings(void)
{
    char path[4096], line[256];
    struct stat info;
    memset(&choice, 0, sizeof choice);
    choice.volume = 1.0f;
    read_at = (struct timespec){0};
    if (!settings_path(path, sizeof path) || stat(path, &info)) return;
    read_at = info.st_mtim;
    FILE *file = fopen(path, "r");
    while (file && fgets(line, sizeof line, file)) {
        char *rest = line, *name = strsep(&rest, "\t\n"), *value = strsep(&rest, "\t\n"), *more = strsep(&rest, "\t\n");
        if (!value) continue;
        SDL_Keycode key = more ? key_named(more) : SDLK_UNKNOWN;
        if (!strcmp(name, "screen")) choice.full = !strcmp(value, "full");
        else if (!strcmp(name, "smooth")) choice.smooth = *value == '1';
        else if (!strcmp(name, "awake")) choice.dark = *value == '0';
        else if (!strcmp(name, "sharp")) choice.coarse = *value == '0';
        else if (!strcmp(name, "rate")) choice.rate = *value == '1' ? KIT_RATE_LABEL : *value == '2' ? KIT_RATE_PANEL : KIT_RATE_OFF;
        else if (!strcmp(name, "volume")) choice.volume = (float)SDL_clamp(SDL_atoi(value), 0, 100) / 100.0f;
        else if (!strcmp(name, "limit")) choice.limit = read_limit(value);
        else if (!strcmp(name, "pad") && key) read_pad(value, key);
        else if (!strcmp(name, "key") && key && key_named(value) && choice.key_count < MOST)
            choice.keys[choice.key_count++] = (KeyChange){key_named(value), key};
    }
    if (file) fclose(file);
}

/* What changes at once, at the start and when the player comes back. */
static void take_up(void)
{
    if (choice.dark == SDL_ScreenSaverEnabled()) return;
    if (choice.dark) SDL_EnableScreenSaver();
    else SDL_DisableScreenSaver();
}

static void press(PadKey *pad, bool down, Uint64 time)
{
    if (pad->down == down) return;
    pad->down = down;
    SDL_Event event = {.key = {.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP, .timestamp = time, .windowID = SDL_GetWindowID(kit_shown()),
                               .which = FROM_PAD, .scancode = SDL_GetScancodeFromKey(pad->key, NULL), .key = pad->key, .down = down}};
    SDL_PushEvent(&event);
}

SDL_Keycode kit_settings_key(SDL_Keycode key)
{
    for (int i = 0; i < choice.key_count; ++i) {
        if (choice.keys[i].from == key) return choice.keys[i].to;
    }
    return key;
}

/* Command, Shift and F. The game never sees the F, not even let go after Command. */
static bool rate_key(const SDL_KeyboardEvent *key)
{
    static bool held;
    if (key->key != SDLK_F || key->which == FROM_PAD) return false;
    if (!key->down) return held && !(held = false);
    if (key->repeat && held) return true;
    held = key->mod & SDL_KMOD_GUI && key->mod & SDL_KMOD_SHIFT && !(key->mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT));
    if (held) kit_rate_show((KitRate)((kit_rate_shown() + 1) % (KIT_RATE_PANEL + 1))), swallow = true;
    return held;
}

/* Every event passes here before the program's window sees it. */
static bool SDLCALL change_event(void *data, SDL_Event *event)
{
    (void)data;
    switch (event->type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        if (event->key.down) swallow = false;
        if (rate_key(&event->key)) return false;
        if (event->key.which == FROM_PAD || event->key.mod & SDL_KMOD_GUI) break; /* Command and a key is the Mac's */
        SDL_Keycode key = kit_settings_key(event->key.key);
        if (key == event->key.key) break;
        event->key.key = key;
        event->key.scancode = SDL_GetScancodeFromKey(key, NULL);
        swallow = event->key.down;
        break;
    case SDL_EVENT_TEXT_INPUT: return !swallow;
    case SDL_EVENT_GAMEPAD_ADDED:
        if (choice.pad_count) SDL_OpenGamepad(event->gdevice.which);
        break;
    case SDL_EVENT_GAMEPAD_REMOVED:
        for (int i = 0; i < choice.pad_count; ++i) press(&choice.pads[i], false, event->common.timestamp);
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
        for (int i = 0; i < choice.pad_count; ++i) {
            if (!choice.pads[i].axis && choice.pads[i].part == event->gbutton.button) press(&choice.pads[i], event->gbutton.down, event->common.timestamp);
        }
        break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        for (int i = 0; i < choice.pad_count; ++i) {
            if (choice.pads[i].axis && choice.pads[i].part == event->gaxis.axis) press(&choice.pads[i], event->gaxis.value * choice.pads[i].side > PRESSED, event->common.timestamp);
        }
        break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED: back = true; break;
    }
    return true;
}

static void open_pads(void)
{
    if (!choice.pad_count || !SDL_InitSubSystem(SDL_INIT_GAMEPAD)) return;
    int count = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    for (int i = 0; ids && i < count; ++i) {
        if (!SDL_GetGamepadFromID(ids[i])) SDL_OpenGamepad(ids[i]);
    }
    SDL_free(ids);
}

void kit_settings_start(void)
{
    read_settings();
    take_up();
    kit_rate_show(choice.rate);
    open_pads();
    started = true;
    fill = choice.full;
    SDL_SetEventFilter(change_event, NULL);
}

void kit_settings_follow(void)
{
    if (!started) return;
    kit_rate_step();
    if (back) {
        char path[4096];
        struct stat info = {0};
        back = false;
        bool there = settings_path(path, sizeof path) && !stat(path, &info), full = choice.full;
        const KitRate rate = choice.rate;
        if (there && (info.st_mtim.tv_sec != read_at.tv_sec || info.st_mtim.tv_nsec != read_at.tv_nsec)) {
            read_settings();
            take_up();
            if (choice.rate != rate) kit_rate_show(choice.rate);
            open_pads();
            for (int i = 0; i < DEVICES; ++i) {
                if (devices[i]) SDL_SetAudioDeviceGain(devices[i], choice.volume);
            }
            if (choice.full != full) fill = true;
        }
    }
    if (!fill || !kit_shown() || SDL_GetWindowFlags(kit_shown()) & SDL_WINDOW_HIDDEN) return;
    fill = false; /* once: the player may leave the full screen again */
    SDL_SetWindowFullscreen(kit_shown(), choice.full);
}

void kit_settings_sound(SDL_AudioDeviceID device)
{
    if (!device) return;
    SDL_SetAudioDeviceGain(device, choice.volume);
    for (int i = 0; i < DEVICES; ++i) {
        if (devices[i] && devices[i] != device) continue;
        devices[i] = device;
        return;
    }
}

bool kit_settings_sharp(void) { return !choice.coarse; }
int kit_settings_limit(void) { return choice.limit; }

SDL_ScaleMode kit_settings_scale(SDL_ScaleMode usual)
{
    return choice.smooth ? SDL_SCALEMODE_LINEAR : usual == SDL_SCALEMODE_NEAREST && kit_settings_fitted() ? SDL_SCALEMODE_PIXELART : usual;
}

bool kit_settings_fitted(void)
{
    const Window *window = kit_main_window();
    return kit_shown() && !kit_display_is_open() && !(SDL_GetWindowFlags(kit_shown()) & SDL_WINDOW_RESIZABLE) &&
           (choice.full || (window && kit_covers_screen(window->style, width_of(window), height_of(window))));
}

SDL_FRect kit_settings_area(int width, int height, bool pixels)
{
    int across = width, down = height;
    if (pixels) SDL_GetWindowSizeInPixels(kit_shown(), &across, &down);
    else SDL_GetWindowSize(kit_shown(), &across, &down);
    float scale = SDL_min((float)across / (float)width, (float)down / (float)height);
    SDL_FRect area = {0, 0, (float)width * scale, (float)height * scale};
    area.x = ((float)across - area.w) / 2, area.y = ((float)down - area.h) / 2;
    return area;
}
