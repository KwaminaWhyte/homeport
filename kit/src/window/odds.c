/* Calls about the PC that few games make: what the screen can show and draw, how many entries a registry key has, times as MS-DOS keeps them, the battery. */
#include "window.h"

#include <stdlib.h>
#include <string.h>

bool rr95_screen_size_set(void);

/* A screen of 24-bit colours in 32 bits, 96 dots to the inch, that draws everything GDI knows. The numbers of the calls are GDI's own. */
int WINAPI GetDeviceCaps(HDC dc, int index)
{
    enum { INCH = 96, MM_IN_10_INCHES = 254 };
    (void)dc;
    SDL_Rect area = {0, 0, 640, 480};
    if (rr95_screen_size_set()) area.w = GetSystemMetrics(SM_CXSCREEN), area.h = GetSystemMetrics(SM_CYSCREEN); /* the mode that the program chose */
    else SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &area);
    switch (index) {
    case 2: return 1; /* TECHNOLOGY: DT_RASDISPLAY */
    case 4: return area.w * MM_IN_10_INCHES / (INCH * 10); /* HORZSIZE and VERTSIZE, in millimetres */
    case 6: return area.h * MM_IN_10_INCHES / (INCH * 10);
    case HORZRES: case 118: return area.w; /* and DESKTOPHORZRES */
    case VERTRES: case 117: return area.h;
    case BITSPIXEL: return 32;
    case PLANES: return 1;
    case 16: case 18: case NUMCOLORS: return -1; /* NUMBRUSHES, NUMPENS: more than can be counted */
    case 28: return 511;     /* CURVECAPS: all kinds */
    case 30: return 254;     /* LINECAPS */
    case 32: return 255;     /* POLYGONALCAPS */
    case 34: return 0x7807;  /* TEXTCAPS */
    case 36: return 1;       /* CLIPCAPS: rectangles */
    case RASTERCAPS: return 0x3e99; /* blits, stretched ones, large bitmaps and fonts, DIBs, fills; no palette */
    case 40: case 42: return 36; /* ASPECTX and ASPECTY, and the diagonal */
    case 44: return 51;
    case LOGPIXELSX: case LOGPIXELSY: return INCH;
    case 108: return 24; /* COLORRES */
    case VREFRESH: {
        const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetPrimaryDisplay());
        return mode && mode->refresh_rate > 0 ? (int)(mode->refresh_rate + 0.5f) : 60;
    }
    default: return 0;
    }
}

/* The class is not kept, and there are no access rights to tell of. */
static LONG query_key(HKEY key, LPDWORD keys, LPDWORD longest_key, LPDWORD values, LPDWORD longest_name, LPDWORD largest_value, PFILETIME written)
{
    enum { ROOM = 16384 };
    DWORD count = 0, longest = 0;
    LONG result = ERROR_SUCCESS;
    char *name = malloc(ROOM);
    if (!name) return ERROR_NOT_ENOUGH_MEMORY;
    for (;; ++count) {
        DWORD size = ROOM;
        result = RegEnumKeyExA(key, count, name, &size, NULL, NULL, NULL, NULL);
        if (result != ERROR_SUCCESS) break;
        longest = max(longest, size);
    }
    if (result == ERROR_NO_MORE_ITEMS) {
        if (keys) *keys = count;
        if (longest_key) *longest_key = longest;
        DWORD largest = 0;
        for (count = longest = 0;; ++count) {
            DWORD size = ROOM, bytes = 0;
            result = RegEnumValueA(key, count, name, &size, NULL, NULL, NULL, &bytes);
            if (result != ERROR_SUCCESS && result != ERROR_MORE_DATA) break;
            longest = max(longest, size), largest = max(largest, bytes);
        }
        if (values) *values = count;
        if (longest_name) *longest_name = longest;
        if (largest_value) *largest_value = largest;
    }
    free(name);
    if (written) memset(written, 0, sizeof *written);
    return result == ERROR_NO_MORE_ITEMS ? ERROR_SUCCESS : result;
}

LONG WINAPI RegQueryInfoKeyA(HKEY key, LPSTR class_name, LPDWORD class_size, LPDWORD reserved, LPDWORD keys, LPDWORD longest_key, LPDWORD longest_class, LPDWORD values,
                             LPDWORD longest_name, LPDWORD largest_value, LPDWORD security, PFILETIME written)
{
    (void)reserved;
    if (class_name && class_size && *class_size) *class_name = 0;
    if (class_size) *class_size = 0;
    if (longest_class) *longest_class = 0;
    if (security) *security = 0;
    return query_key(key, keys, longest_key, values, longest_name, largest_value, written);
}
LONG WINAPI RegQueryInfoKeyW(HKEY key, LPWSTR class_name, LPDWORD class_size, LPDWORD reserved, LPDWORD keys, LPDWORD longest_key, LPDWORD longest_class, LPDWORD values,
                             LPDWORD longest_name, LPDWORD largest_value, LPDWORD security, PFILETIME written)
{
    if (class_name && class_size && *class_size) *class_name = 0;
    LONG result = RegQueryInfoKeyA(key, NULL, class_size, reserved, keys, longest_key, longest_class, values, longest_name, largest_value, security, written);
    if (!result && largest_value) *largest_value *= 2; /* a text has twice as many bytes there */
    return result;
}

/* Two seconds is the shortest time that MS-DOS knows, and 1980 the first year. */
BOOL WINAPI FileTimeToDosDateTime(const FILETIME *time, LPWORD date, LPWORD clock)
{
    SYSTEMTIME t;
    if (!time || !date || !clock || !FileTimeToSystemTime(time, &t)) return FALSE;
    if (t.wYear < 1980 || t.wYear > 2107) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    *date = (WORD)((t.wYear - 1980) << 9 | t.wMonth << 5 | t.wDay);
    *clock = (WORD)(t.wHour << 11 | t.wMinute << 5 | t.wSecond / 2);
    return TRUE;
}
BOOL WINAPI DosDateTimeToFileTime(WORD date, WORD clock, LPFILETIME time)
{
    SYSTEMTIME t = {.wYear = (WORD)(1980 + (date >> 9)), .wMonth = (WORD)(date >> 5 & 15), .wDay = (WORD)(date & 31), .wHour = (WORD)(clock >> 11),
                    .wMinute = (WORD)(clock >> 5 & 63), .wSecond = (WORD)((clock & 31) * 2)};
    return time && SystemTimeToFileTime(&t, time);
}

BOOL WINAPI GetSystemPowerStatus(LPSYSTEM_POWER_STATUS out)
{
    int seconds = -1, percent = -1;
    if (!out) return FALSE;
    SDL_PowerState state = SDL_GetPowerInfo(&seconds, &percent);
    bool known = state != SDL_POWERSTATE_ERROR && state != SDL_POWERSTATE_UNKNOWN, battery = known && state != SDL_POWERSTATE_NO_BATTERY;
    *out = (SYSTEM_POWER_STATUS){.ACLineStatus = !known ? 255 : state != SDL_POWERSTATE_ON_BATTERY, .BatteryFlag = !known ? 255 : battery ? 0 : 128, .BatteryLifePercent = 255,
                                 .BatteryLifeTime = (DWORD)-1, .BatteryFullLifeTime = (DWORD)-1};
    if (battery && percent >= 0) out->BatteryLifePercent = (BYTE)percent, out->BatteryFlag = percent > 66 ? 1 : percent < 5 ? 4 : percent < 33 ? 2 : 0;
    if (battery && state == SDL_POWERSTATE_CHARGING) out->BatteryFlag |= 8;
    if (battery && seconds >= 0) out->BatteryLifeTime = (DWORD)seconds;
    return TRUE;
}
