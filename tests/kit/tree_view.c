/* The tree view and the progress bar: items and what they tell, the player's keys and clicks, and what is drawn. */
#include <windows.h>
#include <stdbool.h>
#include <commctrl.h>
#include <stdio.h>
#include <string.h>

const char kit_program_name[] = "tree_view_test";
static int failures, deleted, asked, clicks, drags;
static bool refuse_choice, refuse_opening, late;
static char events[64];
static HWND tree;
static HTREEITEM chosen_before, chosen_now;
static LPARAM data_now;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static HTREEITEM add(HTREEITEM parent, HTREEITEM after, const char *text, LPARAM data)
{
    TVINSERTSTRUCTA what = {parent, after, {.mask = TVIF_TEXT | TVIF_PARAM, .pszText = (char *)text, .lParam = data}};
    return (HTREEITEM)SendMessageA(tree, TVM_INSERTITEMA, 0, (LPARAM)&what);
}
static HTREEITEM next(UINT which, HTREEITEM item) { return (HTREEITEM)SendMessageA(tree, TVM_GETNEXTITEM, which, (LPARAM)item); }
static void note(char what)
{
    size_t length = strlen(events);
    if (length + 1 < sizeof events) events[length] = what, events[length + 1] = 0;
}
static bool happened(const char *what)
{
    bool same = !strcmp(events, what);
    if (!same) fprintf(stderr, "happened: %s, not %s\n", events, what);
    events[0] = 0;
    return same;
}

static LRESULT CALLBACK proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message != WM_NOTIFY) return DefWindowProcA(hwnd, message, wparam, lparam);
    const NMTREEVIEWA *about = (const NMTREEVIEWA *)lparam;
    if (about->hdr.code == TVN_SELCHANGINGA) return note('c'), refuse_choice;
    if (about->hdr.code == TVN_SELCHANGEDA) note('C'), chosen_before = about->itemOld.hItem, chosen_now = about->itemNew.hItem, data_now = about->itemNew.lParam;
    if (about->hdr.code == TVN_ITEMEXPANDINGA) {
        note(about->action == TVE_EXPAND ? 'e' : 'x');
        if (late && about->action == TVE_EXPAND && !next(TVGN_CHILD, about->itemNew.hItem)) add(about->itemNew.hItem, TVI_LAST, "late", 77);
        return refuse_opening;
    }
    if (about->hdr.code == TVN_ITEMEXPANDEDA) note(about->action == TVE_EXPAND ? 'E' : 'X');
    if (about->hdr.code == TVN_DELETEITEMA) deleted += (int)about->itemOld.lParam;
    if (about->hdr.code == TVN_BEGINDRAGA) ++drags;
    if (about->hdr.code == NM_CLICK) ++clicks;
    if (about->hdr.code == TVN_GETDISPINFOA) {
        TVITEMA *item = &((NMTVDISPINFOA *)lparam)->item;
        ++asked;
        if (item->mask & TVIF_TEXT) snprintf(item->pszText, (size_t)item->cchTextMax, "asked %d", (int)item->lParam);
        if (item->mask & TVIF_CHILDREN) item->cChildren = 1;
    }
    return 0;
}

static const char *text_of(HTREEITEM item)
{
    static char text[32];
    TVITEMA about = {.mask = TVIF_TEXT, .hItem = item, .pszText = text, .cchTextMax = sizeof text};
    text[0] = 0;
    return SendMessageA(tree, TVM_GETITEMA, 0, (LPARAM)&about) ? text : "gone";
}
static UINT state_of(HTREEITEM item) { return (UINT)SendMessageA(tree, TVM_GETITEMSTATE, (WPARAM)item, 0xffff); }
static LPARAM middle(HTREEITEM item, int from_left)
{
    RECT place;
    memcpy(&place, &item, sizeof item);
    CHECK(SendMessageA(tree, TVM_GETITEMRECT, TRUE, (LPARAM)&place));
    return MAKELPARAM(place.left + from_left, (place.top + place.bottom) / 2);
}
static void click(LPARAM at) { SendMessageA(tree, WM_LBUTTONDOWN, MK_LBUTTON, at), SendMessageA(tree, WM_LBUTTONUP, 0, at); }

static int CALLBACK backwards(LPARAM one, LPARAM other, LPARAM data) { return (int)((other - one) * data); }

static void items(HWND parent)
{
    tree = CreateWindowExA(0, WC_TREEVIEWA, "", WS_CHILD | WS_VISIBLE | TVS_HASBUTTONS | TVS_HASLINES | TVS_LINESATROOT, 0, 0, 160, 120, parent, (HMENU)7, NULL, NULL);
    CHECK(tree && SendMessageA(tree, TVM_GETCOUNT, 0, 0) == 0 && !next(TVGN_ROOT, NULL));
    HTREEITEM b = add(TVI_ROOT, TVI_LAST, "b", 1), a = add(NULL, TVI_FIRST, "a", 2), c = add(TVI_ROOT, b, "c", 4), one = add(b, TVI_LAST, "one", 8), two = add(b, TVI_LAST, "two", 16);
    CHECK(a && b && c && one && two && next(TVGN_ROOT, NULL) == a && next(TVGN_NEXT, a) == b && next(TVGN_NEXT, b) == c && !next(TVGN_NEXT, c) && next(TVGN_PREVIOUS, b) == a);
    CHECK(next(TVGN_CHILD, b) == one && next(TVGN_PARENT, two) == b && !next(TVGN_PARENT, b) && next(TVGN_NEXTVISIBLE, b) == c);
    CHECK(SendMessageA(tree, TVM_GETCOUNT, 0, 0) == 5 && !strcmp(text_of(two), "two") && !strcmp(text_of((HTREEITEM)5), "gone"));

    CHECK(!SendMessageA(tree, TVM_EXPAND, TVE_EXPAND, (LPARAM)a) && happened(""));
    CHECK(SendMessageA(tree, TVM_EXPAND, TVE_EXPAND, (LPARAM)b) && happened("eE") && next(TVGN_NEXTVISIBLE, b) == one && next(TVGN_PREVIOUSVISIBLE, c) == two);
    CHECK((state_of(b) & (TVIS_EXPANDED | TVIS_EXPANDEDONCE)) == (TVIS_EXPANDED | TVIS_EXPANDEDONCE));
    CHECK(SendMessageA(tree, TVM_SELECTITEM, TVGN_CARET, (LPARAM)two) && happened("cC") && chosen_now == two && !chosen_before && data_now == 16 && state_of(two) & TVIS_SELECTED);
    CHECK(SendMessageA(tree, TVM_EXPAND, TVE_COLLAPSE, (LPARAM)b) && happened("cC") && next(TVGN_CARET, NULL) == b); /* told of opening once only */
    CHECK(SendMessageA(tree, TVM_SELECTITEM, TVGN_CARET, (LPARAM)one) && next(TVGN_NEXTVISIBLE, b) == one && happened("cC")); /* what hides it opens */
    refuse_choice = true;
    CHECK(!SendMessageA(tree, TVM_SELECTITEM, TVGN_CARET, (LPARAM)a) && next(TVGN_CARET, NULL) == one && happened("c"));
    refuse_choice = false;

    /* keys: up to b, left closes it, right opens it, right again goes in */
    SendMessageA(tree, WM_KEYDOWN, VK_UP, 0);
    CHECK(next(TVGN_CARET, NULL) == b && happened("cC"));
    SendMessageA(tree, WM_KEYDOWN, VK_LEFT, 0);
    CHECK(!(state_of(b) & TVIS_EXPANDED) && happened("xX"));
    refuse_opening = true, SendMessageA(tree, WM_KEYDOWN, VK_RIGHT, 0), refuse_opening = false;
    CHECK(!(state_of(b) & TVIS_EXPANDED) && happened("e"));
    SendMessageA(tree, WM_KEYDOWN, VK_RIGHT, 0), SendMessageA(tree, WM_KEYDOWN, VK_RIGHT, 0);
    CHECK(next(TVGN_CARET, NULL) == one && happened("eEcC"));
    SendMessageA(tree, WM_CHAR, 'c', 0);
    CHECK(next(TVGN_CARET, NULL) == c && happened("cC"));

    /* the mouse: a click on a text, on the button before it, and a drag */
    TVHITTESTINFO about = {.pt = {(SHORT)LOWORD(middle(a, 3)), (SHORT)HIWORD(middle(a, 3))}};
    CHECK((HTREEITEM)SendMessageA(tree, TVM_HITTEST, 0, (LPARAM)&about) == a && about.flags == TVHT_ONITEMLABEL && about.hItem == a);
    click(middle(a, 3));
    CHECK(clicks == 1 && next(TVGN_CARET, NULL) == a && happened("cC"));
    click(middle(b, -10));
    CHECK(!(state_of(b) & TVIS_EXPANDED) && clicks == 1 && happened("xX"));
    SendMessageA(tree, WM_LBUTTONDOWN, MK_LBUTTON, middle(c, 3)), SendMessageA(tree, WM_MOUSEMOVE, MK_LBUTTON, middle(c, 20)), SendMessageA(tree, WM_LBUTTONUP, 0, middle(c, 20));
    CHECK(drags == 1 && clicks == 1 && next(TVGN_CARET, NULL) == a && happened(""));

    /* order, and items the program is asked about */
    HTREEITEM last = add(TVI_ROOT, TVI_SORT, "bb", 32);
    CHECK(next(TVGN_NEXT, b) == last);
    TVSORTCB sort = {TVI_ROOT, backwards, 1};
    CHECK(SendMessageA(tree, TVM_SORTCHILDRENCB, 0, (LPARAM)&sort) && next(TVGN_ROOT, NULL) == last && next(TVGN_NEXT, last) == c);
    CHECK(SendMessageA(tree, TVM_SORTCHILDREN, 0, (LPARAM)TVI_ROOT) && next(TVGN_ROOT, NULL) == a && next(TVGN_NEXT, a) == b && next(TVGN_NEXT, b) == last);
    TVINSERTSTRUCTA what = {TVI_ROOT, TVI_LAST, {.mask = TVIF_TEXT | TVIF_PARAM | TVIF_CHILDREN, .pszText = LPSTR_TEXTCALLBACKA, .cChildren = I_CHILDRENCALLBACK, .lParam = 64}};
    HTREEITEM lazy = (HTREEITEM)SendMessageA(tree, TVM_INSERTITEMA, 0, (LPARAM)&what);
    CHECK(!strcmp(text_of(lazy), "asked 64") && asked);
    late = true;
    CHECK(SendMessageA(tree, TVM_EXPAND, TVE_EXPAND, (LPARAM)lazy) && next(TVGN_CHILD, lazy) && !strcmp(text_of(next(TVGN_CHILD, lazy)), "late"));

    WCHAR wide[8] = {'w', 'i', 'd', 'e', 0}, back[8];
    TVITEMA set = {.mask = TVIF_TEXT, .hItem = c, .pszText = (char *)wide}, get = {.mask = TVIF_TEXT, .hItem = c, .pszText = (char *)back, .cchTextMax = 8};
    CHECK(SendMessageA(tree, TVM_SETITEMW, 0, (LPARAM)&set) && !strcmp(text_of(c), "wide") && SendMessageA(tree, TVM_GETITEMW, 0, (LPARAM)&get) && !memcmp(back, wide, 10));

    deleted = 0, events[0] = 0;
    CHECK(SendMessageA(tree, TVM_DELETEITEM, 0, (LPARAM)a) && deleted == 2 && next(TVGN_CARET, NULL) == b && happened("cC") && !strcmp(text_of(a), "gone"));
    CHECK(SendMessageA(tree, TVM_DELETEITEM, 0, (LPARAM)b) && deleted == 2 + 1 + 8 + 16 && !strcmp(text_of(one), "gone"));
    DestroyWindow(tree);
    CHECK(deleted == 2 + 1 + 8 + 16 + 4 + 32 + 64 + 77);
}

static COLORREF at(HWND hwnd, int x, int y)
{
    HDC dc = GetDC(hwnd);
    COLORREF color = GetPixel(dc, x, y);
    ReleaseDC(hwnd, dc);
    return color;
}

static void picture(HWND parent)
{
    enum { RED = RGB(255, 0, 0), GREEN = RGB(0, 255, 0) };
    char name[8];
    tree = CreateWindowExA(0, WC_TREEVIEWA, "", WS_CHILD | WS_VISIBLE | TVS_HASBUTTONS | TVS_LINESATROOT | TVS_SHOWSELALWAYS, 0, 0, 160, 100, parent, NULL, NULL, NULL);
    CHECK(SendMessageA(tree, TVM_SETBKCOLOR, 0, GREEN) == -1 && SendMessageA(tree, TVM_SETTEXTCOLOR, 0, RED) == -1 && SendMessageA(tree, TVM_SETITEMHEIGHT, 20, 0) > 0);
    HTREEITEM first = add(TVI_ROOT, TVI_LAST, "HHHH", 1);
    add(first, TVI_LAST, "below", 2);
    for (int i = 0; i < 9; ++i) snprintf(name, sizeof name, "%d", i), add(TVI_ROOT, TVI_LAST, name, i);
    UpdateWindow(tree);
    int red = 0;
    for (int x = 20; x < 80; ++x) red += at(tree, x, 10) == RED;
    CHECK(red > 4 && at(tree, 120, 10) == GREEN && at(tree, 9, 10) == GetSysColor(COLOR_WINDOWTEXT) && at(tree, 5, 10) == GetSysColor(COLOR_GRAYTEXT)); /* the plus sign in its box */
    CHECK(at(tree, 150, 90) == GetSysColor(COLOR_SCROLLBAR) && SendMessageA(tree, TVM_GETVISIBLECOUNT, 0, 0) == 5);
    SendMessageA(tree, WM_MOUSEWHEEL, MAKEWPARAM(0, -WHEEL_DELTA), 0);
    CHECK(!strcmp(text_of(next(TVGN_FIRSTVISIBLE, NULL)), "2"));
    SendMessageA(tree, TVM_SELECTITEM, TVGN_CARET, (LPARAM)first), UpdateWindow(tree);
    CHECK(next(TVGN_FIRSTVISIBLE, NULL) == first && at(tree, 20, 1) == GetSysColor(GetFocus() == tree ? COLOR_HIGHLIGHT : COLOR_BTNFACE));
    DestroyWindow(tree);
}

/* The chosen row's colour lies behind the item's picture, also when it goes from side to side. */
static void picture_on_a_row(HWND parent)
{
    enum { RED = RGB(255, 0, 0) };
    HDC screen = GetDC(NULL), dc = CreateCompatibleDC(screen);
    HBITMAP red = CreateCompatibleBitmap(screen, 16, 16);
    HGDIOBJ before = SelectObject(dc, red);
    HBRUSH brush = CreateSolidBrush(RED);
    FillRect(dc, &(RECT){0, 0, 16, 16}, brush);
    SelectObject(dc, before), DeleteObject(brush), DeleteDC(dc), ReleaseDC(NULL, screen);
    HIMAGELIST images = ImageList_Create(16, 16, ILC_COLOR24, 1, 0);
    CHECK(ImageList_Add(images, red, NULL) == 0);
    tree = CreateWindowExA(0, WC_TREEVIEWA, "", WS_CHILD | WS_VISIBLE | TVS_FULLROWSELECT | TVS_SHOWSELALWAYS, 0, 0, 160, 100, parent, NULL, NULL, NULL);
    SendMessageA(tree, TVM_SETIMAGELIST, TVSIL_NORMAL, (LPARAM)images), SendMessageA(tree, TVM_SETITEMHEIGHT, 20, 0);
    SendMessageA(tree, TVM_SELECTITEM, TVGN_CARET, (LPARAM)add(TVI_ROOT, TVI_LAST, "one", 1)), UpdateWindow(tree);
    COLORREF row = GetSysColor(GetFocus() == tree ? COLOR_HIGHLIGHT : COLOR_BTNFACE);
    int seen = 0;
    for (int x = 0; x < 40; ++x) seen += at(tree, x, 10) == RED;
    CHECK(seen == 16 && at(tree, 150, 10) == row);
    DestroyWindow(tree), ImageList_Destroy(images), DeleteObject(red);
}

static UINT box_of(HTREEITEM item) { return (UINT)SendMessageA(tree, TVM_GETITEMSTATE, (WPARAM)item, TVIS_STATEIMAGEMASK) >> 12; }
/* TVS_CHECKBOXES, given after the window was made, as Microsoft tells programs to do. */
static void boxes(HWND parent)
{
    tree = CreateWindowExA(0, WC_TREEVIEWA, "", WS_CHILD | WS_VISIBLE, 0, 0, 160, 100, parent, NULL, NULL, NULL);
    SetWindowLongPtrA(tree, GWL_STYLE, GetWindowLongPtrA(tree, GWL_STYLE) | TVS_CHECKBOXES), SendMessageA(tree, TVM_SETITEMHEIGHT, 20, 0);
    HTREEITEM first = add(TVI_ROOT, TVI_LAST, "one", 1), second = add(TVI_ROOT, TVI_LAST, "two", 2);
    HIMAGELIST pictures = (HIMAGELIST)SendMessageA(tree, TVM_GETIMAGELIST, TVSIL_STATE, 0);
    CHECK(IsWindowVisible(tree) && pictures && ImageList_GetImageCount(pictures) == 3 && box_of(first) == 1 && box_of(second) == 1);
    TVITEMA tick = {.mask = TVIF_STATE, .hItem = second, .state = 2 << 12, .stateMask = TVIS_STATEIMAGEMASK};
    CHECK(SendMessageA(tree, TVM_SETITEMA, 0, (LPARAM)&tick) && box_of(second) == 2);
    UpdateWindow(tree);
    int differ = 0;
    for (int y = 0; y < 20; ++y) for (int x = 0; x < 15; ++x) differ += at(tree, x, y) != at(tree, x, y + 20);
    CHECK(differ > 4); /* the tick */
    clicks = 0;
    SendMessageA(tree, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(7, 10)), SendMessageA(tree, WM_LBUTTONUP, 0, MAKELPARAM(7, 10));
    CHECK(clicks == 1 && box_of(first) == 2 && next(TVGN_CARET, NULL) != second);
    SendMessageA(tree, TVM_SELECTITEM, TVGN_CARET, (LPARAM)second), SendMessageA(tree, WM_KEYDOWN, VK_SPACE, 1);
    CHECK(box_of(second) == 1 && box_of(first) == 2);
    SendMessageA(tree, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(25, 10)), SendMessageA(tree, WM_LBUTTONUP, 0, MAKELPARAM(25, 10));
    CHECK(box_of(first) == 2 && next(TVGN_CARET, NULL) == first); /* on the text it only chooses */
    DestroyWindow(tree), ImageList_Destroy(pictures);
}

static void progress(HWND parent)
{
    HWND bar = CreateWindowExA(0, PROGRESS_CLASSA, "", WS_CHILD | WS_VISIBLE | PBS_SMOOTH, 0, 0, 102, 12, parent, NULL, NULL, NULL);
    CHECK(bar && SendMessageA(bar, PBM_GETRANGE, 0, 0) == 100 && SendMessageA(bar, PBM_SETPOS, 50, 0) == 0 && SendMessageA(bar, PBM_GETPOS, 0, 0) == 50);
    UpdateWindow(bar);
    CHECK(at(bar, 25, 6) == GetSysColor(COLOR_HIGHLIGHT) && at(bar, 49, 6) == GetSysColor(COLOR_HIGHLIGHT) && at(bar, 52, 6) == GetSysColor(COLOR_3DFACE));
    CHECK(SendMessageA(bar, PBM_SETSTEP, 30, 0) == 10 && SendMessageA(bar, PBM_STEPIT, 0, 0) == 50 && SendMessageA(bar, PBM_STEPIT, 0, 0) == 80 && SendMessageA(bar, PBM_GETPOS, 0, 0) == 10);
    CHECK(SendMessageA(bar, PBM_DELTAPOS, 500, 0) == 10 && SendMessageA(bar, PBM_GETPOS, 0, 0) == 100);
    CHECK((DWORD)SendMessageA(bar, PBM_SETRANGE, 0, MAKELPARAM(10, 60)) == MAKELONG(0, 100) && SendMessageA(bar, PBM_GETPOS, 0, 0) == 60);
    PBRANGE range = {0, 0};
    SendMessageA(bar, PBM_SETRANGE32, (WPARAM)-5, 100000), SendMessageA(bar, PBM_GETRANGE, TRUE, (LPARAM)&range);
    CHECK(range.iLow == -5 && range.iHigh == 100000 && (COLORREF)SendMessageA(bar, PBM_SETBARCOLOR, 0, RGB(1, 2, 3)) == CLR_DEFAULT);
    SendMessageA(bar, PBM_SETPOS, 100000, 0), UpdateWindow(bar);
    CHECK(at(bar, 99, 6) == RGB(1, 2, 3));
    DestroyWindow(bar);
}

int main(void)
{
    WNDCLASSA info = {.lpfnWndProc = proc, .lpszClassName = "parent", .hbrBackground = (HBRUSH)(COLOR_WINDOW + 1)};
    RegisterClassA(&info);
    HWND parent = CreateWindowExA(0, "parent", "first", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 400, 300, NULL, NULL, NULL, NULL);
    items(parent);
    picture(parent);
    picture_on_a_row(parent);
    boxes(parent);
    progress(parent);
    DestroyWindow(parent);
    printf("%d failures\n", failures);
    return failures != 0;
}
