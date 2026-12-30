/* A property sheet of two pages with a slider and a check box, worked by the mouse and the keyboard, and a menu that opens anywhere. */
#include <windows.h>
#include <SDL3/SDL.h>
#include <commctrl.h>
#include <prsht.h>
#include <stdio.h>
#include <string.h>

const char kit_program_name[] = "kit-sheet-test";
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)
#define FULL_ID(n) 0xffff, n
#define HEAD(type, id) 32, 0, FULL_ID(type), FULL_ID(id), 0, 0, 0, 0, 0, 0, 0, 0
#define TRACK 'm', 's', 'c', 't', 'l', 's', '_', 't', 'r', 'a', 'c', 'k', 'b', 'a', 'r', '3', '2', 0

/* Two dialogs that say they are windows with a title bar, as resource editors made them, and a menu with a menu in it. */
_Alignas(4) const unsigned short kit_program_resources[] = {
    0, 0, HEAD(0, 0),
    /* page "One": a slider, 5 */ 96, 0, HEAD(5, 1), 0x00c0, 0x80c8, 0, 0, 1, 0, 0, 120, 60, 0, 0, 'O', 'n', 'e', 0, 8, 'A', 0,
    0x0000, 0x5001, 0, 0, 5, 5, 100, 20, 5, TRACK, 0, 0, 0,
    /* page "Two": a check box, 6 */ 64, 0, HEAD(5, 2), 0x00c0, 0x80c8, 0, 0, 1, 0, 0, 150, 40, 0, 0, 'T', 'w', 'o', 0, 14, 'A', 0,
    0x0003, 0x5001, 0, 0, 5, 5, 100, 12, 6, FULL_ID(0x80), 'B', 0, 0,
    /* menu: Go, a line, More with In */ 42, 0, HEAD(4, 3), 0, 0, 0, 21, 'G', 'o', 0, 0, 0, 0, MF_POPUP | MF_END, 'M', 'o', 'r', 'e', 0, MF_END, 22, 'I', 'n', 0, 0};
const size_t kit_program_resources_size = sizeof kit_program_resources;

static HWND main_window, sheet;
static int command, opened, applied[2], active[2], left_page[2], resets, tracked, created, released, setup;
static bool hold;
static LPARAM given[2];

static LRESULT CALLBACK proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_COMMAND) command = LOWORD(wparam);
    if (message == WM_INITMENUPOPUP) ++opened;
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static INT_PTR CALLBACK page(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    int which = GetDlgItem(hwnd, 6) != NULL;
    if (message == WM_INITDIALOG) {
        const PROPSHEETPAGEA *own = (const PROPSHEETPAGEA *)lparam;
        given[which] = own->lParam;
        CHECK(GetParent(hwnd) && GetWindowLongPtrA(hwnd, GWL_STYLE) & WS_CHILD);
        if (!which) SendDlgItemMessageA(hwnd, 5, TBM_SETRANGE, TRUE, MAKELONG(0, 9)), SendDlgItemMessageA(hwnd, 5, TBM_SETPOS, TRUE, 4);
        return TRUE;
    }
    if (message == WM_HSCROLL && (HWND)lparam == GetDlgItem(hwnd, 5)) ++tracked, SendMessageA(GetParent(hwnd), PSM_CHANGED, (WPARAM)hwnd, 0);
    if (message != WM_NOTIFY) return FALSE;
    const PSHNOTIFY *about = (const PSHNOTIFY *)lparam;
    LONG_PTR answer = 0;
    CHECK(about->hdr.hwndFrom == GetParent(hwnd));
    switch (about->hdr.code) {
    case PSN_SETACTIVE: ++active[which]; break;
    case PSN_KILLACTIVE: ++left_page[which], answer = hold; break;
    case PSN_APPLY: ++applied[which]; break;
    case PSN_RESET: ++resets; break;
    default: return FALSE;
    }
    SetWindowLongPtrA(hwnd, DWLP_MSGRESULT, answer);
    return TRUE;
}

static UINT CALLBACK page_event(HWND hwnd, UINT message, PROPSHEETPAGEA *own)
{
    CHECK(!hwnd && own->lParam == 72);
    created += message == PSPCB_CREATE, released += message == PSPCB_RELEASE;
    return 1;
}
static int CALLBACK sheet_event(HWND hwnd, UINT message, LPARAM lparam)
{
    if (message == PSCB_PRECREATE && !hwnd && lparam) setup |= 1;
    if (message == PSCB_INITIALIZED) sheet = hwnd, setup |= 2;
    return 0;
}

static void press(HWND hwnd, int x, int y)
{
    POINT at = {x, y};
    ClientToScreen(hwnd, &at);
    CHECK(WindowFromPoint(at) == hwnd);
    PostMessageA(hwnd, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, y));
    PostMessageA(hwnd, WM_LBUTTONUP, 0, MAKELPARAM(x, y));
}
static HWND shown_page(void) { return (HWND)SendMessageA(sheet, PSM_GETCURRENTPAGEHWND, 0, 0); }

/* One step for each turn of the sheet's own loop. */
static int plan, step;
static VOID CALLBACK next(HWND hwnd, UINT message, UINT_PTR id, DWORD time)
{
    (void)hwnd, (void)message, (void)id, (void)time;
    HWND tabs = (HWND)SendMessageA(sheet, PSM_GETTABCONTROL, 0, 0), slider = GetDlgItem(shown_page(), 5);
    RECT one, other;
    switch (plan * 10 + step++) {
    case 0:
        CHECK(active[0] == 1 && slider && !IsWindowEnabled(GetDlgItem(sheet, 0x3021)) && SendMessageA(tabs, TCM_GETITEMCOUNT, 0, 0) == 2);
        CHECK(GetPixel(GetDC(GetDlgItem(sheet, IDOK)), 3, 3) == GetSysColor(COLOR_3DFACE) && GetPixel(GetDC(slider), 1, 1) == GetSysColor(COLOR_3DFACE)); /* all is painted */
        press(slider, 140, 10); /* right of the thumb: a page of a fifth */
        break;
    case 1:
        CHECK(tracked && SendMessageA(slider, TBM_GETPOS, 0, 0) == 5 && IsWindowEnabled(GetDlgItem(sheet, 0x3021)));
        PostMessageA(slider, WM_KEYDOWN, VK_END, 1);
        break;
    case 2: CHECK(SendMessageA(slider, TBM_GETPOS, 0, 0) == 9); hold = true, press(tabs, 45, 8); break;
    case 3: CHECK(left_page[0] == 1 && slider && SendMessageA(tabs, TCM_GETCURSEL, 0, 0) == 0); hold = false, press(tabs, 45, 8); break;
    case 4:
        CHECK(GetFocus() == tabs);
        CHECK(left_page[0] == 2 && active[1] == 1 && !slider && GetDlgItem(shown_page(), 6) && SendMessageA(tabs, TCM_GETCURSEL, 0, 0) == 1);
        press(GetDlgItem(shown_page(), 6), 5, 5);
        break;
    case 5:
        /* its letters are larger than the sheet's, and the sheet has room for them */
        CHECK(GetWindowRect(shown_page(), &one) && GetWindowRect(GetDlgItem(sheet, IDOK), &other) && one.bottom <= other.top && GetWindowRect(sheet, &other) && one.right < other.right);
        CHECK(IsDlgButtonChecked(shown_page(), 6)); press(GetDlgItem(sheet, 0x3021), 5, 5); break;
    case 6: CHECK(applied[0] == 1 && applied[1] == 1 && !IsWindowEnabled(GetDlgItem(sheet, 0x3021))); press(GetDlgItem(sheet, IDOK), 5, 5); break;
    case 10: CHECK(!GetDlgItem(sheet, 0x3021) && GetDlgItem(shown_page(), 6)); PostMessageA(tabs, WM_KEYDOWN, VK_ESCAPE, 1); break;
    default: CHECK(!"the sheet did not close"); PostMessageA(sheet, WM_COMMAND, IDCANCEL, 0); break;
    }
}

static void sheets(void)
{
    struct { PROPSHEETPAGEA page; int more; } one = {{.dwSize = sizeof one, .dwFlags = PSP_USECALLBACK, .pszTemplate = MAKEINTRESOURCEA(1), .pfnDlgProc = page, .lParam = 72, .pfnCallback = page_event}, 5};
    PROPSHEETPAGEA two = {.dwSize = sizeof two, .dwFlags = PSP_USETITLE, .pszTemplate = MAKEINTRESOURCEA(2), .pfnDlgProc = page, .lParam = 73, .pszTitle = "Other"};
    HPROPSHEETPAGE gone = CreatePropertySheetPageA(&two);
    CHECK(gone && DestroyPropertySheetPage(gone) && !DestroyPropertySheetPage(gone)); /* once */
    HPROPSHEETPAGE pages[2] = {CreatePropertySheetPageA(&one.page), CreatePropertySheetPageA(&two)};
    PROPSHEETHEADERA head = {.dwSize = sizeof head, .dwFlags = PSH_USECALLBACK, .hwndParent = main_window, .pszCaption = "Settings", .nPages = 2, .phpage = pages, .pfnCallback = sheet_event};
    CHECK(pages[0] && pages[1]);
    UINT_PTR timer = SetTimer(NULL, 0, 30, next);
    CHECK(PropertySheetA(&head) == 1);
    CHECK(setup == 3 && created == 1 && released == 1 && given[0] == 72 && given[1] == 73 && applied[0] == 2 && applied[1] == 2 && !resets);
    CHECK(!IsWindow(sheet) && IsWindowEnabled(main_window));

    PROPSHEETPAGEA both[2] = {one.page, two};
    both[0].dwSize = sizeof *both;
    plan = 1, step = 0;
    head.dwFlags = PSH_USECALLBACK | PSH_PROPSHEETPAGE | PSH_NOAPPLYNOW, head.ppsp = both, head.nStartPage = 1;
    CHECK(PropertySheetA(&head) == 0 && resets == 1 && applied[1] == 2);
    KillTimer(NULL, timer);
    head.nPages = 0;
    CHECK(PropertySheetA(&head) == -1);
}

static void menu(void)
{
    HMENU popup = LoadMenuA(NULL, MAKEINTRESOURCEA(3));
    CHECK(GetMenuItemCount(popup) == 3);
    static const WPARAM first[] = {VK_DOWN, VK_RETURN}, second[] = {VK_UP, VK_RIGHT, VK_RETURN}, third[] = {VK_DOWN, VK_ESCAPE};
    for (int i = 0; i < 2; ++i) PostMessageA(main_window, WM_KEYDOWN, first[i], 1);
    CHECK(TrackPopupMenuEx(popup, 0, 20, 20, main_window, NULL));
    CHECK(PostMessageA(main_window, WM_NULL, 0, 0));
    MSG message;
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&message);
    CHECK(command == 21 && opened == 1);
    for (int i = 0; i < 3; ++i) PostMessageA(main_window, WM_KEYDOWN, second[i], 1);
    CHECK(TrackPopupMenu(popup, TPM_RETURNCMD, 20, 20, 0, main_window, NULL) == 22 && opened == 3);
    command = 0;
    for (int i = 0; i < 2; ++i) PostMessageA(main_window, WM_KEYDOWN, third[i], 1);
    CHECK(TrackPopupMenuEx(popup, TPM_RETURNCMD | TPM_NONOTIFY, 20, 20, main_window, NULL) == 0 && opened == 3 && !command);
    CHECK(!GetCapture() && !TrackPopupMenuEx(NULL, 0, 0, 0, main_window, NULL));
    DestroyMenu(popup);
}

int main(void)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    WNDCLASSA class = {.lpfnWndProc = proc, .lpszClassName = "sheet test"};
    RegisterClassA(&class);
    main_window = CreateWindowExA(0, "sheet test", "", WS_POPUP | WS_VISIBLE, 0, 0, 640, 480, NULL, NULL, NULL, NULL);
    sheets();
    menu();
    if (!failures) puts("ok");
    return failures;
}
