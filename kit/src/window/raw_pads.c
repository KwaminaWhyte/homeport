/* Controllers in the list of raw input devices, and the news that one has come or gone. Programs that read XInput look here first:
 * a device with IG_ in its name is one that XInput has, says Microsoft, and Unity asks XInput only when it finds one. */
#include "raw_input.h"

#include "window.h"

#include <stdio.h>

enum { FIRST_PAD = 0x2011, STEP = 2, PLACES = 4, GENERIC_PAGE = 1, GAMEPAD_USAGE = 5 };

static HANDLE handle_at(int place) { return (HANDLE)(uintptr_t)(FIRST_PAD + STEP * place); }
static int place_at(HANDLE device)
{
    const uintptr_t number = (uintptr_t)device;
    return number >= FIRST_PAD && number < FIRST_PAD + STEP * PLACES && !((number - FIRST_PAD) % STEP) ? (int)(number - FIRST_PAD) / STEP : -1;
}

UINT kit_raw_pads(RAWINPUTDEVICELIST *out)
{
    UINT count = 0;
    WORD ids[3];
    for (int i = 0; i < PLACES; ++i) if (kit_xinput_ids((DWORD)i, ids)) out[count++] = (RAWINPUTDEVICELIST){handle_at(i), RIM_TYPEHID};
    return count;
}

bool kit_raw_pad(HANDLE device, char *name, size_t size, RID_DEVICE_INFO *info)
{
    const int place = place_at(device);
    WORD ids[3];
    if (place < 0 || !kit_xinput_ids((DWORD)place, ids)) return false;
    snprintf(name, size, "\\\\?\\HID#VID_%04X&PID_%04X&IG_%02X#1&0&%d&0000#{4d1e55b2-f16f-11cf-88cb-001111000030}", ids[0], ids[1], place, place);
    *info = (RID_DEVICE_INFO){.cbSize = sizeof *info, .dwType = RIM_TYPEHID};
    info->hid = (RID_DEVICE_INFO_HID){.dwVendorId = ids[0], .dwProductId = ids[1], .dwVersionNumber = ids[2], .usUsagePage = GENERIC_PAGE, .usUsage = GAMEPAD_USAGE};
    return true;
}

/* Every window hears that the devices are others now, and the one that asked with RIDEV_DEVNOTIFY hears which. */
void kit_raw_pads_changed(void)
{
    static bool here[PLACES];
    bool any = false;
    WORD ids[3];
    for (int i = 0; i < PLACES; ++i) {
        const bool now = kit_xinput_ids((DWORD)i, ids);
        if (now == here[i]) continue;
        here[i] = now, any = true;
        const HWND asked = kit_raw_told_of(GENERIC_PAGE, GAMEPAD_USAGE);
        if (asked) PostMessageA(asked, WM_INPUT_DEVICE_CHANGE, now ? GIDC_ARRIVAL : GIDC_REMOVAL, (LPARAM)handle_at(i));
    }
    for (int i = 0; any && i < WINDOWS; ++i) {
        if (kit_windows[i].used && !is_child(&kit_windows[i])) PostMessageA(handle_of(&kit_windows[i]), WM_DEVICECHANGE, DBT_DEVNODES_CHANGED, 0);
    }
}
