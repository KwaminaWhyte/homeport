/* ChooseFont: a list of the fonts there are, a style, a size, and a sample of it. */
#include "dialog_writer.h"
#include "window.h"

#include <commdlg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { FACES = 0x470, STYLES, SIZES, HOW_LARGE, STRIKE = 0x410, UNDER, SAMPLE_X = 100, SAMPLE_Y = 104, SAMPLE_WIDE = 130, SAMPLE_TALL = 36 };

typedef struct Picking { CHOOSEFONTA *about; LOGFONTA font; int points, height_of_72; bool shown; HFONT sample; } Picking;

static const char *const styles[] = {"Regular", "Italic", "Bold", "Bold Italic"};
static const int sizes[] = {8, 9, 10, 11, 12, 14, 16, 18, 20, 22, 24, 26, 28, 36, 48, 72};

static int CALLBACK add_face(const LOGFONTA *font, const TEXTMETRICA *metrics, DWORD kind, LPARAM lparam)
{
    const HWND list = GetDlgItem((HWND)lparam, FACES);
    const Picking *picking = (const Picking *)GetWindowLongPtrA((HWND)lparam, DWLP_USER);
    (void)metrics, (void)kind;
    if (font->lfFaceName[0] == '@' || (picking->about->Flags & CF_FIXEDPITCHONLY && (font->lfPitchAndFamily & 3) != FIXED_PITCH)) return 1;
    if (SendMessageA(list, LB_FINDSTRINGEXACT, (WPARAM)-1, (LPARAM)font->lfFaceName) == LB_ERR) SendMessageA(list, LB_ADDSTRING, 0, (LPARAM)font->lfFaceName);
    return 1;
}

static void read_choice(HWND dialog, Picking *picking)
{
    const int face = (int)SendDlgItemMessageA(dialog, FACES, LB_GETCURSEL, 0, 0), style = (int)SendDlgItemMessageA(dialog, STYLES, LB_GETCURSEL, 0, 0);
    char text[16] = "", name[256] = "";
    if (face >= 0) SendDlgItemMessageA(dialog, FACES, LB_GETTEXT, (WPARAM)face, (LPARAM)name), snprintf(picking->font.lfFaceName, sizeof picking->font.lfFaceName, "%s", name);
    if (style >= 0) picking->font.lfItalic = (BYTE)(style & 1), picking->font.lfWeight = style & 2 ? FW_BOLD : FW_NORMAL;
    GetDlgItemTextA(dialog, HOW_LARGE, text, sizeof text);
    picking->points = (int)(strtod(text, NULL) * 10 + 0.5);
    picking->font.lfHeight = -MulDiv(picking->points, picking->height_of_72, 720), picking->font.lfWidth = 0;
    if (picking->about->Flags & CF_EFFECTS) {
        picking->font.lfStrikeOut = IsDlgButtonChecked(dialog, STRIKE) == BST_CHECKED;
        picking->font.lfUnderline = IsDlgButtonChecked(dialog, UNDER) == BST_CHECKED;
    }
    if (picking->sample) DeleteObject(picking->sample);
    picking->sample = CreateFontIndirectA(&picking->font);
    InvalidateRect(dialog, NULL, TRUE);
}

static void first_choice(HWND dialog, Picking *picking)
{
    const CHOOSEFONTA *about = picking->about;
    HDC dc = GetDC(dialog);
    char text[16];
    EnumFontFamiliesExA(dc, &(LOGFONTA){.lfCharSet = DEFAULT_CHARSET}, add_face, (LPARAM)dialog, 0);
    ReleaseDC(dialog, dc);
    for (size_t i = 0; i < SDL_arraysize(styles); ++i) SendDlgItemMessageA(dialog, STYLES, LB_ADDSTRING, 0, (LPARAM)styles[i]);
    for (size_t i = 0; i < SDL_arraysize(sizes); ++i) {
        if (about->Flags & CF_LIMITSIZE && (sizes[i] < about->nSizeMin || sizes[i] > about->nSizeMax)) continue;
        snprintf(text, sizeof text, "%d", sizes[i]);
        SendDlgItemMessageA(dialog, SIZES, LB_ADDSTRING, 0, (LPARAM)text);
    }
    int style = (picking->font.lfWeight >= FW_BOLD ? 2 : 0) | (picking->font.lfItalic ? 1 : 0);
    if (about->Flags & CF_USESTYLE && about->lpszStyle) for (int i = 0; i < 4; ++i) if (!SDL_strcasecmp(about->lpszStyle, styles[i])) style = i;
    SendDlgItemMessageA(dialog, STYLES, LB_SETCURSEL, (WPARAM)style, 0);
    const LRESULT face = SendDlgItemMessageA(dialog, FACES, LB_FINDSTRINGEXACT, (WPARAM)-1, (LPARAM)picking->font.lfFaceName);
    SendDlgItemMessageA(dialog, FACES, LB_SETCURSEL, (WPARAM)max(face, 0), 0);
    snprintf(text, sizeof text, picking->points % 10 ? "%.1f" : "%.0f", picking->points / 10.0);
    SetDlgItemTextA(dialog, HOW_LARGE, text);
    SendDlgItemMessageA(dialog, SIZES, LB_SETCURSEL, (WPARAM)SendDlgItemMessageA(dialog, SIZES, LB_FINDSTRINGEXACT, (WPARAM)-1, (LPARAM)text), 0);
    if (about->Flags & CF_EFFECTS) CheckDlgButton(dialog, STRIKE, picking->font.lfStrikeOut), CheckDlgButton(dialog, UNDER, picking->font.lfUnderline);
}

static INT_PTR CALLBACK font_proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    Picking *picking = (Picking *)GetWindowLongPtrA(dialog, DWLP_USER);
    if (message == WM_INITDIALOG) {
        picking = (Picking *)lparam;
        SetWindowLongPtrA(dialog, DWLP_USER, lparam);
        first_choice(dialog, picking), picking->shown = true, read_choice(dialog, picking);
        return TRUE;
    }
    if (!picking || !picking->shown) return FALSE;
    if (message == WM_PAINT) {
        PAINTSTRUCT area;
        HDC dc = BeginPaint(dialog, &area);
        RECT place = {SAMPLE_X, SAMPLE_Y, SAMPLE_X + SAMPLE_WIDE, SAMPLE_Y + SAMPLE_TALL};
        MapDialogRect(dialog, &place);
        DrawEdge(dc, &place, EDGE_SUNKEN, BF_RECT);
        InflateRect(&place, -2, -2);
        HGDIOBJ before = SelectObject(dc, picking->sample);
        const int saved = SaveDC(dc);
        IntersectClipRect(dc, place.left, place.top, place.right, place.bottom);
        SetBkMode(dc, TRANSPARENT), SetTextColor(dc, picking->about->Flags & CF_EFFECTS ? picking->about->rgbColors : 0);
        DrawTextA(dc, "AaBbYyZz", -1, &place, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        RestoreDC(dc, saved), SelectObject(dc, before);
        return EndPaint(dialog, &area), TRUE;
    }
    if (message != WM_COMMAND) return FALSE;
    const int id = LOWORD(wparam), code = HIWORD(wparam);
    if (id == SIZES && code == LBN_SELCHANGE) {
        char text[16] = "";
        SendDlgItemMessageA(dialog, SIZES, LB_GETTEXT, (WPARAM)SendDlgItemMessageA(dialog, SIZES, LB_GETCURSEL, 0, 0), (LPARAM)text);
        SetDlgItemTextA(dialog, HOW_LARGE, text);
    }
    if (id == IDCANCEL) return EndDialog(dialog, FALSE), TRUE;
    if (id != IDOK && id != SIZES && id != HOW_LARGE && id != FACES && id != STYLES && id != STRIKE && id != UNDER) return FALSE;
    read_choice(dialog, picking);
    if (id != IDOK) return TRUE;
    const CHOOSEFONTA *about = picking->about;
    const bool limited = about->Flags & CF_LIMITSIZE;
    if (picking->points < 10 || picking->points > 16380 || (limited && (picking->points < about->nSizeMin * 10 || picking->points > about->nSizeMax * 10))) {
        char text[96];
        snprintf(text, sizeof text, "Size must be between %d and %d points.", limited ? about->nSizeMin : 1, limited ? about->nSizeMax : 1638);
        kit_say(text), SetFocus(GetDlgItem(dialog, HOW_LARGE));
        return TRUE;
    }
    return EndDialog(dialog, TRUE), TRUE;
}

BOOL WINAPI ChooseFontA(LPCHOOSEFONTA about)
{
    static bool told;
    kit_dialog_error = 0;
    if (!about || about->lStructSize < sizeof *about) return kit_dialog_error = CDERR_STRUCTSIZE, FALSE;
    if (!about->lpLogFont) return kit_dialog_error = CDERR_INITIALIZATION, FALSE;
    if (about->Flags & CF_LIMITSIZE && about->nSizeMax < about->nSizeMin) return kit_dialog_error = CFERR_MAXLESSTHANMIN, FALSE;
    if (about->Flags & (CF_ENABLEHOOK | CF_ENABLETEMPLATE) && !told) kit_tell("choosing a font: the program's own parts of that window are not used\n");
    told = told || about->Flags & (CF_ENABLEHOOK | CF_ENABLETEMPLATE);
    HDC dc = GetDC(NULL);
    Picking picking = {.about = about, .font = {.lfWeight = FW_NORMAL, .lfCharSet = DEFAULT_CHARSET}, .points = 100, .height_of_72 = GetDeviceCaps(dc, LOGPIXELSY)};
    ReleaseDC(NULL, dc);
    if (about->Flags & CF_INITTOLOGFONTSTRUCT) {
        picking.font = *about->lpLogFont;
        if (picking.font.lfHeight) picking.points = MulDiv(abs((int)picking.font.lfHeight), 720, picking.height_of_72);
    }
    const bool effects = about->Flags & CF_EFFECTS;
    Writer dialog = {.at = 0};
    put_dialog(&dialog, effects ? 12 : 10, 290, 148, "Font");
    put_control(&dialog, 0, 6, 5, 60, 9, -1, "Static", "&Font:");
    put_control(&dialog, WS_BORDER | WS_TABSTOP | WS_VSCROLL | LBS_SORT | LBS_NOTIFY, 6, 15, 88, 126, FACES, "ListBox", "");
    put_control(&dialog, 0, 100, 5, 60, 9, -1, "Static", "Font st&yle:");
    put_control(&dialog, WS_BORDER | WS_TABSTOP | LBS_NOTIFY, 100, 15, 72, 44, STYLES, "ListBox", "");
    put_control(&dialog, 0, 178, 5, 50, 9, -1, "Static", "&Size:");
    put_control(&dialog, WS_BORDER | WS_TABSTOP, 178, 15, 50, 12, HOW_LARGE, "Edit", "");
    put_control(&dialog, WS_BORDER | WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY, 178, 28, 50, 60, SIZES, "ListBox", "");
    if (effects) put_control(&dialog, WS_TABSTOP | BS_AUTOCHECKBOX, 100, 64, 72, 10, STRIKE, "Button", "Stri&keout"), put_control(&dialog, WS_TABSTOP | BS_AUTOCHECKBOX, 100, 77, 72, 10, UNDER, "Button", "&Underline");
    put_control(&dialog, 0, SAMPLE_X, SAMPLE_Y - 11, 60, 9, -1, "Static", "Sample:");
    put_control(&dialog, WS_TABSTOP | BS_DEFPUSHBUTTON, 236, 15, 48, 14, IDOK, "Button", "OK");
    put_control(&dialog, WS_TABSTOP, 236, 32, 48, 14, IDCANCEL, "Button", "Cancel");
    const INT_PTR result = DialogBoxIndirectParamA(NULL, (LPCDLGTEMPLATEA)dialog.data, about->hwndOwner, font_proc, (LPARAM)&picking);
    if (picking.sample) DeleteObject(picking.sample);
    if (result < 0) return kit_dialog_error = CDERR_DIALOGFAILURE, FALSE;
    if (!result) return FALSE;
    *about->lpLogFont = picking.font, about->iPointSize = picking.points;
    about->nFontType = (WORD)((picking.font.lfWeight >= FW_BOLD ? 0x100 /* BOLD_FONTTYPE */ : 0) | (picking.font.lfItalic ? 0x200 /* ITALIC_FONTTYPE */ : 0));
    if (!about->nFontType) about->nFontType = 0x400; /* REGULAR_FONTTYPE */
    if (about->Flags & CF_USESTYLE && about->lpszStyle) strcpy(about->lpszStyle, styles[(picking.font.lfWeight >= FW_BOLD ? 2 : 0) | (picking.font.lfItalic ? 1 : 0)]);
    return TRUE;
}
