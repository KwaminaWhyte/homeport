/* MFC's window classes, as far as they are plain values: see afx.h. */
#ifndef __AFXWIN_H__
#define __AFXWIN_H__

#include <afx.h>

class CSize : public tagSIZE {
  public:
    CSize() { cx = cy = 0; }
    CSize(int width, int height) { cx = width, cy = height; }
    CSize(SIZE size) : tagSIZE(size) {}
};

class CPoint : public tagPOINT {
  public:
    CPoint() { x = y = 0; }
    CPoint(int x_, int y_) { x = x_, y = y_; }
    CPoint(POINT point) : tagPOINT(point) {}
    CPoint(LPARAM packed) { x = (short)LOWORD(packed), y = (short)HIWORD(packed); }
    void Offset(int dx, int dy) { x += dx, y += dy; }
    BOOL operator==(POINT other) const { return x == other.x && y == other.y; }
    BOOL operator!=(POINT other) const { return !(*this == other); }
    CPoint operator+(POINT other) const { return CPoint(x + other.x, y + other.y); }
    CSize operator-(POINT other) const { return CSize(x - other.x, y - other.y); }
};

class CRect : public tagRECT {
  public:
    CRect() { SetRectEmpty(); }
    CRect(int left_, int top_, int right_, int bottom_) { SetRect(left_, top_, right_, bottom_); }
    CRect(const RECT &rect) : tagRECT(rect) {}
    CRect(LPCRECT rect) : tagRECT(*rect) {}
    CRect(POINT corner, SIZE size) { SetRect(corner.x, corner.y, corner.x + size.cx, corner.y + size.cy); }
    operator LPRECT() { return this; }
    operator LPCRECT() const { return this; }
    int Width() const { return right - left; }
    int Height() const { return bottom - top; }
    CSize Size() const { return CSize(Width(), Height()); }
    CPoint TopLeft() const { return CPoint(left, top); }
    CPoint BottomRight() const { return CPoint(right, bottom); }
    void SetRect(int left_, int top_, int right_, int bottom_) { left = left_, top = top_, right = right_, bottom = bottom_; }
    void SetRectEmpty() { SetRect(0, 0, 0, 0); }
    BOOL IsRectEmpty() const { return ::IsRectEmpty(this); }
    BOOL PtInRect(POINT point) const { return ::PtInRect(this, point); }
    void OffsetRect(int dx, int dy) { ::OffsetRect(this, dx, dy); }
    void InflateRect(int dx, int dy) { ::InflateRect(this, dx, dy); }
    BOOL IntersectRect(LPCRECT a, LPCRECT b) { return ::IntersectRect(this, a, b); }
    BOOL UnionRect(LPCRECT a, LPCRECT b) { return ::UnionRect(this, a, b); }
};

/* A window's handle. A program that derives its own windows needs message maps, which are not here. */
class CWnd : public CObject {
  public:
    HWND m_hWnd = NULL;
    HWND GetSafeHwnd() const { return m_hWnd; }
    operator HWND() const { return m_hWnd; }
};

class CDialog : public CWnd {
  public:
    CDialog() {}
};

int AfxMessageBox(LPCSTR text, UINT type = MB_OK, UINT help = 0);

#endif
