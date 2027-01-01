/* ChangeDisplaySettings: a program's own screen inside the Mac's window, as DirectDraw and Direct3D open one. The Mac's display
 * keeps its mode. Any depth that Windows knows can be asked for; the pictures always have 32 bits. */
#include "window.h"

DWORD kit_display_depth;

static LONG changed(DWORD depth)
{
    LPARAM size = MAKELPARAM(GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    kit_display_depth = depth;
    for (int i = 0; i < WINDOWS; ++i) {
        if (kit_windows[i].used && !is_child(&kit_windows[i])) PostMessageA(handle_of(&kit_windows[i]), WM_DISPLAYCHANGE, depth ? depth : 32, size);
    }
    return DISP_CHANGE_SUCCESSFUL;
}

LONG WINAPI ChangeDisplaySettingsA(LPDEVMODEA mode, DWORD flags)
{
    if (!mode || (mode->dmSize && !mode->dmFields)) { /* back to the usual one */
        if (flags & CDS_TEST || !kit_display_is_open()) return DISP_CHANGE_SUCCESSFUL;
        return kit_display_close(), changed(0);
    }
    if (mode->dmSize < offsetof(DEVMODEA, dmDisplayFlags) || !(mode->dmFields & (DM_PELSWIDTH | DM_PELSHEIGHT | DM_BITSPERPEL))) return DISP_CHANGE_FAILED;
    DEVMODEA now = {.dmSize = sizeof now}, largest = {.dmSize = sizeof largest};
    if (!EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &now) || !EnumDisplaySettingsA(NULL, ENUM_REGISTRY_SETTINGS, &largest)) return DISP_CHANGE_FAILED;
    DWORD width = mode->dmFields & DM_PELSWIDTH ? mode->dmPelsWidth : now.dmPelsWidth, height = mode->dmFields & DM_PELSHEIGHT ? mode->dmPelsHeight : now.dmPelsHeight;
    DWORD bits = mode->dmFields & DM_BITSPERPEL ? mode->dmBitsPerPel : now.dmBitsPerPel;
    /* A game may still ask for the whole panel of a Mac with a notch, as it did before it was told of the part that shows. */
    const SDL_DisplayMode *whole = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
    DWORD highest = whole ? max(largest.dmPelsHeight, (DWORD)((float)whole->h * (float)largest.dmPelsWidth / (float)max(whole->w, 1) + 0.5f)) : largest.dmPelsHeight;
    if (width < 320 || height < 200 || width > largest.dmPelsWidth || height > highest || (bits != 8 && bits != 16 && bits != 24 && bits != 32)) return DISP_CHANGE_BADMODE;
    if (flags & CDS_TEST) return DISP_CHANGE_SUCCESSFUL;
    if (width == largest.dmPelsWidth && height == largest.dmPelsHeight && !kit_display_is_open()) return DISP_CHANGE_SUCCESSFUL;
    if (kit_display_is_open() && width == now.dmPelsWidth && height == now.dmPelsHeight && bits == now.dmBitsPerPel) return DISP_CHANGE_SUCCESSFUL;
    kit_display_open(kit_first_window(), (int)width, (int)height, kit_display_windows);
    return changed(bits);
}

void kit_take_over(HWND hwnd)
{
    Window *window = window_of(hwnd);
    const Window *main = kit_main_window();
    if (!window || !window->visible || is_child(window) || !main || main->visible) return;
    kit_menu_attach(NULL);
    kit_show_as_main(window);
}
