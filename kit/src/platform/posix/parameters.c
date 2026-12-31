/* SystemParametersInfo: the settings of the desktop. They cannot be changed, but for the one of fonts, which is the program's alone here. */
#include <windows.h>
#include "internal.h"

#include "font_smoothing.h"

#include <stddef.h>
#include <string.h>

/* The font of menus, message boxes and title bars: the one dialogs use, at 8 points. */
static LOGFONTA desktop_font(LONG weight)
{
    LOGFONTA font = {.lfHeight = -11, .lfWeight = weight, .lfCharSet = DEFAULT_CHARSET};
    strcpy(font.lfFaceName, "MS Shell Dlg");
    return font;
}
static LOGFONTW widened(LOGFONTA font)
{
    LOGFONTW wide;
    memcpy(&wide, &font, offsetof(LOGFONTA, lfFaceName));
    for (int i = 0; i < LF_FACESIZE; ++i) wide.lfFaceName[i] = (BYTE)font.lfFaceName[i];
    return wide;
}
static LOGFONTA same(LOGFONTA font) { return font; }

/* Older programs give the size without the last field. */
#define FILL(type, turned)                                                                                                       \
    do {                                                                                                                        \
        type *out = data;                                                                                                       \
        const UINT size = out ? out->cbSize : 0;                                                                                \
        if (size != sizeof *out && size != offsetof(type, iPaddedBorderWidth)) return FALSE;                                     \
        out->iBorderWidth = 1, out->iScrollWidth = out->iScrollHeight = GetSystemMetrics(SM_CXVSCROLL);                           \
        out->iCaptionWidth = out->iCaptionHeight = GetSystemMetrics(SM_CYCAPTION) - 1;                                           \
        out->iSmCaptionWidth = out->iSmCaptionHeight = 15, out->iMenuWidth = out->iMenuHeight = GetSystemMetrics(SM_CYMENU) - 1;   \
        out->lfCaptionFont = out->lfSmCaptionFont = turned(desktop_font(FW_BOLD));                                               \
        out->lfMenuFont = out->lfStatusFont = out->lfMessageFont = turned(desktop_font(FW_NORMAL));                              \
        if (size == sizeof *out) out->iPaddedBorderWidth = 0;                                                                    \
        return TRUE;                                                                                                            \
    } while (0)

bool rr95_font_smoothing = true;

static BOOL alike(UINT action, UINT param, PVOID data) /* for narrow and wide text */
{
    switch (action) {
    case SPI_GETSCREENSAVEACTIVE:
        if (data) *(BOOL *)data = FALSE;
        return TRUE;
    case SPI_SETSCREENSAVEACTIVE: return TRUE;
    case SPI_GETWORKAREA:
        if (data) SetRect(data, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
        return TRUE;
    case SPI_GETMOUSE: /* no thresholds and no extra speed: the Mac has done that before the movement arrives */
        if (data) memset(data, 0, 3 * sizeof(int));
        return TRUE;
    case SPI_GETWHEELSCROLLLINES:
        if (data) *(UINT *)data = 3;
        return TRUE;
    case SPI_GETFONTSMOOTHING:
        if (data) *(BOOL *)data = rr95_font_smoothing;
        return TRUE;
    case SPI_SETFONTSMOOTHING: /* an engine turns it off while it draws letters that it will cut out by their color */
        rr95_font_smoothing = param != 0;
        return TRUE;
    default: return FALSE;
    }
}

BOOL WINAPI SystemParametersInfoW(UINT action, UINT param, PVOID data, UINT flags)
{
    (void)flags;
    if (action == SPI_GETNONCLIENTMETRICS) FILL(NONCLIENTMETRICSW, widened);
    if (action == SPI_GETICONTITLELOGFONT && data) return *(LOGFONTW *)data = widened(desktop_font(FW_NORMAL)), TRUE;
    return alike(action, param, data);
}

RR95_WEAK BOOL WINAPI SystemParametersInfoA(UINT action, UINT param, PVOID data, UINT flags)
{
    (void)flags;
    if (action == SPI_GETNONCLIENTMETRICS) FILL(NONCLIENTMETRICSA, same);
    if (action == SPI_GETICONTITLELOGFONT && data) return *(LOGFONTA *)data = desktop_font(FW_NORMAL), TRUE;
    return alike(action, param, data);
}
