/* A program is told how large the display really is, and a window without a border that covers it keeps that size, however much room
 * the Mac leaves for it. */
#include <windows.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#include "../../kit/src/window/screen.h"
#include "../../kit/src/window/settings.h"
#include "../../kit/src/window/window.h"

const char kit_program_name[] = "desktop_size_test";

static int failures;
#define CHECK(condition) do { if (!(condition)) fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition), ++failures; } while (0)

enum { WIDE = 1512, HIGH = 945 };

static bool inside(HWND hwnd, int width, int height)
{
    RECT all;
    if (GetClientRect(hwnd, &all) && all.right == width && all.bottom == height) return true;
    return fprintf(stderr, "it is %d x %d\n", (int)all.right, (int)all.bottom), false;
}

static bool screen_is(int width, int height)
{
    DEVMODEA mode = {.dmSize = sizeof mode};
    MONITORINFO monitor = {.cbSize = sizeof monitor};
    HDC dc = GetDC(NULL);
    return GetSystemMetrics(SM_CXSCREEN) == width && GetSystemMetrics(SM_CYSCREEN) == height && GetDeviceCaps(dc, HORZRES) == width &&
           GetDeviceCaps(dc, VERTRES) == height && GetMonitorInfoA(MonitorFromWindow(NULL, MONITOR_DEFAULTTOPRIMARY), &monitor) &&
           monitor.rcMonitor.right == width && monitor.rcMonitor.bottom == height &&
           EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &mode) && mode.dmPelsWidth == (DWORD)width && mode.dmPelsHeight == (DWORD)height;
}

static bool says(const char *manifest) { return kit_screen_says_sharp(manifest, strlen(manifest)); }

static void manifests(void)
{
    /* Unity's, and that of a game of 2012 with a name space in front */
    CHECK(says("<asmv3:windowsSettings>\n<dpiAware xmlns=\"http://schemas.microsoft.com/SMI/2005/WindowsSettings\">True/PM</dpiAware>\n"
               "<dpiAwareness xmlns=\"http://schemas.microsoft.com/SMI/2016/WindowsSettings\">PerMonitorV2</dpiAwareness>"));
    CHECK(says("<ms_windowsSettings:dpiAware xmlns:ms_windowsSettings=\"http://a\" xmlns=\"http://a\">true</ms_windowsSettings:dpiAware>"));
    CHECK(says("<dpiAwareness>PerMonitorV3, system</dpiAwareness><dpiAware>false</dpiAware>") && says("<dpiAware>\r\n  true\r\n</dpiAware>"));
    CHECK(!says("<dpiAwareness>unaware</dpiAwareness><dpiAware>true</dpiAware>") && says("<dpiAwareness>later</dpiAwareness><dpiAware>true</dpiAware>"));
    CHECK(!says("<dpiAware>false</dpiAware>") && !says("") && !says("<dpiAware") && !says("<dpiAware>") && !says("<assembly>dpiAware true</assembly>"));
}

int main(void)
{
    manifests();
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    CHECK(SDL_Init(SDL_INIT_VIDEO));
    kit_screen_look();
    CHECK(screen_is(1280, 800)); /* of every hidden run that asks for nothing else */
    CHECK(!kit_test_option("--screen", "1512") && !kit_test_option("--screen", "1512x945@") && !kit_test_option("--screen", "10x10") && !kit_test_option("--screen", "1512x945@2x"));
    CHECK(kit_test_option("--screen", "1512x945@2") == 2);
    kit_screen_look();
    CHECK(screen_is(WIDE, HIGH));
    SDL_Point dots = kit_screen_size(true);
    CHECK(dots.x == WIDE * 2 && dots.y == HIGH * 2);

    WNDCLASSA info = {.lpfnWndProc = DefWindowProcA, .lpszClassName = "plain"};
    RegisterClassA(&info);
    HWND hwnd = CreateWindowExA(0, "plain", "Game", WS_POPUP | WS_VISIBLE, 0, 0, 300, 200, NULL, NULL, NULL, NULL);
    CHECK(inside(hwnd, 300, 200) && !kit_settings_fitted());
    CHECK(SetWindowPos(hwnd, NULL, 0, 0, WIDE, HIGH, SWP_NOZORDER) && inside(hwnd, WIDE, HIGH) && kit_settings_fitted());

    /* The Mac gives it less room: the program's size stays, and the mouse is where the program drew. */
    SDL_SetWindowSize(kit_shown(), WIDE / 2, HIGH / 2);
    MSG message;
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&message);
    CHECK(inside(hwnd, WIDE, HIGH));
    POINT middle = kit_display_point(WIDE / 4.0f, HIGH / 4.0f);
    CHECK(abs((int)middle.x - WIDE / 2) < 3 && abs((int)middle.y - HIGH / 2) < 3);

    /* A mode of the program's own, and back */
    DEVMODEA mode = {.dmSize = sizeof mode, .dmFields = DM_PELSWIDTH | DM_PELSHEIGHT, .dmPelsWidth = 640, .dmPelsHeight = 480};
    CHECK(ChangeDisplaySettingsA(&mode, CDS_FULLSCREEN) == DISP_CHANGE_SUCCESSFUL && screen_is(640, 480));
    CHECK(ChangeDisplaySettingsA(NULL, 0) == DISP_CHANGE_SUCCESSFUL && screen_is(WIDE, HIGH) && inside(hwnd, WIDE, HIGH));

    /* A maximized one without a border covers the screen; one with a title gives way to its frame. */
    CHECK(SetWindowPos(hwnd, NULL, 0, 0, 400, 300, SWP_NOZORDER) && inside(hwnd, 400, 300) && !kit_settings_fitted());
    ShowWindow(hwnd, SW_SHOWMAXIMIZED);
    CHECK(inside(hwnd, WIDE, HIGH));
    DestroyWindow(hwnd);
    hwnd = CreateWindowExA(0, "plain", "Tool", WS_OVERLAPPED | WS_CAPTION | WS_VISIBLE, 0, 0, WIDE + 100, HIGH + 100, NULL, NULL, NULL, NULL);
    RECT all;
    CHECK(GetClientRect(hwnd, &all) && all.right < WIDE && all.bottom < HIGH && !kit_settings_fitted());
    DestroyWindow(hwnd);

    /* A program that knows about sharp displays counts every pixel, and its window still fits the Mac's. */
    kit_screen_sharp();
    CHECK(screen_is(WIDE * 2, HIGH * 2));
    hwnd = CreateWindowExA(0, "plain", "Sharp", WS_POPUP | WS_VISIBLE, 0, 0, WIDE * 2, HIGH * 2, NULL, NULL, NULL, NULL);
    int across = 0, down = 0;
    CHECK(inside(hwnd, WIDE * 2, HIGH * 2) && kit_settings_fitted() && SDL_GetWindowSize(kit_shown(), &across, &down) && across == WIDE && down == HIGH);
    middle = kit_display_point(WIDE / 2.0f, HIGH / 2.0f);
    CHECK(abs((int)middle.x - WIDE) < 3 && abs((int)middle.y - HIGH) < 3);
    DestroyWindow(hwnd);
    return failures != 0;
}
