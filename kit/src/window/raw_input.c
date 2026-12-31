/* Raw input, from Microsoft's documentation: a program registers for the mouse or the keyboard, gets a WM_INPUT for each
 * change, and reads what happened with GetRawInputData or, many at a time, GetRawInputBuffer. There is one mouse and one
 * keyboard. Controllers are in the list of devices (raw_pads.c) but send nothing here: a program reads them with XInput. */
#include "raw_input.h"

#include "window.h"

#include <string.h>

enum { GENERIC_PAGE = 1, MOUSE_USAGE = 2, KEYBOARD_USAGE = 6, REGISTRATIONS = 32 };
enum { PACKETS = 16384 }; /* more than a message queue holds, so that one that was taken stays good for long */
enum { FIRST_HANDLE = 0x10000, LAST_NUMBER = 0x3fffffff }; /* handles fit in 31 bits, for converted programs */
#define NOT_DONE ((UINT)-1)
#define MOUSE_DEVICE ((HANDLE)(uintptr_t)0x2001) /* below 64 KB, so converted programs see the same numbers */
#define KEYBOARD_DEVICE ((HANDLE)(uintptr_t)0x2003)

typedef struct Packet {
    HWND hwnd;
    LPARAM handle;
    RAWINPUT input;
} Packet;

static RAWINPUTDEVICE registered[REGISTRATIONS];
static UINT registered_count;
static Packet packets[PACKETS];
static uint32_t made;
static Packet *moving; /* the newest one, while it is nothing but movement that still waits in the queue */

static UINT fail(DWORD error) { return SetLastError(error), NOT_DONE; }

/* Registering */

static bool is_kind(const RAWINPUTDEVICE *device, USHORT usage) { return device->usUsagePage == GENERIC_PAGE && device->usUsage == usage; }

/* Why Windows would not take it, or 0. */
static DWORD refusal(const RAWINPUTDEVICE *device)
{
    enum { KNOWN = RIDEV_REMOVE | RIDEV_NOLEGACY | RIDEV_INPUTSINK | RIDEV_CAPTUREMOUSE | RIDEV_APPKEYS | RIDEV_EXINPUTSINK | RIDEV_DEVNOTIFY };
    DWORD flags = device->dwFlags;
    bool alone = RIDEV_EXMODE(flags) == RIDEV_NOLEGACY, whole_page = RIDEV_EXMODE(flags) == RIDEV_PAGEONLY;
    if (flags & ~(DWORD)KNOWN || !device->usUsagePage || whole_page != !device->usUsage) return ERROR_INVALID_PARAMETER;
    if (flags & RIDEV_REMOVE) return device->hwndTarget ? ERROR_INVALID_PARAMETER : 0;
    if (flags & RIDEV_INPUTSINK && !device->hwndTarget) return ERROR_INVALID_PARAMETER;
    if (flags & RIDEV_CAPTUREMOUSE && is_kind(device, MOUSE_USAGE) && !alone) return ERROR_INVALID_PARAMETER;
    if (flags & RIDEV_APPKEYS && !(is_kind(device, KEYBOARD_USAGE) && alone)) return ERROR_INVALID_PARAMETER;
    return device->hwndTarget && !IsWindow(device->hwndTarget) ? ERROR_INVALID_WINDOW_HANDLE : 0;
}

/* Its place in the list, or the end of it. */
static UINT place_of(const RAWINPUTDEVICE *device)
{
    UINT at = 0;
    while (at < registered_count && (registered[at].usUsagePage != device->usUsagePage || registered[at].usUsage != device->usUsage)) ++at;
    return at;
}

static void drop(UINT at) { memmove(&registered[at], &registered[at + 1], (--registered_count - at) * sizeof registered[0]); }

/* All of them, or none when one is wrong. A device that is registered again gets the new flags and window. */
BOOL WINAPI RegisterRawInputDevices(PCRAWINPUTDEVICE devices, UINT count, UINT size)
{
    if (!devices || !count || size != sizeof *devices) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    UINT added = 0;
    for (UINT i = 0; i < count; ++i) {
        DWORD error = refusal(&devices[i]);
        if (error) return SetLastError(error), FALSE;
        added += !(devices[i].dwFlags & RIDEV_REMOVE) && place_of(&devices[i]) == registered_count;
    }
    if (added > REGISTRATIONS - registered_count) return SetLastError(ERROR_NOT_ENOUGH_MEMORY), FALSE;
    for (UINT i = 0; i < count; ++i) {
        const RAWINPUTDEVICE *device = &devices[i];
        UINT at = place_of(device);
        kit_trace("raw", "page=%u usage=%u flags=0x%x window=%p", device->usUsagePage, device->usUsage, (unsigned)device->dwFlags, (void *)device->hwndTarget);
        if (device->dwFlags & RIDEV_REMOVE) {
            if (at < registered_count) drop(at);
            continue;
        }
        registered[at] = *device;
        if (at == registered_count) ++registered_count;
        if (device->dwFlags & RIDEV_DEVNOTIFY) kit_raw_pads_changed();
    }
    kit_mouse_hold();
    return TRUE;
}

UINT WINAPI GetRegisteredRawInputDevices(PRAWINPUTDEVICE devices, PUINT count, UINT size)
{
    if (!count || size != sizeof *devices) return fail(ERROR_INVALID_PARAMETER);
    UINT room = *count;
    if (!devices || room < registered_count) return *count = registered_count, fail(ERROR_INSUFFICIENT_BUFFER);
    memcpy(devices, registered, registered_count * sizeof *devices);
    return registered_count;
}

HWND kit_raw_told_of(USHORT page, USHORT usage)
{
    for (UINT i = 0; i < registered_count; ++i) {
        const RAWINPUTDEVICE *r = &registered[i];
        if (r->dwFlags & RIDEV_DEVNOTIFY && r->usUsagePage == page && (r->usUsage == usage || !r->usUsage)) return r->hwndTarget;
    }
    return NULL;
}

void kit_raw_forget(HWND hwnd)
{
    for (UINT i = registered_count; i-- > 0;) {
        if (registered[i].hwndTarget == hwnd) drop(i);
    }
    if (moving && moving->hwnd == hwnd) moving = NULL; /* its message has gone with the window, and a new window can get the same handle */
    kit_mouse_hold();
}

/* A device's own registration counts before the one for its whole page. */
static const RAWINPUTDEVICE *reader(USHORT usage)
{
    const RAWINPUTDEVICE *page = NULL;
    for (UINT i = 0; i < registered_count; ++i) {
        const RAWINPUTDEVICE *device = &registered[i];
        if (is_kind(device, usage)) return RIDEV_EXMODE(device->dwFlags) == RIDEV_EXCLUDE ? NULL : device;
        if (is_kind(device, 0)) page = device;
    }
    return page;
}

bool kit_raw_reads_mouse(void) { return reader(MOUSE_USAGE) != NULL; }

bool kit_raw_replaces(bool keyboard)
{
    const RAWINPUTDEVICE *device = reader(keyboard ? KEYBOARD_USAGE : MOUSE_USAGE);
    return device && RIDEV_EXMODE(device->dwFlags) == RIDEV_NOLEGACY;
}

bool kit_raw_keeps_clicks(void)
{
    const RAWINPUTDEVICE *device = reader(MOUSE_USAGE);
    return device && device->dwFlags & RIDEV_CAPTUREMOUSE && is_kind(device, MOUSE_USAGE);
}

/* What happens */

static Packet *packet_of(LPARAM handle)
{
    if (handle < FIRST_HANDLE) return NULL;
    Packet *packet = &packets[(handle - FIRST_HANDLE) % PACKETS];
    return packet->handle == handle ? packet : NULL;
}

/* A program without a window for it gets it where the keyboard is, and only in front. */
static void post(const RAWINPUTDEVICE *device, RAWINPUT *input, bool only_movement)
{
    bool front = kit_is_active();
    if (!front && !(device->dwFlags & (RIDEV_INPUTSINK | RIDEV_EXINPUTSINK))) return;
    HWND hwnd = device->hwndTarget ? device->hwndTarget : GetFocus() ? GetFocus() : kit_first_window();
    if (!hwnd) return;
    input->header.wParam = front ? RIM_INPUT : RIM_INPUTSINK;
    /* A mouse tells of itself up to 1000 times a second. What the program has not taken yet grows, so that a slow
     * one does not find its queue full of movement and its keys lost. */
    if (only_movement && moving && moving->hwnd == hwnd && moving->input.header.wParam == input->header.wParam) {
        moving->input.data.mouse.lLastX += input->data.mouse.lLastX;
        moving->input.data.mouse.lLastY += input->data.mouse.lLastY;
        return;
    }
    LPARAM handle = FIRST_HANDLE + (LPARAM)(made & LAST_NUMBER);
    moving = NULL;
    if (!PostMessageA(hwnd, WM_INPUT, input->header.wParam, handle)) return;
    Packet *packet = &packets[made++ % PACKETS];
    *packet = (Packet){hwnd, handle, *input};
    if (only_movement) moving = packet;
}

void kit_raw_mouse(UINT buttons, int wheel, int across, int down)
{
    const RAWINPUTDEVICE *device = reader(MOUSE_USAGE);
    if (!device || (!buttons && !across && !down)) return;
    RAWINPUT input = {.header = {.dwType = RIM_TYPEMOUSE, .dwSize = sizeof(RAWINPUTHEADER) + sizeof(RAWMOUSE), .hDevice = MOUSE_DEVICE}};
    input.data.mouse.usFlags = MOUSE_MOVE_RELATIVE;
    input.data.mouse.usButtonFlags = (USHORT)buttons, input.data.mouse.usButtonData = (USHORT)(SHORT)wheel;
    input.data.mouse.lLastX = across, input.data.mouse.lLastY = down;
    post(device, &input, !buttons);
}

void kit_raw_key(WORD key, BYTE scan, UINT message)
{
    const RAWINPUTDEVICE *device = reader(KEYBOARD_USAGE);
    if (!device) return;
    RAWINPUT input = {.header = {.dwType = RIM_TYPEKEYBOARD, .dwSize = sizeof(RAWINPUTHEADER) + sizeof(RAWKEYBOARD), .hDevice = KEYBOARD_DEVICE}};
    RAWKEYBOARD *data = &input.data.keyboard;
    bool up = message == WM_KEYUP || message == WM_SYSKEYUP;
    data->MakeCode = scan & 0x7f, data->Flags = (scan & 0x80 ? RI_KEY_E0 : 0) | (up ? RI_KEY_BREAK : RI_KEY_MAKE);
    /* The keyboard sends E1 1D 45 for Pause, whatever number DirectInput has for it. */
    if (key == VK_PAUSE) data->MakeCode = 0x1d, data->Flags = RI_KEY_E1 | (up ? RI_KEY_BREAK : RI_KEY_MAKE);
    data->VKey = key, data->Message = message;
    post(device, &input, false);
}

/* Reading */

void kit_raw_taken(LPARAM handle)
{
    if (moving && moving->handle == handle) moving = NULL;
}

UINT WINAPI GetRawInputData(HRAWINPUT input, UINT command, LPVOID data, PUINT size, UINT header_size)
{
    if (!size || header_size != sizeof(RAWINPUTHEADER) || (command != RID_INPUT && command != RID_HEADER)) return fail(ERROR_INVALID_PARAMETER);
    Packet *packet = packet_of((LPARAM)input);
    if (!packet) return fail(ERROR_INVALID_HANDLE);
    UINT needed = command == RID_HEADER ? sizeof(RAWINPUTHEADER) : packet->input.header.dwSize;
    if (!data) return *size = needed, 0;
    if (*size < needed) return fail(ERROR_INSUFFICIENT_BUFFER);
    if (command == RID_INPUT) kit_raw_taken(packet->handle); /* what comes now is a new one */
    memcpy(data, &packet->input, needed);
    return needed;
}

/* The next one in the queue of this thread, and none when the message with it is a program's own. */
static Packet *waiting(void)
{
    MSG message;
    while (kit_posted_message(&message, WM_INPUT, false)) {
        Packet *packet = packet_of(message.lParam);
        if (packet) return packet;
        kit_posted_message(&message, WM_INPUT, true);
    }
    return NULL;
}

/* Takes the messages out of the queue with what it copies. Without room for one it fails, and leaves everything there. */
UINT WINAPI GetRawInputBuffer(PRAWINPUT data, PUINT size, UINT header_size)
{
    if (!size || header_size != sizeof(RAWINPUTHEADER)) return fail(ERROR_INVALID_PARAMETER);
    Packet *packet = waiting();
    /* A program that reads this way may never ask for a message. */
    if (!packet) kit_pump(), packet = waiting();
    if (!data) return *size = packet ? packet->input.header.dwSize : 0, 0;
    BYTE *to = (BYTE *)data;
    size_t left = *size;
    UINT count = 0;
    for (; packet; packet = waiting(), ++count) {
        size_t needed = packet->input.header.dwSize, whole = RAWINPUT_ALIGN(needed);
        if (needed > left) {
            if (count) break;
            return *size = (UINT)needed, fail(ERROR_INSUFFICIENT_BUFFER);
        }
        MSG message;
        kit_posted_message(&message, WM_INPUT, true);
        memcpy(to, &packet->input, needed);
        to += whole, left -= min(whole, left);
    }
    return count;
}

/* It does nothing, says Microsoft, but look at the size. */
LRESULT WINAPI DefRawInputProc(PRAWINPUT *input, INT count, UINT header_size)
{
    (void)input, (void)count;
    return header_size == sizeof(RAWINPUTHEADER) ? 0 : (SetLastError(ERROR_INVALID_PARAMETER), -1);
}

/* The devices */

UINT WINAPI GetRawInputDeviceList(PRAWINPUTDEVICELIST list, PUINT count, UINT size)
{
    if (!count || size != sizeof *list) return fail(count ? ERROR_INVALID_PARAMETER : ERROR_NOACCESS);
    RAWINPUTDEVICELIST all[2 + 4] = {{MOUSE_DEVICE, RIM_TYPEMOUSE}, {KEYBOARD_DEVICE, RIM_TYPEKEYBOARD}};
    const UINT there = 2 + kit_raw_pads(all + 2);
    if (!list) return *count = there, 0;
    if (*count < there) return *count = there, fail(ERROR_INSUFFICIENT_BUFFER);
    memcpy(list, all, there * sizeof *all);
    return there;
}

/* Sizes are in characters for a name and in bytes for the rest. */
static UINT device_info(HANDLE device, UINT command, void *data, PUINT size, bool wide)
{
    /* The names Windows gives to USB devices, which end in the number for a mouse or a keyboard. */
    static const char mouse_name[] = "\\\\?\\HID#VID_0000&PID_0001#1&0&0&0000#{378de44c-56ef-11d1-bc8c-00a0c91405dd}";
    static const char keyboard_name[] = "\\\\?\\HID#VID_0000&PID_0002#1&0&0&0000#{884b96c3-56ef-11d1-bc8c-00a0c91405dd}";
    char pad_name[120];
    RID_DEVICE_INFO of_pad;
    bool mouse = device == MOUSE_DEVICE;
    if (!size) return fail(ERROR_NOACCESS);
    const bool pad = !mouse && device != KEYBOARD_DEVICE && kit_raw_pad(device, pad_name, sizeof pad_name, &of_pad);
    if (!mouse && !pad && device != KEYBOARD_DEVICE) return fail(ERROR_INVALID_HANDLE);
    if (command == RIDI_PREPARSEDDATA) return *size = 0, 0; /* no reports of a controller come this way */
    if (command != RIDI_DEVICENAME && command != RIDI_DEVICEINFO) return fail(ERROR_INVALID_PARAMETER);
    const char *name = pad ? pad_name : mouse ? mouse_name : keyboard_name;
    UINT room = *size, needed = command == RIDI_DEVICENAME ? (UINT)strlen(name) + 1 : (UINT)sizeof(RID_DEVICE_INFO);
    if (!data || room < needed) return *size = needed, data ? fail(ERROR_INSUFFICIENT_BUFFER) : 0;
    if (command == RIDI_DEVICENAME) {
        for (UINT i = 0; i < needed; ++i) {
            if (wide) ((WCHAR *)data)[i] = (WCHAR)name[i];
            else ((char *)data)[i] = name[i];
        }
        return needed;
    }
    RID_DEVICE_INFO *info = data;
    if (info->cbSize != sizeof *info) return fail(ERROR_INVALID_PARAMETER);
    if (pad) return *info = of_pad, needed;
    *info = (RID_DEVICE_INFO){.cbSize = sizeof *info, .dwType = mouse ? RIM_TYPEMOUSE : RIM_TYPEKEYBOARD};
    if (mouse) info->mouse = (RID_DEVICE_INFO_MOUSE){.dwId = 0x8100 /* with both wheels */, .dwNumberOfButtons = 5, .dwSampleRate = 0, .fHasHorizontalWheel = TRUE};
    else info->keyboard = (RID_DEVICE_INFO_KEYBOARD){.dwType = 4, .dwSubType = 0, .dwKeyboardMode = 1, .dwNumberOfFunctionKeys = 12, .dwNumberOfIndicators = 3, .dwNumberOfKeysTotal = 101};
    return needed;
}
UINT WINAPI GetRawInputDeviceInfoA(HANDLE device, UINT command, LPVOID data, PUINT size) { return device_info(device, command, data, size, false); }
UINT WINAPI GetRawInputDeviceInfoW(HANDLE device, UINT command, LPVOID data, PUINT size) { return device_info(device, command, data, size, true); }
