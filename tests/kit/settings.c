/* The player's settings: keys and controller buttons that press other keys, the volume, and a fixed window that fills the
 * screen while the program goes on seeing its own size. They are read again when the player comes back to the window. */
#include <windows.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "../../kit/src/window/kit.h"
#include "../../kit/src/window/rate.h"
#include "../../kit/src/window/screen.h"
#include "../../kit/src/window/settings.h"
#include "../../kit/src/window/window.h"

const char kit_program_name[] = "settings_test";

#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static WPARAM keys[32];
static int key_count, letters, sizes, click_x, click_y;

static LRESULT CALLBACK procedure(HWND hwnd, UINT message, WPARAM w, LPARAM l)
{
    if (message == WM_KEYDOWN && key_count < 32) keys[key_count++] = w;
    if (message == WM_CHAR) ++letters;
    if (message == WM_SIZE) ++sizes;
    if (message == WM_LBUTTONDOWN) click_x = LOWORD(l), click_y = HIWORD(l);
    return DefWindowProcA(hwnd, message, w, l);
}

static bool put(const char *text)
{
    char path[4096];
    snprintf(path, sizeof path, "%s/Library/Application Support/settings_test", getenv("HOME"));
    mkdir(path, 0755);
    strcat(path, "/kit-settings.txt");
    SDL_RemovePath(path);
    return !text || SDL_SaveFile(path, text, strlen(text));
}

static void pump(void)
{
    MSG message;
    for (int i = 0; i < 5; ++i) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) TranslateMessage(&message), DispatchMessageA(&message);
        SDL_Delay(5);
    }
}

static void press(SDL_Keycode key, SDL_Keymod mod, const char *text)
{
    SDL_Event event = {.key = {.type = SDL_EVENT_KEY_DOWN, .windowID = SDL_GetWindowID(kit_shown()), .key = key, .mod = mod, .down = true}};
    SDL_PushEvent(&event);
    if (text) {
        SDL_Event typed = {.text = {.type = SDL_EVENT_TEXT_INPUT, .windowID = SDL_GetWindowID(kit_shown()), .text = text}};
        SDL_PushEvent(&typed);
    }
    event.key.type = SDL_EVENT_KEY_UP, event.key.down = false;
    SDL_PushEvent(&event);
    pump();
}

int main(void)
{
    CHECK(put("screen\tfull\nsmooth\t1\nvolume\t40\nkey\tW\tUp\nkey\t=\tSpace\nkey\tNonsense\tUp\npad\ta\tReturn\npad\tleftx-\tLeft\npad\tnothing\tUp\nawake\t0\nrate\t1\nunknown\tline\n\n"));
    CHECK(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO));
    kit_settings_start();
    WNDCLASSA class = {.lpfnWndProc = procedure, .lpszClassName = "settings", .hInstance = GetModuleHandleA(NULL)};
    RegisterClassA(&class);
    HWND hwnd = CreateWindowExA(0, "settings", "Settings", WS_POPUP | WS_VISIBLE, 0, 0, 320, 200, NULL, NULL, class.hInstance, NULL);
    CHECK(hwnd);
    pump();

    /* Keys, by name; the letter the key would have typed does not follow it. Command and a key stays the Mac's. */
    key_count = letters = 0;
    press(SDLK_W, 0, "w");
    CHECK(key_count == 1 && keys[0] == VK_UP && !letters && !(GetKeyState(VK_UP) & 0x8000));
    press(SDLK_EQUALS, 0, NULL), press(SDLK_E, 0, "e"), press(SDLK_W, SDL_KMOD_LGUI, NULL);
    CHECK(key_count == 4 && keys[1] == VK_SPACE && keys[2] == 'E' && keys[3] == 'W' && letters);

    /* Command, Shift and F go from the pictures a second to the panel, to nothing and round again, and the program sees no F. A plain F is its own. */
    key_count = letters = 0;
    CHECK(kit_rate_shown() == KIT_RATE_LABEL);
    press(SDLK_F, SDL_KMOD_LGUI | SDL_KMOD_LSHIFT, NULL);
    CHECK(kit_rate_shown() == KIT_RATE_PANEL && !key_count && !(GetKeyState('F') & 0x8000));
    press(SDLK_F, SDL_KMOD_LGUI | SDL_KMOD_LSHIFT, NULL);
    CHECK(kit_rate_shown() == KIT_RATE_OFF && !key_count);
    press(SDLK_F, SDL_KMOD_RGUI | SDL_KMOD_RSHIFT, "f");
    CHECK(kit_rate_shown() == KIT_RATE_LABEL && !key_count && !letters);
    press(SDLK_F, 0, "f"), press(SDLK_F, SDL_KMOD_LSHIFT, "F"), press(SDLK_F, SDL_KMOD_LGUI, NULL), press(SDLK_F, SDL_KMOD_LGUI | SDL_KMOD_LSHIFT | SDL_KMOD_LCTRL, NULL);
    CHECK(kit_rate_shown() == KIT_RATE_LABEL && key_count == 4 && keys[0] == 'F' && letters >= 2);

    /* SDL keeps the display on. The player can leave that to the Mac. */
    CHECK(SDL_ScreenSaverEnabled());

    /* A controller's button and stick. */
    key_count = 0;
    kit_test_pad("in"), pump();
    kit_test_pad("a=1"), pump(), kit_test_pad("a=0"), pump();
    kit_test_pad("leftx=-9000"), pump();
    CHECK(key_count == 1 && keys[0] == VK_RETURN);
    kit_test_pad("leftx=-30000"), pump();
    CHECK(key_count == 2 && keys[1] == VK_LEFT && GetKeyState(VK_LEFT) & 0x8000);
    kit_test_pad("out"), pump();
    CHECK(!(GetKeyState(VK_LEFT) & 0x8000)); /* one that goes away lets go */

    /* The window fills the screen, and the program still has 320 by 200 with the mouse in the right place. */
    CHECK(kit_settings_fitted() && kit_settings_scale(SDL_SCALEMODE_NEAREST) == SDL_SCALEMODE_LINEAR);
    CHECK(SDL_GetWindowFlags(kit_shown()) & SDL_WINDOW_FULLSCREEN);
    int across = 0, down = 0;
    RECT client;
    SDL_GetWindowSize(kit_shown(), &across, &down);
    CHECK(GetClientRect(hwnd, &client) && client.right == 320 && client.bottom == 200 && across > 320);
    SDL_FRect area = kit_settings_area(320, 200, false);
    CHECK(area.w > 320 && area.w / area.h > 1.59f && area.w / area.h < 1.61f && (area.x < 1 || area.y < 1));
    POINT middle = kit_display_point(area.x + area.w / 2, area.y + area.h / 2), outside = kit_display_point(-50, (float)down + 50);
    CHECK(middle.x == 160 && middle.y == 100 && outside.x == 0 && outside.y == 199);

    /* Direct3D's picture and OpenGL's, which SDL does not draw, keep the shape too, in the middle between two black bars. */
    uint32_t wide, high;
    int32_t part[4];
    CHECK(kit_picture_area(&wide, &high, part));
    int shown_across = part[2] - part[0], shown_down = part[3] - part[1];
    CHECK(abs(shown_across * 200 - shown_down * 320) <= 320 && (shown_across == (int)wide || shown_down == (int)high));
    CHECK(abs(part[0] - ((int)wide - part[2])) <= 1 && abs(part[1] - ((int)high - part[3])) <= 1);
    kit_give_up_drawing(hwnd);
    CHECK(!SDL_GetRenderer(kit_shown()) && kit_picture_area(&wide, &high, part) && part[2] - part[0] == shown_across && part[3] - part[1] == shown_down);

    /* A program that sets a display mode has the shape of that mode. */
    kit_display_open(hwnd, 640, 480, NULL);
    CHECK(kit_picture_area(&wide, &high, part) && abs((part[2] - part[0]) * 3 - (part[3] - part[1]) * 4) <= 4);
    kit_display_close();

    /* A program is told of the screen below a notch, in window units and in real pixels. */
    SDL_DisplayMode panel = {.w = 1512, .h = 982, .pixel_density = 2};
    SDL_Point below = kit_screen_below(&panel, 32, false), pixels = kit_screen_below(&panel, 32, true), all = kit_screen_below(&panel, 0, false);
    CHECK(below.x == 1512 && below.y == 950 && pixels.x == 3024 && pixels.y == 1900 && all.y == 982);
    DEVMODEA told = {.dmSize = sizeof told};
    const SDL_Point screen = kit_screen_size(false);
    CHECK(EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &told) && told.dmPelsWidth == (DWORD)screen.x && told.dmPelsHeight == (DWORD)screen.y);
    CHECK(screen.x > 0 && GetSystemMetrics(SM_CXSCREEN) == screen.x && GetSystemMetrics(SM_CYSCREEN) == screen.y); /* every way to ask gives the same */

    SDL_AudioDeviceID device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, NULL);
    CHECK(device);
    kit_settings_sound(device);
    CHECK(SDL_fabsf(SDL_GetAudioDeviceGain(device) - 0.4f) < 0.001f);

    /* Changed while the player was away. */
    SDL_Delay(20);
    CHECK(put("volume\t250\nkey\tW\tDown\n"));
    SDL_Event back = {.window = {.type = SDL_EVENT_WINDOW_FOCUS_GAINED, .windowID = SDL_GetWindowID(kit_shown())}};
    SDL_PushEvent(&back);
    pump();
    key_count = 0;
    press(SDLK_W, 0, NULL);
    CHECK(key_count == 1 && keys[0] == VK_DOWN && SDL_GetAudioDeviceGain(device) == 1.0f && !kit_settings_fitted());
    CHECK(!(SDL_GetWindowFlags(kit_shown()) & SDL_WINDOW_FULLSCREEN) && GetClientRect(hwnd, &client) && client.right == 320);
    CHECK(!SDL_ScreenSaverEnabled() && !kit_rate_shown()); /* both lines are gone from the file */
    CHECK(put("rate\t2\n"));
    SDL_PushEvent(&back);
    pump();
    CHECK(kit_rate_shown() == KIT_RATE_PANEL);
    put(NULL);
    SDL_Quit();
    return 0;
}
