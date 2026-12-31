/* The monitor, its display modes, input a program makes itself, and opening documents in other programs.
 * The window is the program's whole screen, so there is always one monitor. */
#include "window.h"
#include "screen.h"

#include "../platform/posix/network.h"
#include "../platform/posix/processes.h"

#include <shellapi.h>
#include <stdio.h>
#include <string.h>

/* platform/posix/paths.c */
bool rr95_native_path(const char *path, char *out, size_t size);

static const HMONITOR MONITOR = (HMONITOR)(uintptr_t)1;
static const char DEVICE[] = "\\\\.\\DISPLAY1";

static RECT screen(void) { return (RECT){0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)}; }

HMONITOR WINAPI MonitorFromRect(const RECT *rect, DWORD flags)
{
    RECT all = screen(), common;
    return flags != MONITOR_DEFAULTTONULL || (rect && IntersectRect(&common, rect, &all)) ? MONITOR : NULL;
}

HMONITOR WINAPI MonitorFromPoint(POINT point, DWORD flags)
{
    RECT rect = {point.x, point.y, point.x + 1, point.y + 1};
    return MonitorFromRect(&rect, flags);
}

HMONITOR WINAPI MonitorFromWindow(HWND hwnd, DWORD flags) { return window_of(hwnd) || flags != MONITOR_DEFAULTTONULL ? MONITOR : NULL; }

BOOL WINAPI GetMonitorInfoA(HMONITOR monitor, LPMONITORINFO info)
{
    if (monitor != MONITOR || !info || (info->cbSize != sizeof(MONITORINFO) && info->cbSize != sizeof(MONITORINFOEXA))) return FALSE;
    info->rcMonitor = info->rcWork = screen();
    info->dwFlags = MONITORINFOF_PRIMARY;
    if (info->cbSize == sizeof(MONITORINFOEXA)) strcpy(((MONITORINFOEXA *)info)->szDevice, DEVICE);
    return TRUE;
}

BOOL WINAPI EnumDisplayMonitors(HDC dc, const RECT *clip, MONITORENUMPROC callback, LPARAM context)
{
    RECT all = screen(), common = all;
    if (!callback) return FALSE;
    if (clip && !IntersectRect(&common, clip, &all)) return TRUE;
    return callback(MONITOR, dc, &common, context);
}

/* The screen by its driver's or its own name. Its pixels cannot be read: what is drawn there is not seen. There are no printers. */
HDC WINAPI CreateDCA(LPCSTR driver, LPCSTR device, LPCSTR port, const void *mode)
{
    (void)port, (void)mode;
    const char *name = driver ? driver : device;
    if (name && (!SDL_strcasecmp(name, "DISPLAY") || !SDL_strcasecmp(name, DEVICE))) return CreateCompatibleDC(NULL);
    SetLastError(ERROR_INVALID_PARAMETER);
    return NULL;
}

BOOL WINAPI EnumDisplayDevicesA(LPCSTR device, DWORD index, LPDISPLAY_DEVICEA display, DWORD flags)
{
    (void)flags;
    if (index || !display || display->cb < sizeof *display) return FALSE;
    DWORD size = display->cb;
    const char *name = SDL_GetDisplayName(SDL_GetPrimaryDisplay());
    *display = (DISPLAY_DEVICEA){.cb = size, .StateFlags = DISPLAY_DEVICE_ATTACHED_TO_DESKTOP | (device ? 0 : DISPLAY_DEVICE_PRIMARY_DEVICE)};
    SDL_snprintf(display->DeviceName, sizeof display->DeviceName, device ? "%s\\Monitor0" : "%s", DEVICE);
    SDL_strlcpy(display->DeviceString, name ? name : "Display", sizeof display->DeviceString);
    return TRUE;
}

/* The sizes games of the time asked for, as far as they fit, then the screen's own. */
BOOL WINAPI EnumDisplaySettingsA(LPCSTR device, DWORD mode, LPDEVMODEA settings)
{
    static const SIZE sizes[] = {{640, 480}, {800, 600}, {1024, 768}, {1152, 864}, {1280, 720}, {1280, 800}, {1280, 960}, {1280, 1024},
                                 {1366, 768}, {1440, 900}, {1600, 900}, {1600, 1200}, {1680, 1050}, {1920, 1080}, {1920, 1200}, {2560, 1440}};
    if (!settings || (device && SDL_strcasecmp(device, DEVICE))) return FALSE;
    SDL_Point own = kit_screen_size(false);
    SIZE largest = own.x ? (SIZE){own.x, own.y} : (SIZE){1920, 1080}, found = largest;
    if (mode < ENUM_REGISTRY_SETTINGS) {
        DWORD count = 0;
        bool listed = false;
        for (size_t i = 0; i < SDL_arraysize(sizes) && !listed; ++i) {
            if (sizes[i].cx > largest.cx || sizes[i].cy > largest.cy || (sizes[i].cx == largest.cx && sizes[i].cy == largest.cy)) continue;
            if (count++ == mode) found = sizes[i], listed = true;
        }
        if (!listed && count != mode) return FALSE;
    } else if (mode == ENUM_CURRENT_SETTINGS && kit_display_is_open()) found = (SIZE){GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    DWORD depth = mode == ENUM_CURRENT_SETTINGS && kit_display_is_open() && kit_display_depth ? kit_display_depth : 32;
    WORD size = settings->dmSize, extra = settings->dmDriverExtra;
    *settings = (DEVMODEA){.dmSize = size ? size : sizeof *settings, .dmDriverExtra = extra, .dmBitsPerPel = depth, .dmPelsWidth = (DWORD)found.cx,
                           .dmPelsHeight = (DWORD)found.cy, .dmDisplayFrequency = 60,
                           .dmFields = DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYFREQUENCY | DM_DISPLAYFLAGS | DM_POSITION};
    SDL_strlcpy((char *)settings->dmDeviceName, DEVICE, sizeof settings->dmDeviceName);
    return TRUE;
}

LONG WINAPI ChangeDisplaySettingsExA(LPCSTR device, LPDEVMODEA settings, HWND hwnd, DWORD flags, LPVOID parameter)
{
    (void)hwnd, (void)parameter;
    return device && SDL_strcasecmp(device, DEVICE) ? DISP_CHANGE_BADPARAM : ChangeDisplaySettingsA(settings, flags);
}

UINT WINAPI SendInput(UINT count, LPINPUT inputs, int size)
{
    enum { KEY_UP = 2, SCAN_CODE = 8, UNICODE_KEY = 4 };
    if (!inputs || size != sizeof *inputs) return SetLastError(ERROR_INVALID_PARAMETER), 0;
    for (UINT i = 0; i < count; ++i) {
        const MOUSEINPUT *mouse = &inputs[i].mi;
        if (inputs[i].type == INPUT_KEYBOARD) {
            const KEYBDINPUT *key = &inputs[i].ki;
            if (!(key->dwFlags & (SCAN_CODE | UNICODE_KEY))) kit_key(key->wVk, !(key->dwFlags & KEY_UP), false);
            continue;
        }
        if (inputs[i].type != INPUT_MOUSE) continue;
        if (mouse->dwFlags & MOUSEEVENTF_MOVE) {
            POINT at;
            GetCursorPos(&at);
            /* Absolute places count 65536 across the screen. */
            if (mouse->dwFlags & MOUSEEVENTF_ABSOLUTE) at = (POINT){MulDiv(mouse->dx, screen().right, 65536), MulDiv(mouse->dy, screen().bottom, 65536)};
            else at.x += mouse->dx, at.y += mouse->dy;
            kit_mouse_move(at);
        }
        for (UINT button = 0; button < 3; ++button) {
            if (mouse->dwFlags & (MOUSEEVENTF_LEFTDOWN << (2 * button))) kit_mouse_button(button, true);
            if (mouse->dwFlags & (MOUSEEVENTF_LEFTUP << (2 * button))) kit_mouse_button(button, false);
        }
        if (mouse->dwFlags & MOUSEEVENTF_WHEEL) kit_mouse_wheel((int)mouse->mouseData / 120);
    }
    return count;
}

/* The window's owner is asked; the answer is the box on top of it, or itself. */
HWND WINAPI GetLastActivePopup(HWND hwnd)
{
    for (int i = WINDOWS - 1; i >= 0; --i) {
        const Window *window = &kit_windows[i];
        if (window->used && window->visible && !is_child(window) && window->parent == hwnd) return handle_of(window);
    }
    return hwnd;
}

/* A program of Windows. The Mac must not be asked: it may have something that takes such a file. */
static bool is_program(const char *file)
{
    static const char *const kinds[] = {".exe", ".com", ".bat", ".cmd", ".msi", ".pif", ".scr", ".lnk"};
    const char *dot = strrchr(file, '.');
    if (!dot || strstr(file, "://")) return false;
    for (size_t i = 0; i < sizeof kinds / sizeof *kinds; ++i) if (!SDL_strcasecmp(dot, kinds[i])) return true;
    return false;
}

static int shell_error(void)
{
    enum { NOT_FOUND = 2, NOT_ALLOWED = 5, NO_ROOM = 8 };
    DWORD error = GetLastError();
    return error == ERROR_FILE_NOT_FOUND || error == ERROR_DIRECTORY ? NOT_FOUND : error == ERROR_NO_SYSTEM_RESOURCES ? NO_ROOM : NOT_ALLOWED;
}

int kit_shell_execute(const char *verb, const char *file, const char *parameters, const char *directory, HANDLE *process)
{
    enum { FAILED_NOT_FOUND = 2, WORKED = 42 };
    char native[4096];
    bool plain = !verb || !*verb || !SDL_strcasecmp(verb, "open"), program = file && is_program(file);
    if (!file || (!plain && !(program && !SDL_strcasecmp(verb, "runas")))) return FAILED_NOT_FOUND; /* there are no rights to ask for */
    if (program) return kit_shell_start(file, parameters, directory, process) ? WORKED : shell_error();
    if (kit_scripted()) return fprintf(stderr, "would open: %s\n", file), WORKED;
    if (kit_network_off()) return kit_tell("not opened, because the game plays without the network: %s\n", file), FAILED_NOT_FOUND;
    if (strstr(file, "://")) SDL_strlcpy(native, file, sizeof native);
    else {
        char path[4000];
        if (!rr95_native_path(file, path, sizeof path)) return FAILED_NOT_FOUND;
        SDL_snprintf(native, sizeof native, "file://%s", path);
    }
    return SDL_OpenURL(native) ? WORKED : FAILED_NOT_FOUND;
}

HINSTANCE WINAPI ShellExecuteA(HWND hwnd, LPCSTR verb, LPCSTR file, LPCSTR parameters, LPCSTR directory, int show)
{
    (void)hwnd, (void)show;
    return (HINSTANCE)(uintptr_t)kit_shell_execute(verb, file, parameters, directory, NULL);
}

UINT WINAPI DragQueryFileA(HDROP drop, UINT file, LPSTR name, UINT size)
{
    (void)drop, (void)file;
    if (name && size) *name = 0;
    return 0;
}
void WINAPI DragFinish(HDROP drop) { (void)drop; }
void WINAPI DragAcceptFiles(HWND hwnd, BOOL accept) { (void)hwnd, (void)accept; }
