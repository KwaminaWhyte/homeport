/* Property sheets: one dialog with OK, Cancel and Apply, and a tab for each page, which is a dialog of the program's own.
 * Wizards and help buttons are not made. */
#include "window.h"

#include <commctrl.h>
#include <prsht.h>
#include <stdlib.h>
#include <string.h>

enum { TABS = 0x3020, APPLY = 0x3021, PAGE_MAGIC = 0x50505350, BUTTON_WIDE = 50, BUTTON_TALL = 14, GAP = 6 };

struct _PSP {
    uint32_t magic;
    PROPSHEETPAGEA *given; /* a copy as long as the program's, with what it keeps behind the known part */
    char title[128];
    HWND window; /* made when it is first shown */
};

typedef struct Sheet {
    HWND window;
    HPROPSHEETPAGE *pages;
    int count, current;
    PFNPROPSHEETCALLBACK callback;
    INT_PTR restart; /* what a page asked for: Windows or the machine is to be started again */
    bool changed, modeless;
    char caption[160];
} Sheet;

static HPROPSHEETPAGE page_of(HPROPSHEETPAGE page) { return page && page->magic == PAGE_MAGIC ? page : NULL; }

HPROPSHEETPAGE WINAPI CreatePropertySheetPageA(LPCPROPSHEETPAGEA from)
{
    const size_t least = offsetof(PROPSHEETPAGEA, pfnCallback);
    if (!from || from->dwSize < least || from->dwSize > 0x10000) return NULL;
    HPROPSHEETPAGE page = calloc(1, sizeof *page);
    if (!page || !(page->given = calloc(1, max(from->dwSize, sizeof *from)))) return free(page), NULL;
    memcpy(page->given, from, from->dwSize);
    page->magic = PAGE_MAGIC;
    bool named = from->dwFlags & PSP_USETITLE && from->pszTitle;
    if (named && IS_INTRESOURCE(from->pszTitle)) LoadStringA(from->hInstance, LOWORD((uintptr_t)from->pszTitle), page->title, sizeof page->title);
    else if (named) SDL_strlcpy(page->title, from->pszTitle, sizeof page->title);
    else kit_page_shape(from->hInstance, from->dwFlags & PSP_DLGINDIRECT ? NULL : from->pszTemplate, from->pResource, page->title, sizeof page->title);
    return page;
}

BOOL WINAPI DestroyPropertySheetPage(HPROPSHEETPAGE page)
{
    if (!page_of(page)) return FALSE;
    if (page->given->dwFlags & PSP_USECALLBACK && page->given->pfnCallback) page->given->pfnCallback(NULL, PSPCB_RELEASE, page->given);
    page->magic = 0;
    free(page->given);
    free(page);
    return TRUE;
}

static LRESULT notify(const Sheet *sheet, const struct _PSP *page, UINT code, LPARAM more)
{
    PSHNOTIFY about = {{sheet->window, 0, code}, more};
    return page->window ? SendMessageA(page->window, WM_NOTIFY, 0, (LPARAM)&about) : 0;
}
static struct _PSP *current(const Sheet *sheet) { return sheet->current >= 0 ? sheet->pages[sheet->current] : NULL; }

static bool make_page(Sheet *sheet, struct _PSP *page)
{
    PROPSHEETPAGEA *given = page->given;
    RECT area;
    HWND tabs = GetDlgItem(sheet->window, TABS);
    if (page->window) return true;
    if (given->dwFlags & PSP_USECALLBACK && given->pfnCallback && !given->pfnCallback(NULL, PSPCB_CREATE, given)) return false;
    GetClientRect(tabs, &area);
    SendMessageA(tabs, TCM_ADJUSTRECT, FALSE, (LPARAM)&area);
    const RECT place = window_of(tabs)->place;
    page->window = kit_make_page(given->hInstance, given->dwFlags & PSP_DLGINDIRECT ? NULL : given->pszTemplate, given->pResource, sheet->window,
                                 (POINT){place.left + area.left, place.top + area.top}, given->pfnDlgProc, (LPARAM)given);
    return page->window != NULL;
}

/* Leaves the page that shows, unless it holds the player there, and shows another. */
static bool show(Sheet *sheet, int which)
{
    struct _PSP *before = current(sheet);
    HWND tabs = GetDlgItem(sheet->window, TABS);
    if (which < 0 || which >= sheet->count) return false;
    if (which != sheet->current && (!before || !notify(sheet, before, PSN_KILLACTIVE, 0))) {
        /* A page may refuse to be shown; the next one takes its place. */
        for (int tries = 0; tries < sheet->count; ++tries, which = (which + 1) % sheet->count) {
            struct _PSP *page = sheet->pages[which];
            if (!make_page(sheet, page) || notify(sheet, page, PSN_SETACTIVE, 0) == -1) continue;
            sheet->current = which;
            if (before && before != page) ShowWindow(before->window, SW_HIDE);
            ShowWindow(page->window, SW_SHOW);
            SetFocus(tabs); /* not in the page that went, nor taken by the new one */
            break;
        }
    }
    SendMessageA(tabs, TCM_SETCURSEL, (WPARAM)sheet->current, 0);
    return sheet->current == which;
}

static void set_changed(Sheet *sheet, bool changed)
{
    HWND apply = GetDlgItem(sheet->window, APPLY);
    sheet->changed = changed;
    if (apply) EnableWindow(apply, changed);
}

static void finish(Sheet *sheet, INT_PTR result)
{
    if (sheet->modeless) DestroyWindow(sheet->window);
    else EndDialog(sheet->window, result);
}

/* Every page that was made is told to keep what was set in it. False when one will not have it. */
static bool apply(Sheet *sheet, bool closing)
{
    if (current(sheet) && notify(sheet, current(sheet), PSN_KILLACTIVE, 0)) return false;
    for (int i = 0; i < sheet->count; ++i) {
        LRESULT answer = notify(sheet, sheet->pages[i], PSN_APPLY, closing);
        if (answer == PSNRET_NOERROR) continue;
        if (answer == PSNRET_INVALID) show(sheet, i);
        return false;
    }
    set_changed(sheet, false);
    if (!closing && current(sheet)) notify(sheet, current(sheet), PSN_SETACTIVE, 0);
    return true;
}

static void cancel(Sheet *sheet)
{
    if (current(sheet) && notify(sheet, current(sheet), PSN_QUERYCANCEL, 0)) return;
    for (int i = 0; i < sheet->count; ++i) notify(sheet, sheet->pages[i], PSN_RESET, FALSE);
    finish(sheet, sheet->restart);
}

static void press(Sheet *sheet, int id)
{
    if (id == IDOK && apply(sheet, true)) finish(sheet, sheet->restart ? sheet->restart : 1);
    else if (id == IDCANCEL) cancel(sheet);
    else if (id == APPLY && sheet->changed) apply(sheet, false);
}

static bool open_sheet(Sheet *sheet, HWND window, int first)
{
    sheet->window = window;
    HWND tabs = GetDlgItem(window, TABS);
    for (int i = 0; i < sheet->count; ++i) {
        TCITEMA item = {.mask = TCIF_TEXT, .pszText = sheet->pages[i]->title};
        SendMessageA(tabs, TCM_INSERTITEMA, (WPARAM)i, (LPARAM)&item);
    }
    set_changed(sheet, false);
    if (sheet->callback) sheet->callback(window, PSCB_INITIALIZED, 0);
    show(sheet, first);
    return false; /* the focus is where it should be */
}

static void close_sheet(Sheet *sheet)
{
    for (int i = 0; i < sheet->count; ++i) {
        if (window_of(sheet->pages[i]->window)) DestroyWindow(sheet->pages[i]->window);
        sheet->pages[i]->window = NULL;
        DestroyPropertySheetPage(sheet->pages[i]);
    }
    free(sheet->pages);
    free(sheet);
}

typedef struct Opening { Sheet *sheet; int first; } Opening;

static INT_PTR CALLBACK sheet_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    Sheet *sheet = (Sheet *)GetWindowLongPtrA(hwnd, DWLP_USER);
    LRESULT answer = 0;
    if (message == WM_INITDIALOG) {
        const Opening *opening = (const Opening *)lparam;
        SetWindowLongPtrA(hwnd, DWLP_USER, (LONG_PTR)opening->sheet);
        return open_sheet(opening->sheet, hwnd, opening->first);
    }
    if (!sheet) return FALSE;
    switch (message) {
    case WM_DESTROY:
        SetWindowLongPtrA(hwnd, DWLP_USER, 0);
        close_sheet(sheet);
        return FALSE;
    case WM_COMMAND: press(sheet, LOWORD(wparam)); return TRUE;
    case WM_NOTIFY:
        if (((const NMHDR *)lparam)->code == TCN_SELCHANGE) show(sheet, (int)SendMessageA(GetDlgItem(hwnd, TABS), TCM_GETCURSEL, 0, 0));
        break;
    case PSM_CHANGED: set_changed(sheet, true); break;
    case PSM_UNCHANGED: set_changed(sheet, false); break;
    case PSM_APPLY: answer = apply(sheet, false); break;
    case PSM_SETCURSEL: answer = show(sheet, (int)wparam); break;
    case PSM_RESTARTWINDOWS: sheet->restart = max(sheet->restart, ID_PSRESTARTWINDOWS); break;
    case PSM_REBOOTSYSTEM: sheet->restart = ID_PSREBOOTSYSTEM; break;
    case PSM_CANCELTOCLOSE: SetDlgItemTextA(hwnd, IDOK, "Close"), EnableWindow(GetDlgItem(hwnd, IDCANCEL), FALSE); break;
    case PSM_GETTABCONTROL: answer = (LRESULT)GetDlgItem(hwnd, TABS); break;
    case PSM_GETCURRENTPAGEHWND: answer = current(sheet) ? (LRESULT)current(sheet)->window : 0; break;
    case PSM_PRESSBUTTON: PostMessageA(hwnd, WM_COMMAND, wparam == PSBTN_OK ? IDOK : wparam == PSBTN_APPLYNOW ? APPLY : IDCANCEL, 0); break;
    case PSM_QUERYSIBLINGS:
        for (int i = 0; i < sheet->count && !answer; ++i) {
            if (sheet->pages[i]->window) answer = SendMessageA(sheet->pages[i]->window, PSM_QUERYSIBLINGS, wparam, lparam);
        }
        break;
    default: return FALSE;
    }
    SetWindowLongPtrA(hwnd, DWLP_MSGRESULT, answer);
    return TRUE;
}

/* The dialog itself, as a resource compiler would write it. */
typedef struct Writer { WORD data[512]; int at; } Writer;
static void put(Writer *out, int value) { if (out->at < (int)SDL_arraysize(out->data)) out->data[out->at++] = (WORD)value; }
static void put_text(Writer *out, const char *text)
{
    WCHAR wide[160];
    int count = kit_wide_copy(text, wide, SDL_arraysize(wide));
    for (int i = 0; i < min(count, (int)SDL_arraysize(wide) - 1); ++i) put(out, wide[i]);
    put(out, 0);
}
static void put_control(Writer *out, DWORD style, int x, int y, int width, int height, int id, const char *kind, const char *text)
{
    style |= WS_VISIBLE | WS_TABSTOP;
    out->at = (out->at + 1) & ~1;
    put(out, LOWORD(style)), put(out, HIWORD(style)), put(out, 0), put(out, 0);
    put(out, x), put(out, y), put(out, width), put(out, height), put(out, id);
    put_text(out, kind), put_text(out, text), put(out, 0);
}

static void write_dialog(Writer *out, const Sheet *sheet, SIZE page, bool with_apply)
{
    const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_SETFONT;
    int buttons = with_apply ? 3 : 2, inside = max((int)page.cx + 6, buttons * (BUTTON_WIDE + GAP)), width = inside + 2 * GAP;
    int down = GAP + (int)page.cy + 18, height = down + GAP + BUTTON_TALL + GAP, left = width - GAP - buttons * (BUTTON_WIDE + GAP) + GAP;
    put(out, LOWORD(style)), put(out, HIWORD(style)), put(out, 0), put(out, 0), put(out, buttons + 1);
    put(out, 10), put(out, 10), put(out, width), put(out, height), put(out, 0), put(out, 0);
    put_text(out, sheet->caption), put(out, 8), put_text(out, "MS Shell Dlg");
    put_control(out, 0, GAP, GAP, inside, down - GAP, TABS, WC_TABCONTROLA, "");
    put_control(out, BS_DEFPUSHBUTTON, left, down + GAP, BUTTON_WIDE, BUTTON_TALL, IDOK, "Button", "OK");
    put_control(out, 0, left + BUTTON_WIDE + GAP, down + GAP, BUTTON_WIDE, BUTTON_TALL, IDCANCEL, "Button", "Cancel");
    if (with_apply) put_control(out, WS_DISABLED, left + 2 * (BUTTON_WIDE + GAP), down + GAP, BUTTON_WIDE, BUTTON_TALL, APPLY, "Button", "&Apply");
}

INT_PTR WINAPI PropertySheetA(LPCPROPSHEETHEADERA header)
{
    if (!header || header->dwSize < offsetof(PROPSHEETHEADERA, pfnCallback) || !header->nPages || header->nPages > MAXPROPPAGES) return -1;
    if (header->dwFlags & PSH_WIZARD) return SetLastError(ERROR_NOT_SUPPORTED), -1;
    Sheet *sheet = calloc(1, sizeof *sheet);
    if (!sheet || !(sheet->pages = calloc(header->nPages, sizeof *sheet->pages))) return free(sheet), -1;
    Opening opening = {sheet, 0};
    SIZE largest = {0, 0};
    const BYTE *from = (const BYTE *)header->ppsp;
    sheet->current = -1, sheet->modeless = header->dwFlags & PSH_MODELESS;
    if (header->dwFlags & PSH_USECALLBACK && header->dwSize >= sizeof *header) sheet->callback = header->pfnCallback;
    for (UINT i = 0; i < header->nPages; ++i) {
        const PROPSHEETPAGEA *one = (const PROPSHEETPAGEA *)from;
        HPROPSHEETPAGE page = header->dwFlags & PSH_PROPSHEETPAGE ? CreatePropertySheetPageA(one) : page_of(header->phpage[i]);
        if (header->dwFlags & PSH_PROPSHEETPAGE) from += one->dwSize;
        if (!page) continue;
        if (!(header->dwFlags & PSH_USEPSTARTPAGE) && i == header->nStartPage) opening.first = sheet->count;
        if (header->dwFlags & PSH_USEPSTARTPAGE && header->pStartPage && !strcmp(header->pStartPage, page->title)) opening.first = sheet->count;
        const PROPSHEETPAGEA *given = page->given;
        SIZE size = kit_page_shape(given->hInstance, given->dwFlags & PSP_DLGINDIRECT ? NULL : given->pszTemplate, given->pResource, NULL, 0);
        largest = (SIZE){max(largest.cx, size.cx), max(largest.cy, size.cy)};
        sheet->pages[sheet->count++] = page;
    }
    if (!sheet->count) return close_sheet(sheet), -1;
    const char *caption = header->pszCaption;
    char name[128] = "";
    if (caption && IS_INTRESOURCE(caption)) LoadStringA(header->hInstance, LOWORD((uintptr_t)caption), name, sizeof name), caption = name;
    SDL_snprintf(sheet->caption, sizeof sheet->caption, "%s%s", caption ? caption : "", header->dwFlags & PSH_PROPTITLE ? " Properties" : "");
    _Alignas(4) Writer dialog = {.at = 0};
    write_dialog(&dialog, sheet, largest, !(header->dwFlags & PSH_NOAPPLYNOW));
    if (sheet->callback) sheet->callback(NULL, PSCB_PRECREATE, (LPARAM)dialog.data);
    if (!sheet->modeless) return DialogBoxIndirectParamA(header->hInstance, (LPCDLGTEMPLATEA)dialog.data, header->hwndParent, sheet_proc, (LPARAM)&opening);
    HWND window = CreateDialogIndirectParamA(header->hInstance, (LPCDLGTEMPLATEA)dialog.data, header->hwndParent, sheet_proc, (LPARAM)&opening);
    if (window) ShowWindow(window, SW_SHOW);
    return window ? (INT_PTR)window : -1;
}
