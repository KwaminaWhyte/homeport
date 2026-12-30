/* The buttons, arrows and marks that Windows draws for programs whose controls are their own. */
#include "window.h"

static void ring(HDC dc, RECT *rect, COLORREF light, COLORREF dark)
{
    kit_fill(dc, rect->left, rect->top, rect->right, rect->top + 1, light), kit_fill(dc, rect->left, rect->top, rect->left + 1, rect->bottom, light);
    kit_fill(dc, rect->left, rect->bottom - 1, rect->right, rect->bottom, dark), kit_fill(dc, rect->right - 1, rect->top, rect->right, rect->bottom, dark);
    InflateRect(rect, -1, -1);
}

static void button(HDC dc, RECT *rect, UINT state)
{
    const COLORREF white = GetSysColor(COLOR_BTNHIGHLIGHT), shade = GetSysColor(COLOR_BTNSHADOW), black = GetSysColor(COLOR_3DDKSHADOW), face = GetSysColor(COLOR_BTNFACE);
    if (state & (DFCS_FLAT | DFCS_MONO)) ring(dc, rect, state & DFCS_MONO ? black : shade, state & DFCS_MONO ? black : shade);
    else if (state & (DFCS_PUSHED | DFCS_CHECKED)) ring(dc, rect, black, white), ring(dc, rect, shade, GetSysColor(COLOR_3DLIGHT));
    else ring(dc, rect, white, black), ring(dc, rect, GetSysColor(COLOR_3DLIGHT), shade);
    kit_fill(dc, rect->left, rect->top, rect->right, rect->bottom, state & DFCS_CHECKED && !(state & DFCS_PUSHED) ? white : face);
}

/* A triangle: 0 up, 1 down, 2 left, 3 right. */
static void arrow(HDC dc, RECT box, UINT way, COLORREF color)
{
    int size = max(min(box.right - box.left, box.bottom - box.top) / 4 + 1, 2), x = (box.left + box.right) / 2, y = (box.top + box.bottom) / 2;
    for (int i = 0; i < size; ++i) {
        int half = way & 1 ? size - 1 - i : i, at = i - size / 2;
        if (way < 2) kit_fill(dc, x - half, y + at, x + half + 1, y + at + 1, color);
        else kit_fill(dc, x + at, y - half, x + at + 1, y + half + 1, color);
    }
}

static void check(HDC dc, RECT box, COLORREF color)
{
    int size = max(min(box.right - box.left, box.bottom - box.top) * 7 / 11, 5), x = (box.left + box.right - size) / 2, y = (box.top + box.bottom) / 2 - size / 7;
    for (int i = 0; i < size; ++i) {
        int down = i <= size / 3 ? i : 2 * (size / 3) - i;
        kit_fill(dc, x + i, y + down - 1, x + i + 1, y + down + size / 4 + 1, color);
    }
}

static void round_box(HDC dc, RECT box, UINT state)
{
    int size = min(box.right - box.left, box.bottom - box.top), left = (box.left + box.right - size) / 2, top = (box.top + box.bottom - size) / 2;
    const COLORREF inner = state & (DFCS_PUSHED | DFCS_INACTIVE) ? GetSysColor(COLOR_BTNFACE) : GetSysColor(COLOR_WINDOW);
    for (int i = 0; i < size * size; ++i) {
        int x = 2 * (i % size) + 1 - size, y = 2 * (i / size) + 1 - size, away = x * x + y * y;
        if (away > size * size) continue;
        COLORREF color = away > (size - 2) * (size - 2) ? x + y < 0 ? GetSysColor(COLOR_BTNSHADOW) : GetSysColor(COLOR_BTNHIGHLIGHT)
                       : away > (size - 4) * (size - 4) ? x + y < 0 ? GetSysColor(COLOR_3DDKSHADOW) : GetSysColor(COLOR_3DLIGHT)
                       : state & DFCS_CHECKED && away * 9 <= size * size ? GetSysColor(state & DFCS_INACTIVE ? COLOR_GRAYTEXT : COLOR_WINDOWTEXT) : inner;
        kit_fill(dc, left + i % size, top + i / size, left + i % size + 1, top + i / size + 1, color);
    }
}

static void caption(HDC dc, RECT box, UINT which, COLORREF color)
{
    int size = max(min(box.right - box.left, box.bottom - box.top) - 4, 4), x = (box.left + box.right - size) / 2, y = (box.top + box.bottom - size) / 2;
    if (which == DFCS_CAPTIONMIN) return kit_fill(dc, x, y + size - 2, x + size * 2 / 3, y + size, color);
    if (which == DFCS_CAPTIONCLOSE) {
        for (int i = 0; i < size; ++i) kit_fill(dc, x + i, y + i, x + i + 2, y + i + 1, color), kit_fill(dc, x + size - 1 - i, y + i, x + size + 1 - i, y + i + 1, color);
        return;
    }
    if (which == DFCS_CAPTIONHELP) {
        RECT text = box;
        SetTextColor(dc, color);
        DrawTextA(dc, "?", 1, &text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        return;
    }
    for (int i = which == DFCS_CAPTIONRESTORE ? 0 : 1; i < 2; ++i) {
        int part = which == DFCS_CAPTIONRESTORE ? size * 2 / 3 : size, left = which == DFCS_CAPTIONRESTORE && !i ? x + size - part : x, top = which == DFCS_CAPTIONRESTORE && i ? y + size - part : y;
        RECT frame = {left, top, left + part, top + part};
        ring(dc, &frame, color, color);
        kit_fill(dc, left, top, left + part, top + 2, color);
        if (which == DFCS_CAPTIONRESTORE && i) kit_fill(dc, left + 1, top + 2, left + part - 1, top + part - 1, GetSysColor(COLOR_BTNFACE));
    }
}

BOOL WINAPI DrawFrameControl(HDC dc, LPRECT rect, UINT kind, UINT state)
{
    if (!rect || kind < DFC_CAPTION || kind > DFC_BUTTON) return FALSE;
    UINT which = state & 0xff;
    RECT box = *rect;
    const COLORREF ink = GetSysColor(state & DFCS_INACTIVE ? COLOR_GRAYTEXT : COLOR_BTNTEXT);
    int before = SetBkMode(dc, TRANSPARENT);
    COLORREF text = GetTextColor(dc);
    if (kind == DFC_MENU) {
        kit_fill(dc, box.left, box.top, box.right, box.bottom, GetSysColor(COLOR_WINDOW));
        if (which == DFCS_MENUCHECK) check(dc, box, 0);
        else if (which == DFCS_MENUBULLET) {
            int size = max(min(box.right - box.left, box.bottom - box.top) / 3, 2), x = (box.left + box.right - size) / 2, y = (box.top + box.bottom - size) / 2;
            kit_fill(dc, x + 1, y, x + size - 1, y + size, 0), kit_fill(dc, x, y + 1, x + size, y + size - 1, 0);
        } else arrow(dc, box, 3, 0);
    } else if (kind == DFC_BUTTON && which & DFCS_BUTTONRADIO) round_box(dc, box, state);
    else if (kind == DFC_BUTTON && !(which & DFCS_BUTTONPUSH)) { /* a box to tick */
        ring(dc, &box, GetSysColor(COLOR_BTNSHADOW), GetSysColor(COLOR_BTNHIGHLIGHT)), ring(dc, &box, GetSysColor(COLOR_3DDKSHADOW), GetSysColor(COLOR_3DLIGHT));
        kit_fill(dc, box.left, box.top, box.right, box.bottom, GetSysColor(state & (DFCS_PUSHED | DFCS_INACTIVE) || which & DFCS_BUTTON3STATE ? COLOR_BTNFACE : COLOR_WINDOW));
        if (state & DFCS_CHECKED) check(dc, box, ink);
    } else {
        button(dc, &box, state);
        if (kind == DFC_BUTTON && state & DFCS_ADJUSTRECT) *rect = box;
        if (state & DFCS_PUSHED) OffsetRect(&box, 1, 1);
        if (kind == DFC_SCROLL) arrow(dc, box, which == DFCS_SCROLLCOMBOBOX ? 1 : which & 3, ink);
        else if (kind == DFC_CAPTION) caption(dc, box, which, ink);
    }
    SetTextColor(dc, text);
    SetBkMode(dc, before);
    return TRUE;
}
