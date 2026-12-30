/* ChooseColor: 48 colors, 16 of the program's own, and one made of red, green and blue. */
#include "dialog_writer.h"
#include "window.h"

#include <commctrl.h>
#include <commdlg.h>

enum { ACROSS = 8, BASIC = 6, OWN = 2, WIDE = 16, TALL = 13, LEFT = 6, TOP = 16, OWN_TOP = TOP + BASIC * TALL + 14, SIDE = LEFT + ACROSS * WIDE + 8 }; /* in the units of a dialog */
enum { RED = 0x2c2, GREEN, BLUE, KEEP = 0x2c8, SPIN = 0x300 };

/* Rows from light to dark, of eight hues each. */
static const COLORREF basic[BASIC][ACROSS] = {
    {RGB(255, 128, 128), RGB(255, 255, 128), RGB(128, 255, 128), RGB(0, 255, 128), RGB(128, 255, 255), RGB(0, 128, 255), RGB(255, 128, 192), RGB(255, 128, 255)},
    {RGB(255, 0, 0), RGB(255, 255, 0), RGB(128, 255, 0), RGB(0, 255, 64), RGB(0, 255, 255), RGB(0, 128, 192), RGB(128, 128, 192), RGB(255, 0, 255)},
    {RGB(128, 64, 64), RGB(255, 128, 64), RGB(0, 255, 0), RGB(0, 128, 128), RGB(0, 64, 128), RGB(128, 128, 255), RGB(128, 0, 64), RGB(255, 0, 128)},
    {RGB(128, 0, 0), RGB(255, 128, 0), RGB(0, 128, 0), RGB(0, 128, 64), RGB(0, 0, 255), RGB(0, 0, 160), RGB(128, 0, 128), RGB(128, 0, 255)},
    {RGB(64, 0, 0), RGB(128, 64, 0), RGB(0, 64, 0), RGB(0, 64, 64), RGB(0, 0, 128), RGB(0, 0, 64), RGB(64, 0, 64), RGB(64, 0, 128)},
    {RGB(0, 0, 0), RGB(128, 128, 0), RGB(128, 128, 64), RGB(128, 128, 128), RGB(64, 128, 128), RGB(192, 192, 192), RGB(64, 0, 64), RGB(255, 255, 255)}};

typedef struct Choosing { COLORREF now, own[ACROSS * OWN]; int next; bool filling; } Choosing;

static RECT pixels(HWND dialog, int x, int y, int width, int height)
{
    RECT place = {x, y, x + width, y + height};
    MapDialogRect(dialog, &place);
    return place;
}
static RECT swatch(HWND dialog, int index) /* the basic ones, then the program's */
{
    const int row = index / ACROSS;
    return pixels(dialog, LEFT + index % ACROSS * WIDE, row < BASIC ? TOP + row * TALL : OWN_TOP + (row - BASIC) * TALL, WIDE - 3, TALL - 3);
}
static COLORREF color_of(const Choosing *about, int index) { return index < BASIC * ACROSS ? basic[index / ACROSS][index % ACROSS] : about->own[index - BASIC * ACROSS]; }

static void take(HWND dialog, Choosing *about, COLORREF color)
{
    about->now = color & 0xffffff, about->filling = true;
    SetDlgItemInt(dialog, RED, GetRValue(color), FALSE), SetDlgItemInt(dialog, GREEN, GetGValue(color), FALSE), SetDlgItemInt(dialog, BLUE, GetBValue(color), FALSE);
    about->filling = false;
    InvalidateRect(dialog, NULL, TRUE);
}

static void paint(HWND dialog, const Choosing *about)
{
    PAINTSTRUCT area;
    HDC dc = BeginPaint(dialog, &area);
    for (int i = 0; i < (BASIC + OWN) * ACROSS; ++i) {
        RECT place = swatch(dialog, i);
        const bool chosen = color_of(about, i) == about->now;
        DrawEdge(dc, &place, EDGE_SUNKEN, BF_RECT);
        kit_fill(dc, place.left + 2, place.top + 2, place.right - 2, place.bottom - 2, color_of(about, i));
        InflateRect(&place, 2, 2);
        if (chosen) DrawFocusRect(dc, &place);
    }
    RECT now = pixels(dialog, SIDE, TOP, 60, 34);
    DrawEdge(dc, &now, EDGE_SUNKEN, BF_RECT);
    kit_fill(dc, now.left + 2, now.top + 2, now.right - 2, now.bottom - 2, about->now);
    EndPaint(dialog, &area);
}

static INT_PTR CALLBACK color_proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    Choosing *about = (Choosing *)GetWindowLongPtrA(dialog, DWLP_USER);
    if (message == WM_INITDIALOG) {
        about = (Choosing *)lparam;
        SetWindowLongPtrA(dialog, DWLP_USER, lparam);
        for (int i = 0; i < 3; ++i) SendDlgItemMessageA(dialog, SPIN + i, UDM_SETRANGE32, 0, 255);
        take(dialog, about, about->now);
        return TRUE;
    }
    if (!about) return FALSE;
    if (message == WM_PAINT) return paint(dialog, about), TRUE;
    if (message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK) {
        const POINT at = {(SHORT)LOWORD(lparam), (SHORT)HIWORD(lparam)};
        for (int i = 0; i < (BASIC + OWN) * ACROSS; ++i) {
            RECT place = swatch(dialog, i);
            if (!PtInRect(&place, at)) continue;
            if (i >= BASIC * ACROSS) about->next = i - BASIC * ACROSS;
            take(dialog, about, color_of(about, i));
            if (message == WM_LBUTTONDBLCLK) EndDialog(dialog, TRUE);
            return TRUE;
        }
        return FALSE;
    }
    if (message != WM_COMMAND) return FALSE;
    const int id = LOWORD(wparam);
    if (id == IDOK || id == IDCANCEL) return EndDialog(dialog, id == IDOK), TRUE;
    if (id == KEEP) {
        about->own[about->next] = about->now, about->next = (about->next + 1) % (ACROSS * OWN);
        InvalidateRect(dialog, NULL, TRUE);
        return TRUE;
    }
    if (id >= RED && id <= BLUE && HIWORD(wparam) == EN_CHANGE && !about->filling) {
        UINT part[3];
        for (int i = 0; i < 3; ++i) part[i] = min(GetDlgItemInt(dialog, RED + i, NULL, FALSE), 255u);
        about->now = RGB(part[0], part[1], part[2]);
        InvalidateRect(dialog, NULL, FALSE);
        return TRUE;
    }
    return FALSE;
}

BOOL WINAPI ChooseColorA(LPCHOOSECOLORA about)
{
    static const char *const names[] = {"&Red:", "&Green:", "Bl&ue:"};
    static bool told;
    kit_dialog_error = 0;
    if (!about || about->lStructSize < sizeof *about) return kit_dialog_error = CDERR_STRUCTSIZE, FALSE;
    if (!about->lpCustColors) return kit_dialog_error = CDERR_INITIALIZATION, FALSE;
    if (about->Flags & (CC_ENABLEHOOK | CC_ENABLETEMPLATE) && !told) kit_tell("choosing a color: the program's own parts of that window are not used\n");
    told = told || about->Flags & (CC_ENABLEHOOK | CC_ENABLETEMPLATE);
    Choosing choosing = {.now = about->Flags & CC_RGBINIT ? about->rgbResult & 0xffffff : 0};
    memcpy(choosing.own, about->lpCustColors, sizeof choosing.own);
    Writer dialog = {.at = 0};
    const int bottom = OWN_TOP + OWN * TALL + 4;
    put_dialog(&dialog, 14, SIDE + 66, bottom + 20, "Color");
    put_control(&dialog, 0, LEFT, 5, 100, 9, -1, "Static", "Basic colors:");
    put_control(&dialog, 0, LEFT, OWN_TOP - 11, 100, 9, -1, "Static", "Custom colors:");
    for (int i = 0; i < 3; ++i) {
        const int y = TOP + 42 + i * 17;
        put_control(&dialog, 0, SIDE, y + 2, 24, 9, -1, "Static", names[i]);
        put_control(&dialog, WS_BORDER | WS_TABSTOP | ES_NUMBER, SIDE + 26, y, 34, 12, RED + i, "Edit", "");
        put_control(&dialog, UDS_AUTOBUDDY | UDS_SETBUDDYINT | UDS_ALIGNRIGHT | UDS_ARROWKEYS, 0, 0, 8, 12, SPIN + i, UPDOWN_CLASSA, "");
    }
    put_control(&dialog, WS_TABSTOP, SIDE, OWN_TOP, 60, 14, KEEP, "Button", "&Add to Custom");
    put_control(&dialog, WS_TABSTOP | BS_DEFPUSHBUTTON, LEFT, bottom, 50, 14, IDOK, "Button", "OK");
    put_control(&dialog, WS_TABSTOP, LEFT + 56, bottom, 50, 14, IDCANCEL, "Button", "Cancel");
    const INT_PTR result = DialogBoxIndirectParamA(NULL, (LPCDLGTEMPLATEA)dialog.data, about->hwndOwner, color_proc, (LPARAM)&choosing);
    if (result < 0) return kit_dialog_error = CDERR_DIALOGFAILURE, FALSE;
    memcpy(about->lpCustColors, choosing.own, sizeof choosing.own); /* these stay, even after Cancel */
    if (result) about->rgbResult = choosing.now;
    return result != 0;
}
