/* ToolbarWindow32: a row of buttons with pictures along an edge of a window. Not done: the player changing the bar, saving it, and the
 * system's own set of pictures (HINST_COMMCTRL), whose buttons stay without one. */
#include "window.h"

#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SPACE = 8 /* of a separator */, AROUND = 7 /* a picture */, TALLER = 6, ARROW = 12 };

typedef struct Bar {
    TBBUTTON *button;
    char **names; /* those of TB_ADDSTRING, and of buttons that came with a text */
    int *wide;    /* of a button, 0: as all are */
    int count, name_count, picture_count, indent;
    SIZE picture, size;
    HIMAGELIST pictures, own; /* own: made of the program's bitmaps */
    HFONT font;
    HWND tips, parent;
    int pressed, over, rows;
    bool on;
} Bar;

static const char *name_of(const Bar *bar, int index)
{
    INT_PTR name = bar->button[index].iString;
    return name >= 0 && name < bar->name_count ? bar->names[name] : "";
}
static int add_name(Bar *bar, const char *text)
{
    char **grown = realloc(bar->names, (size_t)(bar->name_count + 1) * sizeof *grown);
    if (!grown) return -1;
    bar->names = grown, grown[bar->name_count] = strdup(text);
    return bar->name_count++;
}
/* A list of texts, each with a zero, and one zero more; or a text of the program's resources that begins with the letter between them. */
static LRESULT add_names(Bar *bar, HINSTANCE instance, const char *text)
{
    char loaded[1024];
    int first = bar->name_count;
    if ((uintptr_t)text < 0x10000) {
        if (LoadStringA(instance, (UINT)(uintptr_t)text, loaded, sizeof loaded - 1) <= 0) return -1;
        const char between = loaded[0];
        for (char *part = loaded + 1; *part;) {
            char *end = strchr(part, between);
            if (end) *end = 0;
            add_name(bar, part);
            if (!end) break;
            part = end + 1;
        }
        return first;
    }
    for (; *text; text += strlen(text) + 1) add_name(bar, text);
    return first;
}

static SIZE text_size(HWND hwnd, const Bar *bar, const char *text)
{
    SIZE size = {0, 0};
    HDC dc = GetDC(hwnd);
    SelectObject(dc, bar->font ? (HGDIOBJ)bar->font : GetStockObject(DEFAULT_GUI_FONT));
    GetTextExtentPoint32A(dc, text, (int)strlen(text), &size);
    ReleaseDC(hwnd, dc);
    return size;
}

/* As large as its picture and its text need, but never smaller than the program said. */
static SIZE button_size(HWND hwnd, const Bar *bar)
{
    const bool beside = window_of(hwnd)->style & TBSTYLE_LIST;
    SIZE size = {bar->picture.cx + AROUND, bar->picture.cy + TALLER};
    SIZE widest = {0, 0};
    for (int i = 0; i < bar->count; ++i) {
        if (!*name_of(bar, i) || bar->button[i].fsStyle & TBSTYLE_SEP) continue;
        SIZE one = text_size(hwnd, bar, name_of(bar, i));
        widest = (SIZE){max(widest.cx, one.cx), max(widest.cy, one.cy)};
    }
    if (widest.cx) size = beside ? (SIZE){size.cx + widest.cx + 4, max(size.cy, widest.cy + TALLER)} : (SIZE){max(size.cx, widest.cx + AROUND), size.cy + widest.cy + 1};
    return (SIZE){max(size.cx, bar->size.cx), max(size.cy, bar->size.cy)};
}

static int button_width(HWND hwnd, const Bar *bar, int index, SIZE size)
{
    const TBBUTTON *button = &bar->button[index];
    if (button->fsState & TBSTATE_HIDDEN) return 0;
    if (button->fsStyle & TBSTYLE_SEP) return button->iBitmap > 0 ? button->iBitmap : SPACE;
    int width = bar->wide[index] ? bar->wide[index] : size.cx;
    if (button->fsStyle & TBSTYLE_AUTOSIZE && *name_of(bar, index)) {
        width = text_size(hwnd, bar, name_of(bar, index)).cx + AROUND;
        width = window_of(hwnd)->style & TBSTYLE_LIST ? width + bar->picture.cx + 4 : max(width, bar->picture.cx + AROUND);
    }
    return width + (button->fsStyle & TBSTYLE_DROPDOWN ? ARROW : 0);
}

/* The place of each button up to this one; false for a hidden one or none. */
static bool place_of(HWND hwnd, Bar *bar, int index, RECT *out)
{
    const Window *window = window_of(hwnd);
    SIZE size = button_size(hwnd, bar);
    int x = bar->indent, y = window->style & CCS_NODIVIDER ? 0 : 2;
    bar->rows = 1;
    for (int i = 0; i < bar->count; ++i) {
        int width = button_width(hwnd, bar, i, size);
        if (window->style & TBSTYLE_WRAPABLE && x > bar->indent && x + width > width_of(window) && !(bar->button[i].fsStyle & TBSTYLE_SEP)) x = bar->indent, y += size.cy, ++bar->rows;
        if (i == index) return *out = (RECT){x, y, x + width, y + size.cy}, width != 0;
        x += width;
        if (bar->button[i].fsState & TBSTATE_WRAP) x = bar->indent, y += size.cy, ++bar->rows;
    }
    return *out = (RECT){0, 0, x, y + size.cy}, false; /* what all of them need */
}

static void settle(HWND hwnd)
{
    Bar *bar = window_of(hwnd)->data;
    RECT all;
    place_of(hwnd, bar, bar->count, &all);
    kit_bar_place(hwnd, all.bottom + 2, false);
    if (window_of(hwnd)) InvalidateRect(hwnd, NULL, TRUE);
}

static int index_of(const Bar *bar, int command)
{
    for (int i = 0; i < bar->count; ++i) if (bar->button[i].idCommand == command && !(bar->button[i].fsStyle & TBSTYLE_SEP)) return i;
    return -1;
}

static int hit(HWND hwnd, Bar *bar, POINT at)
{
    RECT place;
    for (int i = 0; i < bar->count; ++i) if (!(bar->button[i].fsStyle & TBSTYLE_SEP) && place_of(hwnd, bar, i, &place) && PtInRect(&place, at)) return i;
    return -1;
}

static void draw_button(HWND hwnd, HDC dc, Bar *bar, int index)
{
    const TBBUTTON *button = &bar->button[index];
    const bool beside = window_of(hwnd)->style & TBSTYLE_LIST, flat = window_of(hwnd)->style & TBSTYLE_FLAT;
    const char *text = name_of(bar, index);
    RECT place;
    if (!place_of(hwnd, bar, index, &place)) return;
    if (button->fsStyle & TBSTYLE_SEP) {
        int middle = (place.left + place.right) / 2;
        if (flat) kit_fill(dc, middle - 1, place.top + 2, middle, place.bottom - 2, GetSysColor(COLOR_3DSHADOW)), kit_fill(dc, middle, place.top + 2, middle + 1, place.bottom - 2, GetSysColor(COLOR_3DHILIGHT));
        return;
    }
    const bool checked = button->fsState & TBSTATE_CHECKED, down = button->fsState & TBSTATE_PRESSED || (bar->pressed == index && bar->on), able = button->fsState & TBSTATE_ENABLED;
    if (checked && !down) kit_fill(dc, place.left, place.top, place.right, place.bottom, GetSysColor(COLOR_3DLIGHT));
    if (down || checked) DrawEdge(dc, &place, flat ? BDR_SUNKENOUTER : EDGE_SUNKEN, BF_RECT);
    else if (!flat || (bar->over == index && able)) DrawEdge(dc, &place, flat ? BDR_RAISEDINNER : EDGE_RAISED, BF_RECT);
    if (down || checked) OffsetRect(&place, 1, 1);
    if (button->fsStyle & TBSTYLE_DROPDOWN) {
        RECT arrow = {place.right - ARROW, place.top + 2, place.right - 2, place.bottom - 2};
        place.right -= ARROW;
        for (int i = 0; i < 3; ++i) kit_fill(dc, arrow.left + 2 + i, (arrow.top + arrow.bottom) / 2 + i, arrow.left + 7 - i, (arrow.top + arrow.bottom) / 2 + i + 1, 0);
    }
    int x = *text && beside ? place.left + 3 : (place.left + place.right - bar->picture.cx) / 2, y = *text && !beside ? place.top + 3 : (place.top + place.bottom - bar->picture.cy) / 2;
    if (bar->pictures && button->iBitmap >= 0) ImageList_Draw(bar->pictures, button->iBitmap, dc, x, y, able ? ILD_TRANSPARENT : ILD_BLEND50);
    if (!*text) return;
    RECT words = beside ? (RECT){x + bar->picture.cx + 2, place.top, place.right, place.bottom} : (RECT){place.left, y + bar->picture.cy, place.right, place.bottom - 1};
    if (!able) {
        RECT light = words;
        OffsetRect(&light, 1, 1), SetTextColor(dc, GetSysColor(COLOR_3DHILIGHT)), DrawTextA(dc, text, -1, &light, (beside ? DT_LEFT : DT_CENTER) | DT_SINGLELINE | DT_VCENTER);
    }
    SetTextColor(dc, GetSysColor(able ? COLOR_BTNTEXT : COLOR_3DSHADOW));
    DrawTextA(dc, text, -1, &words, (beside ? DT_LEFT : DT_CENTER) | DT_SINGLELINE | DT_VCENTER);
}

static void paint(HWND hwnd)
{
    PAINTSTRUCT area;
    HDC dc = BeginPaint(hwnd, &area);
    const Window *window = window_of(hwnd);
    Bar *bar = window->data;
    kit_fill(dc, 0, 0, width_of(window), height_of(window), GetSysColor(COLOR_3DFACE));
    if (!(window->style & CCS_NODIVIDER)) kit_fill(dc, 0, 0, width_of(window), 1, GetSysColor(COLOR_3DSHADOW)), kit_fill(dc, 0, 1, width_of(window), 2, GetSysColor(COLOR_3DHILIGHT));
    SelectObject(dc, bar->font ? (HGDIOBJ)bar->font : GetStockObject(DEFAULT_GUI_FONT));
    SetBkMode(dc, TRANSPARENT);
    for (int i = 0; i < bar->count; ++i) draw_button(hwnd, dc, bar, i);
    EndPaint(hwnd, &area);
}

static bool insert(HWND hwnd, Bar *bar, int at, const TBBUTTON *from, bool wide)
{
    TBBUTTON *grown = realloc(bar->button, (size_t)(bar->count + 1) * sizeof *grown);
    if (grown) bar->button = grown;
    int *widths = realloc(bar->wide, (size_t)(bar->count + 1) * sizeof *widths);
    if (widths) bar->wide = widths;
    if (!grown || !widths) return false;
    at = max(0, min(at, bar->count));
    memmove(&grown[at + 1], &grown[at], (size_t)(bar->count - at) * sizeof *grown), memmove(&widths[at + 1], &widths[at], (size_t)(bar->count - at) * sizeof *widths);
    grown[at] = *from, widths[at] = 0, ++bar->count;
    if (from->iString > 0xffff) { /* a text, not the number of one */
        char *narrow = wide ? kit_narrow((const WCHAR *)from->iString, -1) : NULL;
        grown[at].iString = add_name(bar, narrow ? narrow : (const char *)from->iString);
        kit_narrow_free(narrow);
    }
    InvalidateRect(hwnd, NULL, TRUE);
    return true;
}

static bool remove_button(HWND hwnd, Bar *bar, int at)
{
    if (at < 0 || at >= bar->count) return false;
    --bar->count;
    memmove(&bar->button[at], &bar->button[at + 1], (size_t)(bar->count - at) * sizeof *bar->button), memmove(&bar->wide[at], &bar->wide[at + 1], (size_t)(bar->count - at) * sizeof *bar->wide);
    bar->pressed = bar->over = -1;
    InvalidateRect(hwnd, NULL, TRUE);
    return true;
}

/* Returns the number of its first picture. */
static LRESULT add_pictures(HWND hwnd, Bar *bar, int count, const TBADDBITMAP *from)
{
    static bool told;
    int first = bar->picture_count;
    if (from->hInst == HINST_COMMCTRL) {
        if (!told) fprintf(stderr, "tool bar: Windows' own pictures for buttons are not here; these buttons stay without one\n");
        told = true;
        return first;
    }
    HBITMAP bitmap = from->hInst ? LoadBitmapA(from->hInst, (LPCSTR)from->nID) : (HBITMAP)from->nID;
    BITMAP about;
    if (!bitmap || !GetObjectA(bitmap, sizeof about, &about)) return -1;
    if (!bar->own) bar->own = bar->pictures = ImageList_Create(bar->picture.cx, bar->picture.cy, ILC_COLOR24 | ILC_MASK, max(count, 1), 4);
    /* The kit's list takes a copy with the face of a button, 192 192 192 in the picture, left out. */
    HDC screen = GetDC(hwnd), source = CreateCompatibleDC(screen), target = CreateCompatibleDC(screen);
    int fits = max(about.bmWidth / max(bar->picture.cx, 1), 1);
    HBITMAP copy = CreateCompatibleBitmap(screen, fits * bar->picture.cx, bar->picture.cy);
    HGDIOBJ old_source = SelectObject(source, bitmap), old_target = SelectObject(target, copy);
    kit_fill(target, 0, 0, fits * bar->picture.cx, bar->picture.cy, RGB(192, 192, 192));
    BitBlt(target, 0, 0, min(about.bmWidth, fits * bar->picture.cx), min(about.bmHeight, bar->picture.cy), source, 0, 0, SRCCOPY);
    SelectObject(source, old_source), SelectObject(target, old_target);
    DeleteDC(source), DeleteDC(target), ReleaseDC(hwnd, screen);
    ImageList_AddMasked(bar->own, copy, RGB(192, 192, 192));
    DeleteObject(copy);
    if (from->hInst) DeleteObject(bitmap);
    bar->picture_count = ImageList_GetImageCount(bar->own);
    InvalidateRect(hwnd, NULL, TRUE);
    return first;
}

static bool change_state(HWND hwnd, Bar *bar, int command, BYTE bit, bool on)
{
    int index = index_of(bar, command);
    if (index < 0) return false;
    TBBUTTON *button = &bar->button[index];
    if (bit == TBSTATE_CHECKED && on && button->fsStyle & TBSTYLE_GROUP) { /* the others of its group come up */
        for (int step = -1; step <= 1; step += 2) {
            for (int i = index + step; i >= 0 && i < bar->count && bar->button[i].fsStyle & TBSTYLE_GROUP && !(bar->button[i].fsStyle & TBSTYLE_SEP); i += step) bar->button[i].fsState &= (BYTE)~TBSTATE_CHECKED;
        }
    }
    button->fsState = (BYTE)(on ? button->fsState | bit : button->fsState & ~bit);
    InvalidateRect(hwnd, NULL, TRUE);
    return true;
}

static void click(HWND hwnd, Bar *bar, int index)
{
    const TBBUTTON button = bar->button[index];
    if (button.fsStyle & TBSTYLE_CHECK) {
        const bool checked = button.fsState & TBSTATE_CHECKED;
        if (!checked || !(button.fsStyle & TBSTYLE_GROUP)) change_state(hwnd, bar, button.idCommand, TBSTATE_CHECKED, !checked);
    }
    SendMessageA(bar->parent, WM_COMMAND, MAKEWPARAM(button.idCommand, 0), (LPARAM)hwnd);
}

static void mouse(HWND hwnd, Bar *bar, UINT message, POINT at)
{
    int now = hit(hwnd, bar, at), before = bar->pressed;
    if (message == WM_MOUSELEAVE) now = -1;
    if (now >= 0 && !(bar->button[now].fsState & TBSTATE_ENABLED)) now = -1;
    if (message == WM_LBUTTONDOWN && now >= 0) {
        RECT place;
        place_of(hwnd, bar, now, &place);
        if (bar->button[now].fsStyle & TBSTYLE_DROPDOWN && at.x >= place.right - ARROW) {
            NMTOOLBARA about = {.hdr = {hwnd, (UINT_PTR)window_of(hwnd)->id, TBN_DROPDOWN}, .iItem = bar->button[now].idCommand};
            SendMessageA(bar->parent, WM_NOTIFY, about.hdr.idFrom, (LPARAM)&about);
            return;
        }
        bar->pressed = now, bar->on = true;
        SetCapture(hwnd);
    }
    if (message == WM_LBUTTONUP && before >= 0) {
        bar->pressed = -1;
        ReleaseCapture();
        InvalidateRect(hwnd, NULL, TRUE);
        if (now == before) click(hwnd, bar, now);
        return;
    }
    if (now != bar->over || bar->on != (now == bar->pressed)) InvalidateRect(hwnd, NULL, TRUE);
    bar->over = now, bar->on = now == bar->pressed;
    if (message == WM_MOUSEMOVE) TrackMouseEvent(&(TRACKMOUSEEVENT){sizeof(TRACKMOUSEEVENT), TME_LEAVE, hwnd, 0});
}

static void forget(Window *window)
{
    Bar *bar = window->data;
    for (int i = 0; i < bar->name_count; ++i) free(bar->names[i]);
    if (bar->own) ImageList_Destroy(bar->own);
    free(bar->names), free(bar->wide), free(bar->button), free(bar), window->data = NULL;
}

static LRESULT state_message(HWND hwnd, Bar *bar, UINT message, WPARAM wparam, LPARAM lparam)
{
    static const BYTE bits[] = {TBSTATE_ENABLED, TBSTATE_CHECKED, TBSTATE_PRESSED, TBSTATE_HIDDEN, TBSTATE_INDETERMINATE};
    int index = index_of(bar, (int)wparam);
    if (message >= TB_ENABLEBUTTON && message <= TB_INDETERMINATE) return change_state(hwnd, bar, (int)wparam, bits[message - TB_ENABLEBUTTON], LOWORD(lparam));
    if (message >= TB_ISBUTTONENABLED && message <= TB_ISBUTTONINDETERMINATE) return index < 0 ? -1 : (bar->button[index].fsState & bits[message - TB_ISBUTTONENABLED]) != 0;
    if (index < 0) return message == TB_SETSTATE ? FALSE : -1;
    if (message == TB_SETSTATE) return bar->button[index].fsState = (BYTE)lparam, InvalidateRect(hwnd, NULL, TRUE), TRUE;
    return bar->button[index].fsState;
}

LRESULT CALLBACK kit_tool_bar_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    Window *window = window_of(hwnd);
    if (message == WM_NCCREATE) {
        Bar *made = window->data = calloc(1, sizeof *made);
        if (made) *made = (Bar){.picture = {16, 15}, .pressed = -1, .over = -1, .rows = 1, .parent = window->parent};
        return made != NULL;
    }
    Bar *bar = window ? window->data : NULL;
    if (!bar) return DefWindowProcA(hwnd, message, wparam, lparam);
    const POINT at = {(SHORT)LOWORD(lparam), (SHORT)HIWORD(lparam)};
    int index = (int)wparam;
    LRESULT before;
    const char *text;
    char *narrow;
    RECT place;
    SIZE size;
    switch (message) {
    case WM_CREATE: case WM_SIZE: case TB_AUTOSIZE: settle(hwnd); return 0;
    case WM_NCDESTROY: forget(window); return 0;
    case WM_PAINT: paint(hwnd); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_SETFONT: bar->font = (HFONT)wparam; settle(hwnd); return 0;
    case WM_GETFONT: return (LRESULT)bar->font;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: mouse(hwnd, bar, WM_LBUTTONDOWN, at); return 0;
    case WM_MOUSEMOVE: case WM_LBUTTONUP: case WM_MOUSELEAVE: mouse(hwnd, bar, message, at); return 0;
    case TB_BUTTONSTRUCTSIZE: return 0; /* there is one kind of it here */
    case TB_ADDBUTTONSA: case TB_ADDBUTTONSW:
        for (UINT i = 0; i < wparam; ++i) if (!insert(hwnd, bar, bar->count, &((const TBBUTTON *)lparam)[i], message == TB_ADDBUTTONSW)) return FALSE;
        settle(hwnd);
        return TRUE;
    case TB_INSERTBUTTONA: case TB_INSERTBUTTONW: return insert(hwnd, bar, index, (const TBBUTTON *)lparam, message == TB_INSERTBUTTONW);
    case TB_DELETEBUTTON: return remove_button(hwnd, bar, index);
    case TB_GETBUTTON:
        if (index < 0 || index >= bar->count || !lparam) return FALSE;
        return *(TBBUTTON *)lparam = bar->button[index], TRUE;
    case TB_BUTTONCOUNT: return bar->count;
    case TB_COMMANDTOINDEX: return index_of(bar, index);
    case TB_ADDBITMAP: return add_pictures(hwnd, bar, index, (const TBADDBITMAP *)lparam);
    case TB_ADDSTRINGA: before = add_names(bar, (HINSTANCE)wparam, (const char *)lparam); settle(hwnd); return before;
    case TB_ADDSTRINGW:
        if ((uintptr_t)lparam < 0x10000) return add_names(bar, (HINSTANCE)wparam, (const char *)lparam);
        before = bar->name_count;
        for (const WCHAR *from = (const WCHAR *)lparam; *from;) {
            add_name(bar, narrow = kit_narrow(from, -1)), kit_narrow_free(narrow);
            while (*from++) {}
        }
        settle(hwnd);
        return before;
    case TB_GETBUTTONTEXTA: case TB_GETBUTTONTEXTW:
        if ((index = index_of(bar, index)) < 0) return -1;
        text = name_of(bar, index);
        if (lparam && message == TB_GETBUTTONTEXTA) memcpy((char *)lparam, text, strlen(text) + 1);
        else if (lparam) kit_wide_copy(text, (WCHAR *)lparam, (int)strlen(text) + 1);
        return (LRESULT)strlen(text);
    case TB_GETITEMRECT: return index >= 0 && index < bar->count && lparam && place_of(hwnd, bar, index, (RECT *)lparam);
    case TB_GETRECT: return (index = index_of(bar, index)) >= 0 && lparam && place_of(hwnd, bar, index, (RECT *)lparam);
    case TB_SETBUTTONSIZE: bar->size = (SIZE){LOWORD(lparam), HIWORD(lparam)}; settle(hwnd); return TRUE;
    case TB_GETBUTTONSIZE: size = button_size(hwnd, bar); return MAKELONG(size.cx, size.cy);
    case TB_SETBITMAPSIZE:
        if (bar->own) return FALSE; /* before the first picture only */
        bar->picture = (SIZE){LOWORD(lparam), HIWORD(lparam)};
        return TRUE;
    case TB_SETIMAGELIST:
        before = (LRESULT)(bar->pictures == bar->own ? NULL : bar->pictures), bar->pictures = (HIMAGELIST)lparam;
        if (bar->pictures) ImageList_GetIconSize(bar->pictures, (int *)&bar->picture.cx, (int *)&bar->picture.cy);
        settle(hwnd);
        return before;
    case TB_GETIMAGELIST: return (LRESULT)(bar->pictures == bar->own ? NULL : bar->pictures);
    case TB_GETTOOLTIPS: return (LRESULT)bar->tips;
    case TB_SETTOOLTIPS: bar->tips = (HWND)wparam; return 0;
    case TB_SETPARENT: before = (LRESULT)bar->parent, bar->parent = (HWND)wparam; return before;
    case TB_GETROWS: place_of(hwnd, bar, bar->count, &place); return bar->rows;
    case TB_SETINDENT: bar->indent = index; InvalidateRect(hwnd, NULL, TRUE); return TRUE;
    case TB_SETCMDID:
        if (index < 0 || index >= bar->count) return FALSE;
        return bar->button[index].idCommand = (int)lparam, TRUE;
    case TB_CHANGEBITMAP: case TB_GETBITMAP:
        if ((index = index_of(bar, index)) < 0) return 0;
        if (message == TB_GETBITMAP) return bar->button[index].iBitmap;
        return bar->button[index].iBitmap = LOWORD(lparam), InvalidateRect(hwnd, NULL, TRUE), TRUE;
    case TB_HITTEST: return lparam ? hit(hwnd, bar, *(const POINT *)lparam) : -1;
    default:
        if (message >= TB_ENABLEBUTTON && message <= TB_GETSTATE) return state_message(hwnd, bar, message, wparam, lparam);
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

HWND WINAPI CreateToolbarEx(HWND parent, DWORD style, UINT id, int pictures, HINSTANCE instance, UINT_PTR bitmap, LPCTBBUTTON buttons, int count,
                            int button_width_, int button_height, int picture_width, int picture_height, UINT struct_size)
{
    HWND made = CreateWindowExA(0, TOOLBARCLASSNAMEA, NULL, style | WS_CHILD, 0, 0, 0, 0, parent, (HMENU)(UINT_PTR)id, NULL, NULL);
    const TBADDBITMAP from = {instance, bitmap};
    if (!made) return NULL;
    SendMessageA(made, TB_BUTTONSTRUCTSIZE, struct_size, 0);
    if (picture_width > 0 && picture_height > 0) SendMessageA(made, TB_SETBITMAPSIZE, 0, MAKELPARAM(picture_width, picture_height));
    if (button_width_ > 0 && button_height > 0) SendMessageA(made, TB_SETBUTTONSIZE, 0, MAKELPARAM(button_width_, button_height));
    if (bitmap || instance == HINST_COMMCTRL) SendMessageA(made, TB_ADDBITMAP, (WPARAM)pictures, (LPARAM)&from);
    if (count > 0 && buttons) SendMessageA(made, TB_ADDBUTTONSA, (WPARAM)count, (LPARAM)buttons);
    return made;
}
