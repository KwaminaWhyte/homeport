/* SysTreeView32: items below items, that open and close, with one that is chosen. Changing a text in place, pictures to drag
 * and a bar to scroll across are not done. */
#include "list.h"
#include "tree.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { BAR = 17, BUTTON = 9, GAP = 3, ROOM = 2 /* on both sides of a text */, INDENT = 19, FAR_ENOUGH = 4 };

Tree *kit_tree_of(HWND hwnd)
{
    Window *window = window_of(hwnd);
    return window ? window->data : NULL;
}

/* The style may come after the window, but before its items. The boxes are the program's to destroy, as Windows says. */
static bool with_boxes(HWND hwnd)
{
    Tree *tree = kit_tree_of(hwnd);
    if (!(window_of(hwnd)->style & TVS_CHECKBOXES)) return false;
    if (!tree->states) tree->states = kit_list_boxes(1);
    return true;
}
static void switch_box(HWND hwnd, HTREEITEM item)
{
    Node *node = kit_tree_node(kit_tree_of(hwnd), item);
    const UINT box = node ? (node->state & TVIS_STATEIMAGEMASK) >> 12 : 0;
    if (!box || !with_boxes(hwnd)) return;
    const UINT kinds = (UINT)max(ImageList_GetImageCount(kit_tree_of(hwnd)->states) - 1, 1);
    node->state = (node->state & ~(UINT)TVIS_STATEIMAGEMASK) | (box % kinds + 1) << 12;
    kit_tree_changed(hwnd);
}

void kit_tree_changed(HWND hwnd) { InvalidateRect(hwnd, NULL, TRUE); }

static bool has_style(HWND hwnd, DWORD style) { return (window_of(hwnd)->style & style) != 0; }

/* Telling the program */

static LRESULT send_notice(HWND hwnd, UINT code, void *data)
{
    const Window *window = window_of(hwnd);
    bool named = code <= TVN_FIRST - 1 && code >= TVN_FIRST - 11; /* these come in two kinds */
    *(NMHDR *)data = (NMHDR){hwnd, (UINT_PTR)window->id, named && ((Tree *)window->data)->wide ? code - TVN_WIDE : code};
    return SendMessageA(window->parent, WM_NOTIFY, (WPARAM)window->id, (LPARAM)data);
}
static LRESULT plain_notice(HWND hwnd, UINT code)
{
    NMHDR about;
    return send_notice(hwnd, code, &about);
}

static TVITEMA about_item(const Node *node)
{
    TVITEMA item = {.mask = TVIF_HANDLE | TVIF_PARAM | TVIF_STATE};
    if (!node) return (TVITEMA){0};
    item.hItem = node->handle, item.state = node->state, item.stateMask = ~0u, item.lParam = node->data;
    item.iImage = node->image, item.iSelectedImage = node->chosen_image, item.cChildren = node->first != NULL;
    return item;
}

LRESULT kit_tree_notify(HWND hwnd, UINT code, UINT action, const Node *old, const Node *now, POINT point)
{
    NMTREEVIEWA about = {.action = action, .itemOld = about_item(old), .itemNew = about_item(now), .ptDrag = point};
    return send_notice(hwnd, code, &about);
}

void kit_tree_ask(HWND hwnd, Node *node, TVITEMA *item)
{
    WCHAR wide[TEXT_ROOM] = {0};
    char *room = item->pszText;
    bool letters = kit_tree_of(hwnd)->wide;
    HTREEITEM handle = node->handle;
    NMTVDISPINFOA about = {.item = *item};
    about.item.hItem = handle, about.item.lParam = node->data, about.item.state = node->state;
    if (letters) about.item.pszText = (char *)wide;
    send_notice(hwnd, TVN_GETDISPINFOA, &about);
    item->iImage = about.item.iImage, item->iSelectedImage = about.item.iSelectedImage, item->cChildren = about.item.cChildren;
    if (!(item->mask & TVIF_TEXT)) return;
    char *narrow = letters && about.item.pszText ? kit_narrow((const WCHAR *)(void *)about.item.pszText, -1) : NULL;
    const char *text = letters ? narrow : about.item.pszText; /* its own buffer, or ours */
    if (text && text != room) snprintf(room, TEXT_ROOM, "%s", text);
    kit_narrow_free(narrow);
    Tree *tree = kit_tree_of(hwnd);
    if (about.item.mask & 0x1000 /* TVIF_DI_SETITEM */ && tree && kit_tree_node(tree, handle) == node && !node->text) node->text = strdup(room);
}

/* Where things are */

static int font_height(HWND hwnd)
{
    TEXTMETRICA font = {.tmHeight = 13};
    HDC dc = GetDC(hwnd);
    SelectObject(dc, window_of(hwnd)->font ? (HGDIOBJ)window_of(hwnd)->font : GetStockObject(SYSTEM_FONT));
    GetTextMetricsA(dc, &font);
    ReleaseDC(hwnd, dc);
    return font.tmHeight;
}

static SIZE picture_size(HIMAGELIST list)
{
    int width = 0, height = 0;
    if (list) ImageList_GetIconSize(list, &width, &height);
    return (SIZE){width, height};
}

static int row_height(HWND hwnd)
{
    const Tree *tree = kit_tree_of(hwnd);
    int high = tree->tall ? tree->tall : max(font_height(hwnd) + 3, max(picture_size(tree->images).cy, picture_size(tree->states).cy));
    return max(has_style(hwnd, TVS_NONEVENHEIGHT) || tree->tall ? high : (high + 1) & ~1, 1);
}

static int fitting(HWND hwnd, int high) { return max(height_of(window_of(hwnd)) / high, 1); }

typedef struct Places { int state, picture, text, end; } Places; /* the left sides, and the right one of the text */

/* The text is in a buffer of TEXT_ROOM when the program is asked for it. */
static Places places_of(HWND hwnd, HDC dc, const Node *node, const char *text)
{
    const Tree *tree = kit_tree_of(hwnd);
    int level = has_style(hwnd, TVS_LINESATROOT) && has_style(hwnd, TVS_HASLINES | TVS_HASBUTTONS);
    SIZE size = {0, 0};
    for (const Node *at = node->parent; at != &tree->root; at = at->parent) ++level;
    Places out = {.state = level * tree->indent};
    out.picture = out.state + (node->state & TVIS_STATEIMAGEMASK ? picture_size(tree->states).cx : 0);
    out.text = out.picture + (tree->images ? picture_size(tree->images).cx + GAP : 0);
    GetTextExtentPoint32A(dc, text, (int)strlen(text), &size);
    out.end = out.text + size.cx + 2 * ROOM;
    return out;
}

static HDC open_dc(HWND hwnd)
{
    HDC dc = GetDC(hwnd);
    SelectObject(dc, window_of(hwnd)->font ? (HGDIOBJ)window_of(hwnd)->font : GetStockObject(SYSTEM_FONT));
    return dc;
}

static Places measured(HWND hwnd, const Node *node)
{
    char room[TEXT_ROOM] = "";
    TVITEMA item = {.mask = TVIF_TEXT, .hItem = node->handle, .pszText = room, .cchTextMax = TEXT_ROOM};
    kit_tree_get(hwnd, &item);
    HDC dc = open_dc(hwnd);
    Places places = places_of(hwnd, dc, node, room);
    ReleaseDC(hwnd, dc);
    return places;
}

static bool has_button(HWND hwnd, const Node *node)
{
    TVITEMA item = {.mask = TVIF_CHILDREN, .hItem = node->handle};
    bool at_root = node->parent == &kit_tree_of(hwnd)->root;
    return has_style(hwnd, TVS_HASBUTTONS) && (!at_root || has_style(hwnd, TVS_LINESATROOT)) && kit_tree_get(hwnd, &item) && item.cChildren;
}

static RECT slider(HWND hwnd, int high)
{
    const Tree *tree = kit_tree_of(hwnd);
    int fit = fitting(hwnd, high), rows = kit_tree_rows(tree), width = width_of(window_of(hwnd)), length = height_of(window_of(hwnd));
    if (rows <= fit) return (RECT){0, 0, 0, 0};
    int size = max(length * fit / rows, 8), y = (length - size) * tree->top / (rows - fit);
    return (RECT){width - BAR, y, width, y + size};
}

static void scroll_to(HWND hwnd, int top)
{
    Tree *tree = kit_tree_of(hwnd);
    tree->top = max(min(top, kit_tree_rows(tree) - fitting(hwnd, row_height(hwnd))), 0);
    kit_tree_changed(hwnd);
}

static HTREEITEM hit(HWND hwnd, POINT at, UINT *flags)
{
    Tree *tree = kit_tree_of(hwnd);
    const Window *window = window_of(hwnd);
    *flags = (at.y < 0 ? TVHT_ABOVE : at.y >= height_of(window) ? TVHT_BELOW : 0) | (at.x < 0 ? TVHT_TOLEFT : at.x >= width_of(window) ? TVHT_TORIGHT : 0);
    if (*flags) return NULL;
    Node *node = kit_tree_at_row(tree, tree->top + at.y / row_height(hwnd));
    *flags = TVHT_NOWHERE;
    if (!node) return NULL;
    HTREEITEM handle = node->handle;
    Places places = measured(hwnd, node);
    if (at.x >= places.end) *flags = TVHT_ONITEMRIGHT;
    else if (at.x >= places.text) *flags = TVHT_ONITEMLABEL;
    else if (at.x >= places.picture) *flags = TVHT_ONITEMICON;
    else if (at.x >= places.state) *flags = TVHT_ONITEMSTATEICON;
    else *flags = at.x >= places.state - tree->indent && has_button(hwnd, node) ? TVHT_ONITEMBUTTON : TVHT_ONITEMINDENT;
    return handle;
}

/* Opening, closing and choosing */

static bool expand(HWND hwnd, HTREEITEM handle, UINT how, bool by_player)
{
    Tree *tree = kit_tree_of(hwnd);
    Node *node = kit_tree_node(tree, handle);
    if (!node || !node->parent) return false;
    bool open = (node->state & TVIS_EXPANDED) != 0, reset = (how & TVE_COLLAPSERESET) != 0;
    UINT action = (how & TVE_TOGGLE) == TVE_TOGGLE ? open ? TVE_COLLAPSE : TVE_EXPAND : how & TVE_TOGGLE;
    TVITEMA item = {.mask = TVIF_CHILDREN, .hItem = handle};
    if (!action || (action == TVE_EXPAND) == open || !kit_tree_get(hwnd, &item) || !item.cChildren) return false;
    bool tell = by_player || !(node->state & TVIS_EXPANDEDONCE);
    if (tell && kit_tree_notify(hwnd, TVN_ITEMEXPANDINGA, action, NULL, node, (POINT){0, 0})) return false;
    tree = kit_tree_of(hwnd), node = tree ? kit_tree_node(tree, handle) : NULL; /* a program makes the items below it only now */
    if (!node) return false;
    if (action == TVE_COLLAPSE) {
        node->state &= ~(UINT)TVIS_EXPANDED;
        if (tree->caret && tree->caret != node && kit_tree_below(tree->caret, node)) kit_tree_select(hwnd, node, TVC_UNKNOWN);
    } else if (node->first) node->state |= TVIS_EXPANDED | TVIS_EXPANDEDONCE;
    else return false;
    if (!kit_tree_of(hwnd)) return true;
    kit_tree_changed(hwnd);
    node = kit_tree_node(tree, handle);
    if (tell && node) kit_tree_notify(hwnd, TVN_ITEMEXPANDEDA, action, NULL, node, (POINT){0, 0});
    if (reset && action == TVE_COLLAPSE) {
        while ((tree = kit_tree_of(hwnd)) && (node = kit_tree_node(tree, handle)) && node->first) kit_tree_delete(hwnd, node->first->handle);
        if (node) node->state &= ~(UINT)TVIS_EXPANDEDONCE;
    }
    if (kit_tree_of(hwnd)) scroll_to(hwnd, kit_tree_of(hwnd)->top);
    return true;
}

static bool show(HWND hwnd, HTREEITEM handle)
{
    for (;;) { /* what is above it, the outermost first */
        Tree *tree = kit_tree_of(hwnd);
        Node *node = tree ? kit_tree_node(tree, handle) : NULL, *closed = NULL;
        if (!node || !node->parent) return false;
        for (Node *at = node->parent; at->parent; at = at->parent) if (!(at->state & TVIS_EXPANDED)) closed = at;
        if (!closed || !expand(hwnd, closed->handle, TVE_EXPAND, false)) break;
    }
    Tree *tree = kit_tree_of(hwnd);
    Node *node = tree ? kit_tree_node(tree, handle) : NULL;
    int row = node ? kit_tree_row(tree, node) : -1, fit = row < 0 ? 1 : fitting(hwnd, row_height(hwnd));
    if (row >= 0) scroll_to(hwnd, max(min(tree->top, row), row - fit + 1));
    return row >= 0;
}

bool kit_tree_select(HWND hwnd, Node *node, UINT action)
{
    Tree *tree = kit_tree_of(hwnd);
    HTREEITEM handle = node ? node->handle : NULL, before = tree->caret ? tree->caret->handle : NULL;
    if (tree->caret == node) return !node || show(hwnd, handle);
    if (kit_tree_notify(hwnd, TVN_SELCHANGINGA, action, tree->caret, node, (POINT){0, 0})) return false;
    if (!(tree = kit_tree_of(hwnd)) || (handle && !(node = kit_tree_node(tree, handle)))) return false;
    if (tree->caret) tree->caret->state &= ~(UINT)TVIS_SELECTED;
    tree->caret = node;
    if (node) node->state |= TVIS_SELECTED, show(hwnd, handle);
    if (!(tree = kit_tree_of(hwnd))) return true;
    kit_tree_changed(hwnd);
    kit_tree_notify(hwnd, TVN_SELCHANGEDA, action, before ? kit_tree_node(tree, before) : NULL, handle ? kit_tree_node(tree, handle) : NULL, (POINT){0, 0});
    return true;
}

/* The picture */

static void dots(HDC dc, int x, int y, int length, bool down)
{
    COLORREF color = GetSysColor(COLOR_GRAYTEXT);
    for (int i = (x + y) & 1; i < length; i += 2) SetPixel(dc, down ? x : x + i, down ? y + i : y, color);
}

static void draw_lines(HWND hwnd, HDC dc, const Node *node, int y, int high)
{
    const Tree *tree = kit_tree_of(hwnd);
    bool at_root = has_style(hwnd, TVS_LINESATROOT);
    int level = at_root;
    for (const Node *at = node->parent; at != &tree->root; at = at->parent) ++level;
    int x = (level - 1) * tree->indent + tree->indent / 2, middle = y + high / 2;
    if (level < 1) return;
    bool above = node->before || node->parent != &tree->root;
    dots(dc, x, above ? y : middle, (node->after ? y + high : middle + 1) - (above ? y : middle), true);
    dots(dc, x, middle, tree->indent - tree->indent / 2, false);
    for (const Node *at = node->parent; (x -= tree->indent) >= 0 && at != &tree->root; at = at->parent) if (at->after) dots(dc, x, y, high, true);
}

static void draw_button(HDC dc, int x, int y, bool open)
{
    int middle = BUTTON / 2;
    kit_fill(dc, x, y, x + BUTTON, y + BUTTON, GetSysColor(COLOR_GRAYTEXT));
    kit_fill(dc, x + 1, y + 1, x + BUTTON - 1, y + BUTTON - 1, GetSysColor(COLOR_WINDOW));
    kit_fill(dc, x + 2, y + middle, x + BUTTON - 2, y + middle + 1, GetSysColor(COLOR_WINDOWTEXT));
    if (!open) kit_fill(dc, x + middle, y + 2, x + middle + 1, y + BUTTON - 2, GetSysColor(COLOR_WINDOWTEXT));
}

static void draw_item(HWND hwnd, HDC dc, HTREEITEM handle, int y, int high, HFONT bold)
{
    char text[TEXT_ROOM] = "";
    TVITEMA item = {.mask = TVIF_TEXT | TVIF_IMAGE | TVIF_SELECTEDIMAGE | TVIF_CHILDREN, .hItem = handle, .pszText = text, .cchTextMax = TEXT_ROOM};
    if (!kit_tree_get(hwnd, &item)) return;
    const Tree *tree = kit_tree_of(hwnd);
    const Node *node = kit_tree_node(kit_tree_of(hwnd), handle);
    HGDIOBJ before = bold && node->state & TVIS_BOLD ? SelectObject(dc, bold) : NULL;
    Places at = places_of(hwnd, dc, node, text);
    bool focused = GetFocus() == hwnd, chosen = node == tree->drop || node->state & TVIS_DROPHILITED || (node == tree->caret && (focused || has_style(hwnd, TVS_SHOWSELALWAYS)));
    bool strong = chosen && (focused || node == tree->drop);
    bool whole_row = has_style(hwnd, TVS_FULLROWSELECT) && !has_style(hwnd, TVS_HASLINES);
    if (chosen) kit_fill(dc, whole_row ? 0 : at.text, y, whole_row ? width_of(window_of(hwnd)) : at.end, y + high, GetSysColor(strong ? COLOR_HIGHLIGHT : COLOR_BTNFACE));
    if (has_style(hwnd, TVS_HASLINES)) draw_lines(hwnd, dc, node, y, high);
    if (has_style(hwnd, TVS_HASBUTTONS) && item.cChildren && (node->parent != &tree->root || has_style(hwnd, TVS_LINESATROOT)))
        draw_button(dc, at.state - tree->indent + (tree->indent - BUTTON) / 2, y + (high - BUTTON) / 2, (node->state & TVIS_EXPANDED) != 0);
    if (node->state & TVIS_STATEIMAGEMASK && tree->states) ImageList_Draw(tree->states, (int)((node->state & TVIS_STATEIMAGEMASK) >> 12), dc, at.state, y + (high - picture_size(tree->states).cy) / 2, ILD_TRANSPARENT);
    if (tree->images) ImageList_Draw(tree->images, node == tree->caret ? item.iSelectedImage : item.iImage, dc, at.picture, y + (high - picture_size(tree->images).cy) / 2, ILD_TRANSPARENT | (node->state & TVIS_OVERLAYMASK));
    RECT place = {at.text, y, at.end, y + high};
    SetTextColor(dc, strong ? GetSysColor(COLOR_HIGHLIGHTTEXT) : tree->color == CLR_NONE ? GetSysColor(COLOR_WINDOWTEXT) : tree->color);
    place.left += ROOM;
    DrawTextA(dc, text, -1, &place, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_NOCLIP);
    if (before) SelectObject(dc, before);
}

static void paint(HWND hwnd)
{
    PAINTSTRUCT paint;
    Window *window = window_of(hwnd);
    const Tree *tree = window->data;
    int high = row_height(hwnd), width = width_of(window), height = height_of(window), top = tree->top;
    HDC dc = BeginPaint(hwnd, &paint);
    kit_fill(dc, 0, 0, width, height, tree->back == CLR_NONE ? GetSysColor(COLOR_WINDOW) : tree->back);
    HGDIOBJ font = window->font ? (HGDIOBJ)window->font : GetStockObject(SYSTEM_FONT);
    SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    LOGFONTA look;
    HFONT bold = NULL;
    if (GetObjectA(font, sizeof look, &look)) look.lfWeight = FW_BOLD, bold = kit_own_font(&look);
    for (int y = 0; y < height; y += high) { /* by row: the program may change the tree when it is asked for a text */
        const Tree *now = kit_tree_of(hwnd);
        const Node *node = now ? kit_tree_at_row(now, top + y / high) : NULL;
        if (!node) break;
        draw_item(hwnd, dc, node->handle, y, high, bold);
    }
    if (kit_tree_of(hwnd)) {
        RECT thumb = slider(hwnd, high);
        if (!IsRectEmpty(&thumb)) {
            kit_fill(dc, width - BAR, 0, width, height, GetSysColor(COLOR_SCROLLBAR));
            DrawEdge(dc, &thumb, EDGE_RAISED, BF_RECT | BF_MIDDLE);
        }
    }
    SelectObject(dc, GetStockObject(SYSTEM_FONT));
    if (bold) DeleteObject(bold);
    EndPaint(hwnd, &paint);
}

/* The player */

static void slide(HWND hwnd, int y)
{
    int high = row_height(hwnd), hidden = kit_tree_rows(kit_tree_of(hwnd)) - fitting(hwnd, high);
    RECT thumb = slider(hwnd, high);
    int way = height_of(window_of(hwnd)) - (thumb.bottom - thumb.top);
    if (way > 0) scroll_to(hwnd, (y - (thumb.bottom - thumb.top) / 2) * hidden / way);
}

static bool on_item(HWND hwnd, UINT flags) { return flags & TVHT_ONITEM || (flags & TVHT_ONITEMRIGHT && has_style(hwnd, TVS_FULLROWSELECT)); }

static void button_down(HWND hwnd, POINT at, bool twice)
{
    UINT flags;
    int high = row_height(hwnd);
    SetFocus(hwnd);
    if (!kit_tree_of(hwnd)) return;
    RECT thumb = slider(hwnd, high);
    if (!IsRectEmpty(&thumb) && at.x >= thumb.left) {
        if (PtInRect(&thumb, at)) kit_tree_of(hwnd)->sliding = true, SetCapture(hwnd);
        else scroll_to(hwnd, kit_tree_of(hwnd)->top + (at.y < thumb.top ? -1 : 1) * fitting(hwnd, high));
        return;
    }
    HTREEITEM item = hit(hwnd, at, &flags);
    if (flags & TVHT_ONITEMBUTTON) {
        expand(hwnd, item, TVE_TOGGLE, true);
    } else if (twice) {
        if (!plain_notice(hwnd, NM_DBLCLK) && kit_tree_of(hwnd) && on_item(hwnd, flags)) expand(hwnd, item, TVE_TOGGLE, true);
    } else {
        kit_tree_of(hwnd)->pressed = on_item(hwnd, flags) ? item : NULL, kit_tree_of(hwnd)->press = at;
        SetCapture(hwnd);
    }
}

static void moved(HWND hwnd, POINT at)
{
    Tree *tree = kit_tree_of(hwnd);
    if (GetCapture() != hwnd) return;
    if (tree->sliding) slide(hwnd, at.y);
    else if (tree->pressed && !has_style(hwnd, TVS_DISABLEDRAGDROP) && (abs(at.x - tree->press.x) > FAR_ENOUGH || abs(at.y - tree->press.y) > FAR_ENOUGH)) {
        Node *node = kit_tree_node(tree, tree->pressed);
        tree->pressed = NULL;
        ReleaseCapture();
        if (node && kit_tree_of(hwnd)) kit_tree_notify(hwnd, TVN_BEGINDRAGA, 0, NULL, node, tree->press);
    }
}

static void button_up(HWND hwnd)
{
    Tree *tree = kit_tree_of(hwnd);
    HTREEITEM item = tree->pressed;
    const POINT press = tree->press;
    bool click = GetCapture() == hwnd && !tree->sliding;
    tree->sliding = false, tree->pressed = NULL;
    if (GetCapture() == hwnd) ReleaseCapture();
    if (!click || !kit_tree_of(hwnd) || plain_notice(hwnd, NM_CLICK) || !(tree = kit_tree_of(hwnd))) return; /* the program knows the item by its place */
    Node *node = item ? kit_tree_node(tree, item) : NULL;
    UINT flags = 0;
    if (node && with_boxes(hwnd) && hit(hwnd, press, &flags) == item && flags & TVHT_ONITEMSTATEICON) return switch_box(hwnd, item);
    if (node) kit_tree_select(hwnd, node, TVC_BYMOUSE);
}

static void key_down(HWND hwnd, WPARAM key, LPARAM lparam)
{
    NMTVKEYDOWN about = {.wVKey = (WORD)key, .flags = (UINT)(lparam >> 16)};
    send_notice(hwnd, TVN_KEYDOWN, &about);
    Tree *tree = kit_tree_of(hwnd);
    if (!tree) return;
    Node *caret = tree->caret, *to = NULL;
    int page = fitting(hwnd, row_height(hwnd));
    if (key == VK_SPACE && caret && with_boxes(hwnd)) switch_box(hwnd, caret->handle);
    else if (key == VK_RETURN) plain_notice(hwnd, NM_RETURN);
    else if (key == VK_HOME) to = tree->root.first;
    else if (key == VK_END) to = kit_tree_at_row(tree, kit_tree_rows(tree) - 1);
    else if (!caret) to = key == VK_DOWN || key == VK_UP || key == VK_NEXT || key == VK_PRIOR ? tree->root.first : NULL;
    else if (key == VK_UP) to = kit_tree_before_shown(tree, caret);
    else if (key == VK_DOWN) to = kit_tree_next_shown(caret);
    else if (key == VK_PRIOR) to = kit_tree_at_row(tree, max(kit_tree_row(tree, caret) - page, 0));
    else if (key == VK_NEXT) to = kit_tree_at_row(tree, min(kit_tree_row(tree, caret) + page, kit_tree_rows(tree) - 1));
    else if (key == VK_BACK) to = caret->parent == &tree->root ? NULL : caret->parent;
    else if (key == VK_ADD) expand(hwnd, caret->handle, TVE_EXPAND, true);
    else if (key == VK_SUBTRACT) expand(hwnd, caret->handle, TVE_COLLAPSE, true);
    else if (key == VK_LEFT) {
        if (!(caret->first && caret->state & TVIS_EXPANDED)) to = caret->parent == &tree->root ? NULL : caret->parent;
        else expand(hwnd, caret->handle, TVE_COLLAPSE, true);
    } else if (key == VK_RIGHT) {
        if (caret->state & TVIS_EXPANDED) to = caret->first;
        else expand(hwnd, caret->handle, TVE_EXPAND, true);
    }
    if (to) kit_tree_select(hwnd, to, TVC_BYKEYBOARD);
}

/* A letter goes to the next item that starts with it. */
static void letter(HWND hwnd, WPARAM character)
{
    Tree *tree = kit_tree_of(hwnd);
    char wanted[2] = {(char)character, 0};
    int rows = kit_tree_rows(tree), from = tree->caret ? kit_tree_row(tree, tree->caret) : -1;
    if (character <= ' ') return;
    for (int i = 1; i <= rows; ++i) {
        Node *node = kit_tree_at_row(tree, (from + i) % rows);
        char first[2] = {node->text ? node->text[0] : 0, 0};
        if (!lstrcmpiA(first, wanted)) {
            kit_tree_select(hwnd, node, TVC_BYKEYBOARD);
            return;
        }
    }
}

/* Messages */

static LRESULT not_done(UINT message, const char *what)
{
    static bool told[128];
    if (!told[message & 127]) fprintf(stderr, "tree view: %s is not done (message 0x%x)\n", what, message);
    told[message & 127] = true;
    return 0;
}

static HTREEITEM handle_or_null(const Tree *tree, const Node *node) { return node && node != &tree->root ? node->handle : NULL; }

static HTREEITEM next_item(HWND hwnd, UINT which, HTREEITEM handle)
{
    Tree *tree = kit_tree_of(hwnd);
    Node *node = handle ? kit_tree_node(tree, handle) : NULL;
    switch (which) {
    case TVGN_ROOT: return handle_or_null(tree, tree->root.first);
    case TVGN_CARET: return handle_or_null(tree, tree->caret);
    case TVGN_DROPHILITE: return handle_or_null(tree, tree->drop);
    case TVGN_FIRSTVISIBLE: return handle_or_null(tree, kit_tree_at_row(tree, tree->top));
    case TVGN_LASTVISIBLE: return handle_or_null(tree, kit_tree_at_row(tree, kit_tree_rows(tree) - 1));
    case TVGN_CHILD: return handle_or_null(tree, handle ? node ? node->first : NULL : tree->root.first);
    default: break;
    }
    if (!node || node == &tree->root) return NULL;
    return handle_or_null(tree, which == TVGN_NEXT ? node->after : which == TVGN_PREVIOUS ? node->before : which == TVGN_PARENT ? node->parent :
                                which == TVGN_NEXTVISIBLE ? kit_tree_next_shown(node) : which == TVGN_PREVIOUSVISIBLE ? kit_tree_before_shown(tree, node) : NULL);
}

static LRESULT select_item(HWND hwnd, UINT which, HTREEITEM handle)
{
    Tree *tree = kit_tree_of(hwnd);
    Node *node = handle ? kit_tree_node(tree, handle) : NULL;
    if (handle && (!node || node == &tree->root)) return FALSE;
    if (which == TVGN_CARET) return kit_tree_select(hwnd, node, TVC_UNKNOWN);
    if (which == TVGN_DROPHILITE) return tree->drop = node, kit_tree_changed(hwnd), TRUE;
    if (which != TVGN_FIRSTVISIBLE || !node || !show(hwnd, handle)) return FALSE;
    return scroll_to(hwnd, kit_tree_row(tree, node)), TRUE;
}

static bool item_rect(HWND hwnd, bool text, RECT *out)
{
    HTREEITEM handle;
    memcpy(&handle, out, sizeof handle); /* the item stands where the answer goes */
    Tree *tree = kit_tree_of(hwnd);
    Node *node = kit_tree_node(tree, handle);
    int row = node ? kit_tree_row(tree, node) : -1, high = row_height(hwnd), y = (row - tree->top) * high;
    if (row < 0) return false;
    Places places = measured(hwnd, node);
    *out = (RECT){text ? places.text : 0, y, text ? places.end : width_of(window_of(hwnd)), y + high};
    return y + high > 0 && y < height_of(window_of(hwnd));
}

/* The older structure is shorter. */
static TVINSERTSTRUCTA inserted(HWND hwnd, const TVINSERTSTRUCTA *from)
{
    TVINSERTSTRUCTA what = {from->hParent, from->hInsertAfter, {.iIntegral = 1}};
    memcpy(&what.itemex, &from->itemex, from->itemex.mask & TVIF_INTEGRAL ? sizeof from->itemex : sizeof(TVITEMA));
    if (with_boxes(hwnd)) {
        TVITEMEXA *item = &what.itemex;
        if (!(item->mask & TVIF_STATE)) item->mask |= TVIF_STATE, item->state = item->stateMask = 0;
        if (!(item->state & item->stateMask & TVIS_STATEIMAGEMASK)) item->stateMask |= TVIS_STATEIMAGEMASK, item->state = (item->state & ~(UINT)TVIS_STATEIMAGEMASK) | 1 << 12; /* an empty box */
    }
    return what;
}

/* The messages with 16-bit letters, through the others. */
static LRESULT wide_item(HWND hwnd, UINT message, LPARAM lparam)
{
    if (message == TVM_INSERTITEMW) {
        TVINSERTSTRUCTA what = inserted(hwnd, (const TVINSERTSTRUCTA *)lparam);
        bool own = what.itemex.mask & TVIF_TEXT && what.itemex.pszText && what.itemex.pszText != LPSTR_TEXTCALLBACKA;
        if (own) what.itemex.pszText = kit_narrow((const WCHAR *)(void *)what.itemex.pszText, -1);
        HTREEITEM made = kit_tree_insert(hwnd, &what);
        if (own) kit_narrow_free(what.itemex.pszText);
        return (LRESULT)made;
    }
    TVITEMA *wide = (TVITEMA *)lparam, item = *wide;
    bool text = item.mask & TVIF_TEXT && item.pszText && item.pszText != LPSTR_TEXTCALLBACKA;
    if (message == TVM_SETITEMW) {
        if (text) item.pszText = kit_narrow((const WCHAR *)(void *)wide->pszText, -1);
        bool done = kit_tree_set(hwnd, &item);
        if (text) kit_narrow_free(item.pszText);
        return done;
    }
    char room[1024] = "";
    item.pszText = room, item.cchTextMax = (int)sizeof room;
    if (!kit_tree_get(hwnd, &item)) return FALSE;
    if (text) kit_wide_copy(room, (WCHAR *)(void *)wide->pszText, wide->cchTextMax);
    item.pszText = wide->pszText, item.cchTextMax = wide->cchTextMax;
    *wide = item;
    return TRUE;
}

static LRESULT set_list(HWND hwnd, WPARAM which, HIMAGELIST list)
{
    HIMAGELIST *place = which == TVSIL_STATE ? &kit_tree_of(hwnd)->states : &kit_tree_of(hwnd)->images, before = *place;
    *place = list;
    kit_tree_changed(hwnd);
    return (LRESULT)before;
}

static LRESULT set_color(HWND hwnd, COLORREF *color, LPARAM value)
{
    COLORREF before = *color;
    *color = (COLORREF)value;
    kit_tree_changed(hwnd);
    return (LRESULT)(int)before; /* -1 for the system's own */
}

static LRESULT tree_message(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    Tree *tree = kit_tree_of(hwnd);
    LRESULT before;
    switch (message) {
    case TVM_INSERTITEMA: {
        const TVINSERTSTRUCTA what = inserted(hwnd, (const TVINSERTSTRUCTA *)lparam);
        return (LRESULT)kit_tree_insert(hwnd, &what);
    }
    case TVM_INSERTITEMW: case TVM_GETITEMW: case TVM_SETITEMW: return wide_item(hwnd, message, lparam);
    case TVM_DELETEITEM: return kit_tree_delete(hwnd, (HTREEITEM)lparam);
    case TVM_EXPAND: return expand(hwnd, (HTREEITEM)lparam, (UINT)wparam, false);
    case TVM_GETITEMRECT: return item_rect(hwnd, wparam != 0, (RECT *)lparam);
    case TVM_GETCOUNT: return tree->items;
    case TVM_GETINDENT: return tree->indent;
    case TVM_SETINDENT: tree->indent = max((int)wparam, 5), kit_tree_changed(hwnd); return 0;
    case TVM_GETIMAGELIST: with_boxes(hwnd); return (LRESULT)(wparam == TVSIL_STATE ? tree->states : tree->images);
    case TVM_SETIMAGELIST: return set_list(hwnd, wparam, (HIMAGELIST)lparam);
    case TVM_GETNEXTITEM: return (LRESULT)next_item(hwnd, (UINT)wparam, (HTREEITEM)lparam);
    case TVM_SELECTITEM: return select_item(hwnd, (UINT)wparam & 0xff, (HTREEITEM)lparam);
    case TVM_GETITEMA: return kit_tree_get(hwnd, (TVITEMA *)lparam);
    case TVM_SETITEMA: return kit_tree_set(hwnd, (const TVITEMA *)lparam);
    case TVM_GETITEMSTATE: {
        const Node *node = kit_tree_node(tree, (HTREEITEM)wparam);
        return node ? (LRESULT)(node->state & (UINT)lparam) : 0;
    }
    case TVM_GETVISIBLECOUNT: return height_of(window_of(hwnd)) / row_height(hwnd);
    case TVM_HITTEST: {
        TVHITTESTINFO *about = (TVHITTESTINFO *)lparam;
        return (LRESULT)(about->hItem = hit(hwnd, about->pt, &about->flags));
    }
    case TVM_SORTCHILDREN: return kit_tree_sort(hwnd, (HTREEITEM)lparam, NULL, 0);
    case TVM_SORTCHILDRENCB: return kit_tree_sort(hwnd, ((const TVSORTCB *)lparam)->hParent, ((const TVSORTCB *)lparam)->lpfnCompare, ((const TVSORTCB *)lparam)->lParam);
    case TVM_ENSUREVISIBLE: return show(hwnd, (HTREEITEM)lparam);
    case TVM_GETITEMHEIGHT: return row_height(hwnd);
    case TVM_SETITEMHEIGHT:
        before = row_height(hwnd);
        tree->tall = (int)wparam < 1 ? 0 : has_style(hwnd, TVS_NONEVENHEIGHT) ? (int)wparam : max((int)wparam & ~1, 1);
        kit_tree_changed(hwnd);
        return before;
    case TVM_GETBKCOLOR: return (LRESULT)(int)tree->back;
    case TVM_GETTEXTCOLOR: return (LRESULT)(int)tree->color;
    case TVM_SETBKCOLOR: return set_color(hwnd, &tree->back, lparam);
    case TVM_SETTEXTCOLOR: return set_color(hwnd, &tree->color, lparam);
    case TVM_SETUNICODEFORMAT: before = tree->wide, tree->wide = wparam != 0; return before;
    case TVM_GETUNICODEFORMAT: return tree->wide;
    case TVM_EDITLABELA: case TVM_EDITLABELW: return not_done(message, "changing a text in place");
    case TVM_CREATEDRAGIMAGE: return not_done(message, "a picture to drag");
    case TVM_GETEDITCONTROL: case TVM_ENDEDITLABELNOW: case TVM_GETISEARCHSTRINGA: return 0;
    default: return message > TV_FIRST && message < TV_FIRST + 0x80 ? not_done(message, "this") : DefWindowProcA(hwnd, message, wparam, lparam);
    }
}

static void ask_letters(HWND hwnd, HWND parent)
{
    LRESULT kind = SendMessageA(parent, WM_NOTIFYFORMAT, (WPARAM)hwnd, NF_QUERY);
    if (kit_tree_of(hwnd)) kit_tree_of(hwnd)->wide = kind == NFR_UNICODE;
}

LRESULT CALLBACK kit_tree_view_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    Window *window = window_of(hwnd);
    if (message == WM_NCCREATE) {
        Tree *made = window->data = calloc(1, sizeof *made);
        if (made) made->root.state = TVIS_EXPANDED, made->indent = INDENT, made->color = made->back = CLR_NONE;
        return made != NULL;
    }
    Tree *tree = window ? window->data : NULL;
    if (!tree) return DefWindowProcA(hwnd, message, wparam, lparam);
    POINT at = {(SHORT)LOWORD(lparam), (SHORT)HIWORD(lparam)};
    switch (message) {
    case WM_CREATE:
        ask_letters(hwnd, ((const CREATESTRUCTA *)lparam)->hwndParent);
        return 0;
    case WM_NOTIFYFORMAT:
        if (lparam == NF_REQUERY) ask_letters(hwnd, (HWND)wparam);
        return tree->wide ? NFR_UNICODE : NFR_ANSI;
    case WM_DESTROY: kit_tree_delete(hwnd, NULL); return 0;
    case WM_NCDESTROY:
        window->data = NULL;
        free(tree->nodes), free(tree);
        return 0;
    case WM_PAINT: paint(hwnd); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_SIZE: scroll_to(hwnd, tree->top); return 0;
    case WM_GETDLGCODE: return DLGC_WANTARROWS | DLGC_WANTCHARS;
    case WM_SETFOCUS: case WM_KILLFOCUS:
        kit_tree_changed(hwnd);
        if (message == WM_SETFOCUS && !tree->caret && tree->root.first) kit_tree_select(hwnd, kit_tree_at_row(tree, tree->top), TVC_UNKNOWN);
        if (kit_tree_of(hwnd)) plain_notice(hwnd, message == WM_SETFOCUS ? NM_FIRST - 7 /* NM_SETFOCUS */ : NM_FIRST - 8 /* NM_KILLFOCUS */);
        return 0;
    case WM_LBUTTONDOWN: button_down(hwnd, at, false); return 0;
    case WM_LBUTTONDBLCLK: button_down(hwnd, at, true); return 0;
    case WM_MOUSEMOVE: moved(hwnd, at); return 0;
    case WM_LBUTTONUP: button_up(hwnd); return 0;
    case WM_RBUTTONDOWN: SetFocus(hwnd); return 0;
    case WM_RBUTTONUP: return plain_notice(hwnd, NM_RCLICK) ? 0 : DefWindowProcA(hwnd, message, wparam, lparam);
    case WM_MOUSEWHEEL: scroll_to(hwnd, tree->top - (SHORT)HIWORD(wparam) * 3 / WHEEL_DELTA); return 0;
    case WM_KEYDOWN: key_down(hwnd, wparam, lparam); return 0;
    case WM_CHAR: letter(hwnd, wparam); return 0;
    default: return tree_message(hwnd, message, wparam, lparam);
    }
}
